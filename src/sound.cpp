#include "sound.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#ifdef HV_STEAM
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <cwchar>
#include <filesystem>
#include "steam.hpp"
#endif

using game::Need, game::Object;

namespace {

constexpr int kSoundIds = 340;
constexpr float kVolumes[]{0.1f, 0.3f, 0.6f};
int volume = 1, custom = 0;
void play(int id, bool left = false) { game::playGameSound(id, left, kVolumes[volume]); }
int between(int first, int last) { return first + std::rand() / 7 % (last - first + 1); }

enum Group { kSpam = 200, kQuality };

using Pick = int (*)();
template <Pick Next>
void spam(Frame& f) {
    static double last = -1;
    if (!f.in.rightGrab || f.time - last < 0.1) return;
    last = f.time;
    play(Next());
}
template <Pick Next>
Mod spamMod(char const* name) { return {name, Mod::Toggle, Need::Sounds, spam<Next>, nullptr, nullptr, kSpam, nullptr, {}, false}; }
template <int First, int Second>
int alternate() { static bool second = false; second = !second; return second ? Second : First; }

template <int Step>
void changeCustom(Frame&) { custom = (custom + Step + kSoundIds) % kSoundIds; play(custom); }
template <int Id>
Mod note(char const* name) { return {name, Mod::Action, Need::Sounds, [](Frame&) { play(Id); }, nullptr, nullptr, 0, nullptr, {}, false}; }

std::vector<char const*> numbers() {
    static std::array<std::string, kSoundIds> const names = [] {
        std::array<std::string, kSoundIds> n;
        for (size_t i = 0; i < n.size(); i++) n[i] = std::to_string(i);
        return n;
    }();
    std::vector<char const*> list;
    for (auto& n : names) list.push_back(n.c_str());
    return list;
}

void tapSound(Frame& f) {
    static bool touched[2]{};
    static double last[2]{};
    for (bool left : {false, true}) {
        bool now = game::touching(left);
        if (now && !touched[left] && f.time - last[left] > 0.05) { play(custom, left); last[left] = f.time; }
        touched[left] = now;
    }
}

bool muted = false, stopped = false, showMic = false, hearSelf = false, echoing = false;
Object icon;

void restartMic() { if (game::micRecording().value_or(false)) game::restartMic(); }

std::optional<game::MicQuality> usual;
template <int Rate, int Bits>
void quality(Frame& f) {
    static double last = -10;
    auto now = game::micQuality();
    if (!now || (now->rate == Rate && now->bits == Bits) || (f.time >= last && f.time - last < 2)) return;
    last = f.time;
    if (!usual) usual = now;
    game::setMicQuality({Rate, Bits});
    restartMic();
}
void usualQuality() {
    if (!usual || !game::micQuality()) return;
    game::setMicQuality(*usual);
    restartMic();
    usual.reset();
}

template <bool* Flag>
Mod micFlag(char const* name) {
    return {name, Mod::Toggle, Need::Mic, nullptr, [] { *Flag = true; }, [] { *Flag = false; }, 0, nullptr, {}, false};
}

constexpr int kSlots = 16, kShow = 36;
struct Found { std::string title, url; };
std::vector<Found> found;
std::string soundQuery;
int soundPage = 1;
bool wantsSoundSearch = false, loadingList = false, loadingClip = false;
double soundEnds = 0;

std::string trim(std::string const& s) {
    size_t a = 0, b = s.size();
    while (a < b && s[a] == ' ') a++;
    while (b > a && s[b - 1] == ' ') b--;
    return s.substr(a, b - a);
}
std::string encode(std::string const& s) {
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.') out += static_cast<char>(c);
        else if (c == ' ') out += '+';
        else { char buf[4]; std::snprintf(buf, sizeof buf, "%%%02X", c); out += buf; }
    }
    return out;
}
std::string decode(std::string s) {
    static constexpr std::pair<char const*, char const*> pairs[]{
        {"&amp;", "&"}, {"&quot;", "\""}, {"&#039;", "'"}, {"&#39;", "'"}, {"&#x27;", "'"}, {"&apos;", "'"}, {"&lt;", " "}, {"&gt;", " "}, {"&nbsp;", " "}};
    for (auto const& [from, to] : pairs)
        for (size_t at = s.find(from); at != s.npos; at = s.find(from, at + 1)) s.replace(at, std::string_view(from).size(), to);
    return s;
}
std::string cleanTitle(std::string s) {
    s = trim(s);
    if (s.size() > 48) {
        size_t cut = 48;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) cut--;
        s.resize(cut);
        s = trim(s);
    }
    for (auto& c : s) if (c == '<' || c == '>' || c == '\n' || c == '\r' || c == '\t') c = ' ';
    return trim(s);
}
std::vector<Found> parseInstants(std::string const& html) {
    std::vector<Found> list;
    std::string const play = "onclick=\"play('", link = "class=\"instant-link link-secondary\">";
    for (size_t at = 0; list.size() < static_cast<size_t>(kShow);) {
        at = html.find(play, at);
        if (at == html.npos) break;
        size_t pathStart = at + play.size(), pathEnd = html.find('\'', pathStart);
        if (pathEnd == html.npos) break;
        std::string path = html.substr(pathStart, pathEnd - pathStart);
        size_t linkAt = html.find(link, pathEnd);
        if (linkAt == html.npos) break;
        size_t titleStart = linkAt + link.size(), titleEnd = html.find("</a>", titleStart);
        if (titleEnd == html.npos) break;
        std::string title = cleanTitle(decode(html.substr(titleStart, titleEnd - titleStart)));
        if (path.rfind("/media/sounds/", 0) == 0 && !title.empty()) list.push_back({title, "https://www.myinstants.com" + path});
        at = titleEnd;
    }
    return list;
}
void loadList() {
    std::string url = soundQuery.empty() ? "https://www.myinstants.com/en/index/us/" : "https://www.myinstants.com/en/search/?name=" + encode(soundQuery);
    if (soundPage > 1) url += (soundQuery.empty() ? "?page=" : "&page=") + std::to_string(soundPage);
    found.clear();
    loadingList = true;
    loadingClip = false;
    game::fetchText(url);
}
void turnPage(int by) {
    int next = soundPage + by;
    if (next < 1) return;
    soundPage = next;
    loadList();
}
void playSlot(int slot) {
    if (slot < 0 || slot >= static_cast<int>(found.size())) return;
    game::fetchAudio(found[static_cast<size_t>(slot)].url);
    loadingList = false;
    loadingClip = true;
}
template <size_t Slot>
char const* slotTitle() {
    if (Slot < found.size()) return found[Slot].title.c_str();
    return loadingList ? "loading..." : "no sound yet";
}
template <size_t Slot>
Mod slotMod(char const* name) {
    return {name, Mod::Action, Need::Soundboard, [](Frame&) { playSlot(static_cast<int>(Slot)); }, nullptr, nullptr, 0, nullptr, {}, false, false, slotTitle<Slot>};
}
#ifdef HV_STEAM
struct OwnSound { std::string title; std::filesystem::path path; };
std::vector<OwnSound> own;
bool ownLoaded = false;
std::filesystem::path ownFolder() { return std::filesystem::path(configFolder()) / "HyperViper Sounds"; }
std::string fileUrl(std::filesystem::path const& path) {
    std::string text = std::filesystem::absolute(path).generic_string(), out = "file:///";
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/' || c == ':') out += static_cast<char>(c);
        else { char buf[4]; std::snprintf(buf, sizeof buf, "%%%02X", c); out += buf; }
    }
    return out;
}
void loadOwn() {
    own.clear();
    ownLoaded = true;
    std::error_code ec;
    auto dir = ownFolder();
    if (!std::filesystem::is_directory(dir, ec)) return;
    std::vector<std::filesystem::path> files;
    for (auto const& e : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!e.is_regular_file(ec)) continue;
        std::string ext = e.path().extension().string();
        for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".mp3" || ext == ".ogg" || ext == ".wav") files.push_back(e.path());
    }
    std::sort(files.begin(), files.end(), [](auto const& a, auto const& b) { return a.filename().string() < b.filename().string(); });
    if (files.size() > static_cast<size_t>(kSlots)) files.resize(static_cast<size_t>(kSlots));
    for (auto const& p : files) own.push_back({cleanTitle(p.stem().string()), p});
}
void importOwn() {
    std::error_code ec;
    std::filesystem::create_directories(ownFolder(), ec);
    auto dir = std::filesystem::absolute(ownFolder()).wstring();
    wchar_t pick[MAX_PATH * 64]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Audio Files (*.mp3;*.ogg;*.wav)\0*.mp3;*.ogg;*.wav\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = pick;
    ofn.nMaxFile = static_cast<DWORD>(sizeof pick / sizeof pick[0]);
    ofn.lpstrInitialDir = dir.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_NOCHANGEDIR;
    ofn.lpstrTitle = L"Import sounds";
    if (!GetOpenFileNameW(&ofn)) return;
    auto target = ownFolder();
    size_t first = std::wcslen(pick), at = first + 1;
    if (at >= sizeof pick / sizeof pick[0] || pick[at] == 0) {
        std::filesystem::path file(pick);
        std::filesystem::copy_file(file, target / file.filename(), std::filesystem::copy_options::overwrite_existing, ec);
    } else {
        for (size_t i = at; i < sizeof pick / sizeof pick[0];) {
            size_t len = std::wcslen(pick + i);
            if (!len) break;
            std::filesystem::path file = std::filesystem::path(pick) / std::wstring(pick + i, len);
            std::filesystem::copy_file(file, target / file.filename(), std::filesystem::copy_options::overwrite_existing, ec);
            i += len + 1;
        }
    }
    loadOwn();
}
void openOwnFolder() {
    std::error_code ec;
    std::filesystem::create_directories(ownFolder(), ec);
    auto dir = std::filesystem::absolute(ownFolder()).wstring();
    ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
void playOwnSlot(int slot) {
    if (slot < 0 || slot >= static_cast<int>(own.size())) return;
    game::fetchAudio(fileUrl(own[static_cast<size_t>(slot)].path));
    loadingList = false;
    loadingClip = true;
}
template <size_t Slot>
char const* ownTitle() {
    if (Slot < own.size()) return own[Slot].title.c_str();
    return "no file";
}
template <size_t Slot>
Mod ownMod(char const* name) {
    return {name, Mod::Action, Need::Soundboard, [](Frame&) { playOwnSlot(static_cast<int>(Slot)); }, nullptr, nullptr, 0, nullptr, {}, false, false, ownTitle<Slot>};
}
#endif
void soundboardFrame(Frame& f) {
#ifdef HV_STEAM
    if (!ownLoaded) loadOwn();
#endif
    if (soundEnds > 0 && f.time >= soundEnds) {
        soundEnds = 0;
        game::stopVoiceSound();
    }
    if (loadingList) {
        auto state = game::fetchState();
        if (state == game::Fetch::Done) {
            loadingList = false;
            found = parseInstants(game::fetchTextBody());
            if (found.size() > static_cast<size_t>(kSlots)) found.resize(static_cast<size_t>(kSlots));
        } else if (state == game::Fetch::Failed) loadingList = false;
    }
    if (loadingClip) {
        auto state = game::fetchState();
        if (state == game::Fetch::Done) {
            loadingClip = false;
            if (game::playFetchedAudio()) {
                float length = game::fetchedAudioLength();
                soundEnds = f.time + (length > 0 ? static_cast<double>(length) : 3.0) + 0.35;
            }
        } else if (state == game::Fetch::Failed) loadingClip = false;
    }
}

}

