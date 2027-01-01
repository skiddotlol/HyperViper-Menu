#include "sound.hpp"

#include <array>
#include <cstdlib>
#include <string>

using game::Need, game::Object;

namespace {

constexpr int kSounds = 340;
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
void changeCustom(Frame&) { custom = (custom + Step + kSounds) % kSounds; play(custom); }
template <int Id>
Mod note(char const* name) { return {name, Mod::Action, Need::Sounds, [](Frame&) { play(Id); }, nullptr, nullptr, 0, nullptr, {}, false}; }

std::vector<char const*> numbers() {
    static std::array<std::string, kSounds> const names = [] {
        std::array<std::string, kSounds> n;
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
        spamMod<[] { return between(0, kSounds - 1); }>("Random Sound Spam [RG]"),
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

    if (auto recording = game::micRecording()) {
        if (muted && *recording) { game::setMicRecording(false); stopped = true; }
        if (!muted && stopped) { game::setMicRecording(true); stopped = false; }
        if (hearSelf || echoing) game::setMicEcho(hearSelf);
        echoing = hearSelf;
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