void stopSoundboard() {
    soundEnds = 0;
    loadingClip = false;
    game::stopVoiceSound();
}
void searchSoundboard(std::string const& query) {
    soundQuery = trim(query);
    soundPage = 1;
    loadList();
}
bool takeSoundboardQuery() {
    bool wanted = wantsSoundSearch;
    wantsSoundSearch = false;
    return wanted;
}

Category soundCategory() {
    return {"Sound", {
        spamMod<[] { return 68; }>("Bass Sound Spam [RG]"),
        spamMod<[] { return 18; }>("Metal Sound Spam [RG]"),
        spamMod<[] { return 195; }>("Wolf Sound Spam [RG]"),
        spamMod<[] { return 236; }>("Cat Sound Spam [RG]"),
        spamMod<[] { return 83; }>("Turkey Sound Spam [RG]"),
        spamMod<[] { return 91; }>("Frog Sound Spam [RG]"),
        spamMod<[] { return 191; }>("Bee Sound Spam [RG]"),
        spamMod<alternate<75, 76>>("Squeak Sound Spam [RG]"),
        spamMod<[] { return 336; }>("Okay Sound Spam [RG]"),
        spamMod<[] { return 337; }>("Scream Sound Spam [RG]"),
        spamMod<[] { return 338; }>("Slap Sound Spam [RG]"),
        spamMod<[] { return between(336, 337); }>("Jmancurly Sound Spam [RG]"),
        spamMod<[] { return between(0, kSoundIds - 1); }>("Random Sound Spam [RG]"),
        spamMod<[] { return 215; }>("High Pitch Sound Spam [RG]"),
        spamMod<[] { return 244; }>("Ding Sound Spam [RG]"),
        spamMod<[] { return std::rand() / 7 % 2 ? between(40, 53) : between(214, 220); }>("Crystal Sound Spam [RG]"),
        spamMod<[] { return between(295, 306); }>("Piano Sound Spam [RG]"),
        spamMod<[] { return 213; }>("Big Crystal Sound Spam [RG]"),
        spamMod<[] { return 248; }>("Pan Sound Spam [RG]"),
        spamMod<[] { return 203; }>("AK-47 Sound Spam [RG]"),
        spamMod<alternate<48, 50>>("Siren Sound Spam [RG]"),
        spamMod<[] { return 148; }>("Tick Sound Spam [RG]"),
        spamMod<[] { return custom; }>("Custom Sound Spam [RG]"),
        {"Override Tap Sound", Mod::Toggle, Need::Sounds, tapSound, nullptr, nullptr, 0, nullptr, {}, false},
        {"Custom Sound ID", Mod::Choice, Need::Sounds, [](Frame&) { play(custom); }, nullptr, nullptr, 0, &custom, numbers(), false},
        {"Sound ID +10", Mod::Action, Need::Sounds, changeCustom<10>, nullptr, nullptr, 0, nullptr, {}, false},
        {"Sound ID +50", Mod::Action, Need::Sounds, changeCustom<50>, nullptr, nullptr, 0, nullptr, {}, false},
        {"Sound ID -1", Mod::Action, Need::Sounds, changeCustom<-1>, nullptr, nullptr, 0, nullptr, {}, false},
        {"Sound Volume", Mod::Choice, Need::Sounds, nullptr, nullptr, nullptr, 0, &volume, {"Quiet", "Normal", "Loud"}, false},
        {"Low Quality Microphone", Mod::Toggle, Need::Mic, quality<8000, 6000>, nullptr, usualQuality, kQuality, nullptr, {}, false},
        {"High Quality Microphone", Mod::Toggle, Need::Mic, quality<24000, 30000>, nullptr, usualQuality, kQuality, nullptr, {}, false},
        note<295>("Piano F"), note<296>("Piano F#"), note<297>("Piano G"), note<298>("Piano G#"), note<299>("Piano A"),
        note<300>("Piano A#"), note<301>("Piano B"), note<302>("Piano C"), note<303>("Piano C#"), note<304>("Piano D"),
        note<305>("Piano D#"), note<306>("Piano E"), note<307>("Piano High F"),
    }};
}

Category soundboardCategory() {
    return {"Soundboard", {
        {"Search MyInstants", Mod::Action, Need::Soundboard, [](Frame&) { wantsSoundSearch = true; }, nullptr, nullptr, 0, nullptr, {}, false},
        {"Trending Sounds", Mod::Action, Need::Soundboard, [](Frame&) { searchSoundboard(""); }, nullptr, nullptr, 0, nullptr, {}, false},
        {"Previous Soundboard Page", Mod::Action, Need::Soundboard, [](Frame&) { turnPage(-1); }, nullptr, nullptr, 0, nullptr, {}, false},
        {"Next Soundboard Page", Mod::Action, Need::Soundboard, [](Frame&) { turnPage(1); }, nullptr, nullptr, 0, nullptr, {}, false},
        {"Stop Soundboard", Mod::Action, Need::Soundboard, [](Frame&) { stopSoundboard(); }, nullptr, nullptr, 0, nullptr, {}, false},
#ifdef HV_STEAM
        {"Import MP3...", Mod::Action, Need::Soundboard, [](Frame&) { importOwn(); }, nullptr, nullptr, 0, nullptr, {}, false},
        {"Own Sounds Folder", Mod::Action, Need::Soundboard, [](Frame&) { openOwnFolder(); }, nullptr, nullptr, 0, nullptr, {}, false},
        {"Reload Own Sounds", Mod::Action, Need::Soundboard, [](Frame&) { loadOwn(); }, nullptr, nullptr, 0, nullptr, {}, false},
        ownMod<0>("Own Sound 1"), ownMod<1>("Own Sound 2"), ownMod<2>("Own Sound 3"), ownMod<3>("Own Sound 4"),
        ownMod<4>("Own Sound 5"), ownMod<5>("Own Sound 6"), ownMod<6>("Own Sound 7"), ownMod<7>("Own Sound 8"),
        ownMod<8>("Own Sound 9"), ownMod<9>("Own Sound 10"), ownMod<10>("Own Sound 11"), ownMod<11>("Own Sound 12"),
        ownMod<12>("Own Sound 13"), ownMod<13>("Own Sound 14"), ownMod<14>("Own Sound 15"), ownMod<15>("Own Sound 16"),
#endif
        slotMod<0>("Sound 1"), slotMod<1>("Sound 2"), slotMod<2>("Sound 3"), slotMod<3>("Sound 4"),
        slotMod<4>("Sound 5"), slotMod<5>("Sound 6"), slotMod<6>("Sound 7"), slotMod<7>("Sound 8"),
        slotMod<8>("Sound 9"), slotMod<9>("Sound 10"), slotMod<10>("Sound 11"), slotMod<11>("Sound 12"),
        slotMod<12>("Sound 13"), slotMod<13>("Sound 14"), slotMod<14>("Sound 15"), slotMod<15>("Sound 16"),
    }};
}

Category micCategory() {
    return {"Microphone", {
        micFlag<&muted>("Mute Microphone"),
        micFlag<&showMic>("VRChat Mic Indicators [B]"),
        micFlag<&hearSelf>("Microphone Feedback"),
        {"Reload Microphone", Mod::Action, Need::Mic, [](Frame&) { restartMic(); }, nullptr, nullptr, 0, nullptr, {}, false},
    }, true};
}

void micFrame(Frame& f) {
    if (showMic && f.pressed(&game::Input::b))
        for (auto& c : categories())
            for (auto& m : c.mods)
                if (m.name == "Mute Microphone") { press(m, f); game::playClick(menuSettings.sound, 0.6f); }

    soundboardFrame(f);
    bool playing = game::voiceSoundActive();
    bool want = !muted || playing;
    if (auto recording = game::micRecording()) {
        if (!want && *recording) { game::setMicRecording(false); stopped = true; }
        if (want && stopped) { game::setMicRecording(true); stopped = false; }
        bool echoWanted = hearSelf || playing;
        if (echoWanted || echoing) game::setMicEcho(echoWanted);
        echoing = echoWanted;
    }

    if (!muted && !showMic) { icon.destroy(); return; }
    static bool shown = false;
    if (!icon.alive() || shown != muted) {
        icon.destroy();
        icon = Object::text({0.12f, 0.03f}, muted ? Color{0.95f, 0.15f, 0.15f} : Color{1, 0.5f, 0});
        icon.setText(muted ? "MIC OFF" : "MIC ON");
        shown = muted;
    }
    icon.setPose(f.head * Pose{{0.18f, -0.22f, 0.7f}, {}});
}
