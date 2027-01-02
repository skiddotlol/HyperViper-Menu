#include "mod.hpp"

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "about.hpp"
#include "bot.hpp"
#include "game.hpp"
#include "imgui_menu.hpp"
#include "log.hpp"
#include "menu_state.hpp"
#include "mods.hpp"
#include "others.hpp"
#include "rig.hpp"
#include "rounded.hpp"
#include "sound.hpp"
#include "visual.hpp"
#ifdef HV_STEAM
#include "steam.hpp"
#endif

namespace {

using game::Object, game::Shape;

menu::Navigator nav;
menu::Finger fingers[2];
bool searching = false;
std::string query;
bool coding = false, sounding = false;
bool wrongCode = false;
int foundPage = 0;
menu::Spot spot;
double quietUntil = 0;
Lobby lobby = Lobby::Unknown;
float fps = 72;

bool active = false;

Mod* about = nullptr;
bool asking = false;
bool aimed = false;
struct ForMenu {
    bool was = false, taken = false;
    void operator()(bool& button) {
        if (!button) taken = false;
        else if (!was && aimed) taken = true;
        was = button;
        if (taken) button = false;
    }
} forMenuA, forMenuX;
void takeForMenu(game::Input& in) {
    forMenuA(in.a);
    if (menuSettings.rightHand) forMenuX(in.x);
}
char const* askButton() { return menuSettings.rightHand ? "X" : "A"; }

constexpr int kEnabledTab = 0;
bool before(std::string const& a, std::string const& b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) { return std::tolower(x) < std::tolower(y); });
}
int categoryAt(int item) {
    if (item == kEnabledTab || !menuSettings.alphabetical) return item;
    std::vector<int> order;
    for (int i = 1; i <= static_cast<int>(categories().size()); i++) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [](int a, int b) {
        return before(categories()[static_cast<size_t>(a - 1)].name, categories()[static_cast<size_t>(b - 1)].name);
    });
    return order[static_cast<size_t>(item - 1)];
}
Category& openCategory() { return categories()[static_cast<size_t>(nav.category - 1)]; }
std::vector<Mod*> enabledMods() {
    std::vector<Mod*> list;
    for (auto& c : categories())
        if (!c.alwaysAllowed)
            for (auto& m : c.mods)
                if (m.enabled) list.push_back(&m);
    return list;
}
std::vector<Mod*> foundMods();
std::vector<Mod*> openMods() {
    if (searching) return foundMods();
    if (nav.category == kEnabledTab) return enabledMods();
    std::vector<Mod*> list;
    for (auto& m : openCategory().mods) list.push_back(&m);
    if (menuSettings.alphabetical) std::stable_sort(list.begin(), list.end(), [](Mod* a, Mod* b) { return before(a->name, b->name); });
    return list;
}
std::string plain(std::string const& name) {
    std::string out;
    for (char ch : name)
        if (auto c = static_cast<unsigned char>(ch); std::isalnum(c)) out += static_cast<char>(std::tolower(c));
    return out;
}
std::vector<Mod*> foundMods() {
    struct Match { bool later; std::string name; Mod* mod; };
    std::vector<Match> matches;
    if (coding) return {};
    std::string want = plain(query);
    for (auto& c : categories())
        for (auto& m : c.mods) {
            std::string name = plain(m.name);
            if (size_t at = name.find(want); at != name.npos) matches.push_back({at > 0, name, &m});
        }
    std::stable_sort(matches.begin(), matches.end(), [](Match const& a, Match const& b) {
        return a.later != b.later ? b.later : a.name < b.name;
    });
    std::vector<Mod*> list;
    for (auto& m : matches) list.push_back(m.mod);
    return list;
}
char const* nothingFound() {
    return !coding ? "No results found" : sounding ? "Type a sound name" : wrongCode ? "That code isn't right" : "4 letters, then Enter";
}
int firstRow() { return searching ? 1 : 0; }
int rowsShown() { return menu::kRows - firstRow(); }
int& openPage() { return searching ? foundPage : nav.page; }
int itemAt(int row) { return openPage() * rowsShown() + row - firstRow(); }
bool onMain() { return !searching && nav.category < 0; }
std::string mainRow(int item) {
    if (item == kEnabledTab) return "Enabled (" + std::to_string(enabledMods().size()) + ")";
    return categories()[static_cast<size_t>(categoryAt(item) - 1)].name;
}
int itemCount() {
    return static_cast<int>(onMain() ? categories().size() + 1 : openMods().size());
}
bool unlocked(Mod const& mod) {
    if (modsAllowed(lobby)) return true;
    for (auto& c : categories())
        if (c.alwaysAllowed)
            for (auto& m : c.mods)
                if (&m == &mod) return true;
    return false;
}

void nextAbout(int by) {
    auto list = openMods();
    if (list.empty()) return;
    int count = static_cast<int>(list.size()), at = static_cast<int>(std::find(list.begin(), list.end(), about) - list.begin());
    about = list[static_cast<size_t>(at == count ? 0 : (at + by + count) % count)];
}

std::string styled(std::string text) {
    auto const& s = menuSettings;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '<')
            if (size_t end = text.find('>', i); end != text.npos) { i = end; continue; }
        auto c = static_cast<unsigned char>(text[i]);
        if (s.lower) text[i] = static_cast<char>(std::tolower(c));
        if (s.upper) text[i] = static_cast<char>(std::toupper(c));
    }
    if (text.empty()) return text;
    if (s.smallCaps) text = "<smallcaps>" + text + "</smallcaps>";
    if (s.underline) text = "<u>" + text + "</u>";
    if (s.strike) text = "<s>" + text + "</s>";
    return text;
}

Color panelColor(double now, float level) {
    auto const& theme = menu::kThemes[static_cast<size_t>(menuSettings.theme)];
    if (menuSettings.slowFade) now /= 3;
    if (menuSettings.flipFade) level = 1 - level;
    if (menuSettings.rainbow) return rainbow(static_cast<float>(now) * 0.15f - level * 0.3f);
    return lerp(theme.panelA, theme.panelB, 0.5f + 0.5f * static_cast<float>(std::sin(now * 2 - level * 1.6)));
}
Color edgeColor() {
    auto const& theme = menu::kThemes[static_cast<size_t>(menuSettings.theme)];
    return menuSettings.outline ? theme.on : lerp(theme.on, {0, 0, 0, 1}, 0.6f);
}
float growth(double now, double opened) {
    float left = 1 - std::min(1.0f, static_cast<float>(now - opened) / 0.15f);
    return 1 - 0.3f * left * left * left;
}
bool same(Pose a, Pose b) { return length(a.pos - b.pos) == 0 && a.rot.x == b.rot.x && a.rot.y == b.rot.y && a.rot.z == b.rot.z && a.rot.w == b.rot.w; }

class Keyboard {
public:
    bool open() const { return panel_.alive(); }

    void build(double now) {
        close();
        panel_.build(menu::kKeyPanel, 0.03f, 6);
        menu::Box edge = menu::kKeyPanel;
        edge.pos.x -= 0.0015f;
        edge.size = edge.size + Vec3{0, 0.012f, 0.012f};
        outline_.build(edge, 0.036f);
        for (size_t i = 0; i < keys_.size(); i++) {
            auto key = menu::kKeys[i];
            keys_[i].box.build(menu::box(key), 1);
            keys_[i].text = Object::text(menu::label(key).size, {});
            keys_[i].text.setText(name(key.id));
            keys_[i].pressed = -1;
        }
        opened_ = now;
        scale_ = -1;
        dirty = true;
    }
    void close() {
        panel_.destroy();
        outline_.destroy();
        for (auto& k : keys_) { k.box.destroy(); k.text.destroy(); }
    }
    void flash(int key, double now) { keys_[static_cast<size_t>(key)].pressed = now; }

    void draw(Pose at, float size, double now) {
        auto const& theme = menu::kThemes[static_cast<size_t>(menuSettings.theme)];
        float scale = size * growth(now, opened_);
        bool resize = scale != scale_, move = resize || !same(at, at_);
        scale_ = scale;
        at_ = at;
        panel_.setColors([&](float level) { return panelColor(now, 1 + level * 0.6f); });
        if (dirty) outline_.setColor(edgeColor());
        if (move) { panel_.place(at, scale, resize); outline_.place(at, scale, resize); }
        for (size_t i = 0; i < keys_.size(); i++) {
            auto& k = keys_[i];
            if (dirty) { k.box.setColor(theme.off); k.text.setColor(theme.text); }
            float t = 1;
            bool pressed = k.pressed >= 0;
            if (pressed) {
                t = std::min(1.0f, static_cast<float>(now - k.pressed) / 0.2f);
                k.box.setColor(lerp(theme.on, theme.off, t));
                if (t >= 1) k.pressed = -1;
            }
            if (!move && !pressed) continue;
            float in = 0.003f * (1 - t);
            k.box.place(at, scale, resize, in);
            if (resize) k.text.setSize(Vec3{1, 1, 1} * scale);
            k.text.setPose(at * Pose{(menu::label(menu::kKeys[i]).pos - Vec3{in, 0, 0}) * scale, menu::kTextRot});
        }
        dirty = false;
    }

    bool dirty = true;

private:
    struct KeyView { Rounded box; Object text; double pressed = -1; };
    static std::string name(char id) {
        if (id == menu::kErase) return "Del";
        if (id == menu::kEnter) return "Enter";
        if (id == menu::kClear) return "Clear";
        if (id == menu::kClose) return "Close";
        return id == ' ' ? "Space" : std::string(1, id);
    }
    Rounded panel_, outline_;
    std::array<KeyView, menu::kKeys.size()> keys_;
    Pose at_;
    float scale_ = -1;
    double opened_ = 0;
} keyboard;

class MenuView {
public:
    bool open() const { return panel_.alive(); }

    void build() {
        close();
        panel_.build(menu::kPanel, menu::kPanelRadius, 18);
        outline_.build(menu::kOutline, menu::kPanelRadius + 0.006f);
        line_.build(menu::kLine, 1);
        card_.build(menu::kAbout, 0.012f);
        for (auto& p : pointers_) p = Object::shape(Shape::Ball, {0.01f, 0.01f, 0.01f}, {}, false);
        Vec3 at = menu::box(menu::kSearch).pos + Vec3{0.0045f, 0.0018f, 0.0018f};
        lens_.build({at, {0.002f, 0.014f, 0.014f}}, 1);
        glass_.build({at + Vec3{0.0005f, 0, 0}, {0.002f, 0.0095f, 0.0095f}}, 1);
        handle_ = Object::shape(Shape::Cube, kHandle, {}, false);
        title_ = Object::text(menu::kTitle.size, {});
        status_ = Object::text(menu::kStatus.size, {});
        footer_ = Object::text(menu::kFooter.size, {});
        for (int i = 0; i < menu::kButtonCount; i++) {
            rows_[idx(i)].box.build(menu::box(i), 1);
            rows_[idx(i)].text = Object::text(menu::label(i).size, {});
        }
        for (int i = 0; i < menu::kRows; i++)
            dots_[idx(i)].build({menu::lamp(i), {0.003f, menu::kDotSize, menu::kDotSize}}, 1);
        scale_ = opened_ = -1;
        dirty = true;
    }

    void close() {
        for (auto* o : {&title_, &status_, &footer_, &about_, &handle_, &pointers_[0], &pointers_[1]}) o->destroy();
        aboutShown_.clear();
        for (auto* o : {&panel_, &outline_, &line_, &card_, &lens_, &glass_}) o->destroy();
        for (auto& d : dots_) d.destroy();
        for (auto& r : rows_) { r.box.destroy(); r.text.destroy(); }
    }

    void flash(int button, double now) { flashed_ = button; flashedAt_ = now; }

    void grow() { opened_ = -1; }

    void draw(Pose hand, Vec3 fingertip, Vec3 const* second, double now) {
        auto const& theme = menu::kThemes[idx(menuSettings.theme)];
        bool changed = dirty;
        if (dirty) refresh(theme);
        bool blink = std::fmod(now, 1.0) < 0.5;
        if (searching && !::about && (changed || blink != blink_)) {
            rows_[0].text.setText(query.empty() ? (coding ? (sounding ? "Sound" : "Code") : "Search") + std::string(blink ? "|" : " ") : query + (blink ? "|" : " "));
            blink_ = blink;
        }
        dirty = false;
        if (now - statusAt_ > (menuSettings.slowFps ? 3 : 0.5)) {
            statusAt_ = now;
            std::string s = lobbyText(lobby);
            if (menuSettings.showFps) s = "FPS: " + std::to_string(static_cast<int>(fps + 0.5f)) + "   " + s;
            if (auto users = othersStatus(); !users.empty()) s += "   " + users;
            status_.setText(styled(s));
        }

        panel_.setColors([&](float level) { return panelColor(now, level); });
        if (menuSettings.rainbowText) {
            Color ink = rainbow(static_cast<float>(now) * 0.25f);
            for (auto* t : {&title_, &status_, &footer_, &about_}) t->setColor(ink);
            for (auto& row : rows_) if (row.shown) row.text.setColor(ink);
        }
        int pressed = flashed_;
        float sink = 0;
        if (flashed_ >= 0) {
            float t = std::min(1.0f, static_cast<float>(now - flashedAt_) / 0.2f);
            auto& r = rows_[idx(flashed_)];
            r.box.setColor(lerp(theme.text, r.color, t));
            sink = 0.003f * (1 - t);
            if (t >= 1) flashed_ = -1;
        }

        if (opened_ < 0) opened_ = now;
        float scale = menu::kScales[idx(menuSettings.size)] * growth(now, opened_);
        bool resize = scale != scale_;
        pointers_[0].setPose({fingertip, {}});
        if (second) pointers_[1].setPose({*second, {}});
        if (!resize && !changed && pressed < 0 && same(hand, at_)) return;
        at_ = hand;
        scale_ = scale;
        auto place = [&](Object& o, Vec3 at, Vec3 size, Quat rot) {
            if (resize) o.setSize(size * scale);
            o.setPose(hand * Pose{at * scale, rot});
        };
        auto placeText = [&](Object& o, menu::Label const& l, float in = 0) {
            place(o, l.pos - Vec3{in, 0, 0}, {1, 1, 1}, menu::kTextRot);
        };
        for (auto* o : {&panel_, &outline_, &line_, &card_}) o->place(hand, scale, resize);
        float icon = pressed == menu::kSearch ? sink : 0;
        for (auto* o : {&lens_, &glass_}) o->place(hand, scale, resize, icon);
        place(handle_, menu::box(menu::kSearch).pos + Vec3{0.0045f - icon, -0.0051f, -0.0051f}, kHandle,
              {-0.38268343f, 0, 0, 0.92387953f});
        placeText(title_, menu::kTitle);
        placeText(status_, menu::kStatus);
        placeText(footer_, menu::kFooter);
        if (about_.alive()) placeText(about_, {{0.064f, 0, menu::kAbout.pos.z + menu::kAbout.size.z / 2 - 0.009f - aboutHeight_ / 2}, {}});
        for (int i = 0; i < menu::kButtonCount; i++) {
            auto& r = rows_[idx(i)];
            if (!r.shown && !resize) continue;
            float in = i == pressed ? sink : 0;
            r.box.place(hand, scale, resize, in);
            placeText(r.text, menu::label(i), in);
            if (i < menu::kRows) dots_[idx(i)].place(hand, scale, resize, in);
        }
    }

    bool dirty = true;

private:
    struct Row { Rounded box; Object text; Color color; bool shown = true; };
    static size_t idx(int i) { return static_cast<size_t>(i); }

    void writeAbout(menu::Theme const& theme) {
        card_.setVisible(::about != nullptr);
        std::string text;
        int lines = 0;
        if (::about) {
            text = aboutPage(*::about, lerp(theme.on, theme.text, 0.45f), menuSettings.upper || menuSettings.smallCaps, lines);
            text = styled(text);
        }
        if (text != aboutShown_) {
            about_.destroy();
            aboutShown_ = text;
            aboutHeight_ = menu::kAboutLine * static_cast<float>(lines);
            if (!text.empty()) {
                about_ = Object::text({menu::kAboutWidth, aboutHeight_}, theme.text, true);
                about_.setText(text);
                scale_ = -1;
            }
        }
        about_.setColor(theme.text);
    }

    void refresh(menu::Theme const& theme) {
        card_.setColor(lerp(theme.off, {0, 0, 0, 1}, 0.6f));
        writeAbout(theme);
        for (auto* t : {&title_, &status_, &footer_}) t->setColor(theme.text);
        bool main = onMain();
        auto mods = main ? std::vector<Mod*>{} : openMods();
        int count = itemCount(), pages = menu::Navigator::pages(count, rowsShown());
        std::string page = std::to_string(openPage() + 1), title;
        if (!menuSettings.hideTitle)
            title = coding ? (sounding ? "Sound Search" : "Bot Code") : searching ? "Search" : main ? "HyperViper Menu" : nav.category == kEnabledTab ? "Enabled" : openCategory().name;
        if (::about) title = ::about->name;
        else if (!menuSettings.hidePages) title += (title.empty() ? "" : " ") + ("<color=white>[" + page + "]</color>");
        title_.setText(styled(title));
        std::string foot = menuSettings.hidePages ? "" : "Page " + page + " of " + std::to_string(pages);
        if (::about) foot = "The side buttons show the next mod";
        else if (!main) foot += (foot.empty() ? "" : "   ") + ("Hold " + std::string(askButton())) + " and press a mod to read about it";
        footer_.setText(styled(foot));
        outline_.setColor(edgeColor());
        line_.setColor(lerp(theme.on, theme.text, 0.6f));
        for (auto& d : dots_) d.setVisible(false);
        pointers_[0].setVisible(!menuSettings.hidePointer);
        pointers_[1].setVisible(searching && !menuSettings.hidePointer);
        lens_.setColor(theme.text);
        handle_.setColor(theme.text);
        if (searching && !::about) set(0, true, "", lerp(theme.off, {0, 0, 0, 1}, 0.55f), theme.text);
        for (int i = ::about ? 0 : firstRow(); i < menu::kRows; i++) {
            if (::about && i < menu::kRows - 1) { set(i, false, "", theme.off, theme.text); continue; }
            int item = itemAt(i);
            if (!::about && item >= count) {
                bool empty = (searching || nav.category == kEnabledTab) && count == 0 && i == firstRow();
                set(i, empty, searching ? nothingFound() : "Nothing is on yet", theme.off, theme.text);
                continue;
            }
            if (main && !::about) { set(i, true, mainRow(item), theme.off, theme.text); continue; }
            auto const& mod = ::about ? *::about : *mods[idx(item)];
            Color box = mod.enabled ? theme.on : theme.off;
            Color grey{0.35f, 0.35f, 0.35f};
            bool missing = !game::has(mod.need);
            std::string check = menuSettings.checkboxes && mod.kind == Mod::Toggle ? (mod.enabled ? "[x] " : "[  ] ") : "";
            set(i, true, check + mod.label() + (missing ? " (not in this version)" : ""),
                missing || !unlocked(mod) ? lerp(box, grey, 0.7f) : box, theme.text);
            dots_[idx(i)].setVisible(mod.kind == Mod::Toggle);
            dots_[idx(i)].setColor(mod.enabled ? theme.text : lerp(theme.off, {0, 0, 0, 1}, 0.55f));
        }
        Color side = menuSettings.swapColors ? theme.on : theme.off;
        set(menu::kPrevious, true, "<", side, theme.text);
        set(menu::kNext, true, ">", side, theme.text);
        set(menu::kLeave, game::has(game::Need::Leave) && !menuSettings.hideLeave, "Disconnect", side, theme.text);
        set(menu::kBack, ::about || (!main && (searching || !menuSettings.hideReturn)), "Return", side, theme.text);
        Color lens = searching != menuSettings.swapColors ? theme.on : theme.off;
        bool search = searching || !menuSettings.hideSearch;
        set(menu::kSearch, search, "", lens, theme.text);
        glass_.setColor(lens);
        lens_.setVisible(search);
        glass_.setVisible(search);
        handle_.setVisible(search);
        statusAt_ = -1;
    }

    void set(int i, bool shown, std::string const& text, Color box, Color ink) {
        auto& r = rows_[idx(i)];
        r.color = box;
        r.shown = shown;
        r.box.setVisible(shown);
        r.text.setVisible(shown);
        if (!shown) return;
        r.box.setColor(box);
        r.text.setColor(ink);
        bool arrow = i == menu::kPrevious || i == menu::kNext;
        r.text.setText(arrow ? text : styled(text));
    }

    static constexpr Vec3 kHandle{0.002f, 0.0026f, 0.0085f};
    Rounded panel_, outline_, line_, card_, lens_, glass_;
    std::array<Rounded, menu::kRows> dots_;
    Object title_, status_, footer_, about_, handle_, pointers_[2];
    std::string aboutShown_;
    float aboutHeight_ = 0;
    Pose at_;
    bool blink_ = false;
    std::array<Row, menu::kButtonCount> rows_;
    int flashed_ = -1;
    double flashedAt_ = 0, statusAt_ = -1, opened_ = -1;
    float scale_ = -1;
} view;

void feedback(bool left, bool key = false) {
    constexpr float kVolumes[]{0, 0.25f, 0.6f, 1};
    constexpr int kComputerKey = 66;
    float volume = kVolumes[menuSettings.volume];
    if (volume > 0 && key) game::playGameSound(kComputerKey, left, volume * 0.6f);
    else if (volume > 0) game::playClick(menuSettings.sound, volume);
    if (menuSettings.haptics) game::vibrate(left, menuSettings.haptics == 2 ? 0.8f : 0.35f, 0.04f);
}
void putInFront(Frame const& f) { spot = {f.head.pos, yawOf(f.head.rot)}; }
void search(bool on, Frame const& f) {
    searching = on;
    coding = sounding = wrongCode = false;
    query.clear();
    foundPage = 0;
    about = nullptr;
    quietUntil = f.time + 0.3;
    if (on) putInFront(f);
    else keyboard.close();
    view.grow();
}

bool onWatch() { return menuSettings.watch && game::has(game::Need::Body); }
bool floats() { return menuSettings.imgui || onWatch(); }

bool onScreen = false;
void askForCode(Frame const& f) {
    if (!onScreen) if (!floats() || !game::has(game::Need::Panel)) search(true, f);
    query.clear();
    about = nullptr;
    coding = true, sounding = false, wrongCode = false;
}
void enterCode(Frame const& f) {
    if (!bot::setCode(query)) { wrongCode = true; return; }
    saveMods();
    if (searching) search(false, f);
    coding = false;
    query.clear();
}
void askForSound(Frame const& f) {
    if (!onScreen) if (!floats() || !game::has(game::Need::Panel)) search(true, f);
    query.clear();
    about = nullptr;
    coding = true, sounding = true, wrongCode = false;
}
void enterSound(Frame const& f) {
    searchSoundboard(query);
    if (searching) search(false, f);
    coding = false;
    sounding = false;
    query.clear();
}

struct { int button = -1, count = 0; MenuNote::Item mod; } lastPress;
void remember(int button) { lastPress.button = button, lastPress.count = (lastPress.count + 1) % 10; }

bool pressMod(Mod& mod, Frame& f) {
    if (!unlocked(mod)) return false;
    press(mod, f);
    lastPress.mod = itemOf(mod);
    if (bot::wantsCode()) askForCode(f);
    if (takeSoundboardQuery()) askForSound(f);
    return true;
}

void typeKey(char id) {
    about = nullptr;
    wrongCode = false;
    if (id == menu::kClear) query.clear();
    else if (id == menu::kErase) { if (!query.empty()) query.pop_back(); }
    else if (coding && sounding) { if (query.size() < menu::kMaxQuery) query += static_cast<char>(std::tolower(static_cast<unsigned char>(id))); }
    else if (coding) { if (id != ' ' && query.size() < 4) query += id; }
    else if (query.size() < menu::kMaxQuery) query += static_cast<char>(std::tolower(static_cast<unsigned char>(id)));
}

void onKey(int key, bool left, Frame& f) {
    char id = menu::kKeys[static_cast<size_t>(key)].id;
    keyboard.flash(key, f.time);
    feedback(left, true);
    if (id == menu::kEnter && coding) { if (sounding) enterSound(f); else enterCode(f); }
    else if (id == menu::kEnter) {
        auto found = foundMods();
        if (found.empty() || !pressMod(*found[0], f)) return;
        remember(firstRow());
    } else if (id == menu::kClose) search(false, f);
    else typeKey(id);
    if (id != menu::kEnter) foundPage = 0;
    view.dirty = keyboard.dirty = true;
}

void onButton(int button, bool left, Frame& f) {
    if (about && (button == menu::kPrevious || button == menu::kNext)) nextAbout(button == menu::kNext ? 1 : -1);
    else if (button == menu::kPrevious || button == menu::kNext) {
        int by = button == menu::kNext ? 1 : -1, pages = menu::Navigator::pages(itemCount(), rowsShown());
        openPage() = (openPage() + by + pages) % pages;
    } else if (button == menu::kSearch && !searching && menuSettings.hideSearch) return;
    else if (button == menu::kSearch) search(!searching, f);
    else if (button == menu::kBack && about) about = nullptr;
    else if (button == menu::kBack && searching) search(false, f);
    else if (button == menu::kLeave) { if (!game::has(game::Need::Leave) || menuSettings.hideLeave) return; game::leaveLobby(); }
    else if (button == menu::kBack) { if (nav.category < 0 || menuSettings.hideReturn) return; nav.back(); }
    else if (about) { if (button != menu::kRows - 1 || !pressMod(*about, f)) return; }
    else {
        int item = itemAt(button);
        if (item < 0 || button < firstRow() || item >= itemCount()) return;
        if (onMain()) {
            nav.open(categoryAt(item));
        } else if (asking) {
            about = openMods()[static_cast<size_t>(item)];
        } else {
            if (!pressMod(*openMods()[static_cast<size_t>(item)], f)) return;
            openPage() = std::min(openPage(), menu::Navigator::pages(itemCount(), rowsShown()) - 1);
        }
    }
    feedback(left);
    remember(button);
    view.flash(button, f.time);
    view.dirty = keyboard.dirty = true;
}

imgui_menu::Picture const& letters() {
    static imgui_menu::Picture once = imgui_menu::start();
    return once;
}

constexpr int kRingTheme = 9;

class Window {
public:
    bool usable() const { return !failed_ && game::has(game::Need::Panel); }
    bool isOpen() const { return open_; }

    void prepare() {
        if (failed_ || panel_.alive()) return;
        auto& picture = letters();
        failed_ = !panel_.create(picture.pixels, picture.width, picture.height);
        if (failed_) LOGE("couldn't make the ImGui Menu, so the normal one is used");
        else panel_.setVisible(false);
    }
    void open(Frame const& f) {
        putHere(f);
        open_ = true;
        drawn_ = -1;
        openedAt_ = f.time;
        if (onWatch() && !std::exchange(toured_, true)) tab_ = static_cast<int>(categories().size()) + (menuSettings.hideSearch ? 1 : 2);
        waitTrigger_ = waitGrip_ = true;
        panel_.setVisible(true);
    }
    void close() {
        open_ = dragging_ = asked_ = wasDown_ = coding = sounding = false;
        about = nullptr;
        panel_.setVisible(false);
        beam_.setVisible(false);
        tip_.setVisible(false);
    }

    void update(Frame& f) {
        prepare();
        if (failed_) return close();
        bool tap = tapped(f);
        if (tap) feedback(false);
        if (tap || f.pressed(menuSettings.rightHand ? &game::Input::b : &game::Input::y)) open_ ? close() : open(f);
        menuOpen = open_;
        if (!open_) return;
        if (length(f.pos + place_.pos - f.head.pos) > 3) putHere(f);
        float size = 0.7f * menu::kScales[static_cast<size_t>(menuSettings.size)];
        auto pointer = point(f, size);
        if (float out = unfolded(f); out < 1) {
            auto face = watchFace(f.left);
            Pose to = at(f);
            if (face) to.pos = face->pos + (to.pos - face->pos) * out;
            panel_.setPose(to, size * std::max(0.05f, out));
            pointer = {};
        } else panel_.setPose(at(f), size);
        if (drawn_ >= 0 && f.time - drawn_ < 1.0 / 36) return;
        std::vector<Mod*> mods;
        auto view = describe(f, mods, onWatch());
        bool down = pointer.on && pointer.down;
        if (down && !wasDown_) asked_ = asking;
        view.asking = asking || (asked_ && (down || wasDown_));
        wasDown_ = down;
        auto did = imgui_menu::draw(pointer, view, drawn_ < 0 ? 0.016f : std::min(static_cast<float>(f.time - drawn_), 0.1f));
        drawn_ = f.time;
        imgui_menu::mesh(shape_);
        panel_.setMesh(shape_);
        obey(did, mods, view.asking, menuSettings.rightHand && !onWatch(), f);
    }

    void note(Frame const& f, MenuNote& n) {
        Pose p = at(f);
        Vec3 d = forward(p.rot);
        n.where = MenuNote::Window, n.at = p.pos, n.yaw = std::atan2(d.x, d.z), n.pitch = -std::asin(std::clamp(d.y, -1.0f, 1.0f));
        noteList(n);
    }
    void noteList(MenuNote& n) {
        bool every = tab_ == all_;
        n.searching = !coding && !every && tab_ > static_cast<int>(categories().size());
        auto mods = coding ? std::vector<Mod*>{} : n.searching ? foundMods() : tabMods();
        int first = n.searching ? 1 : 0, rows = menu::kRows - first, count = static_cast<int>(mods.size());
        n.page = std::min(top_, std::max(0, count - 1)) / rows, n.pages = menu::Navigator::pages(count, rows);
        n.title.code = codeOf(coding && !sounding ? kCodePage : n.searching ? kSearchPage : every ? kMainMenu : tab_ == kEnabledTab ? kEnabledList : tabName(categories()[static_cast<size_t>(categoryAt(tab_) - 1)].name));
        n.title.value = tab_ == kEnabledTab ? count : 0;
        for (int i = 0; i < rows && n.page * rows + i < count; i++) n.rows[static_cast<size_t>(i + first)] = itemOf(*mods[static_cast<size_t>(n.page * rows + i)]);
    }

#ifdef HV_STEAM
    void onScreenFrame(Frame& f) {
        letters();
        auto& d = steam::desktop;
        std::vector<Mod*> mods;
        auto view = describe(f, mods);
        steam::typing = view.searching;
        steam::overMenu = d.mouseOn;
        imgui_menu::Pointer pointer{d.mouseOn != 0, d.mouseX, d.mouseY, d.mouseDown != 0, d.scroll};
        view.asking = asking && !steam::typing;
        auto did = imgui_menu::draw(pointer, view, f.dt);
        if (view.searching && d.typed && did.tab < 0 && did.row < 0 && !did.key) did.key = static_cast<char>(d.typed);
        imgui_menu::mesh(shape_);
        obey(did, mods, view.asking, false, f);
    }
    void leaveScreen() { coding = sounding = steam::typing = steam::overMenu = false; about = nullptr; query.clear(); }
    game::PanelMesh const& shape() const { return shape_; }
#endif

private:
    void obey(imgui_menu::Clicked const& did, std::vector<Mod*> const& mods, bool reading, bool left, Frame& f) {
        if (did.tab >= 0) {
            tab_ = did.tab;
            top_ = 0;
            about = nullptr;
            coding = sounding = false;
            query.clear();
            feedback(left);
        } else if (did.turn) {
            page_ += did.turn;
            feedback(left);
        } else if (did.leave) {
            game::leaveLobby();
            feedback(left);
        } else if (did.back) {
            about = nullptr;
            feedback(left);
        } else if (did.key) {
            feedback(left, true);
            if (did.key == menu::kClose && coding) { coding = sounding = false; query.clear(); }
            else if (did.key == menu::kEnter && coding) { if (sounding) enterSound(f); else enterCode(f); }
            else if (did.key == menu::kClose) { tab_ = kEnabledTab; query.clear(); }
            else if (did.key != menu::kEnter) typeKey(did.key);
            else if (auto found = foundMods(); !found.empty()) pressMod(*found[0], f);
        } else if (did.row >= 0 && did.row < static_cast<int>(mods.size())) {
            auto* mod = mods[static_cast<size_t>(did.row)];
            if (reading && !about) about = mod;
            else if (!pressMod(*mod, f)) return;
            bool finding = tab_ != all_ && tab_ > static_cast<int>(categories().size());
            int item = (onWatch() && !onScreen && !about ? first_ : 0) + did.row, rows = menu::kRows - finding;
            if (!about) top_ = item / rows * rows;
            remember(about ? menu::kRows - 1 : item % rows + finding);
            feedback(left);
        }
    }

    Pose at(Frame const& f) const { return {f.pos + place_.pos, place_.rot}; }
    void putHere(Frame const& f) {
        Vec3 ahead = flat(forward(f.head.rot));
        if (length(ahead) < 0.5f) ahead = {0, 0, 1};
        place_ = {f.head.pos + ahead * (onWatch() ? 0.6f : 0.85f) + Vec3{0, -0.05f, 0} - f.pos, lookAlong(ahead)};
        dragging_ = false;
    }

    float unfolded(Frame const& f) const {
        if (!onWatch()) return 1;
        float left = 1 - std::clamp(static_cast<float>(f.time - openedAt_) / 0.35f, 0.0f, 1.0f);
        return 1 - left * left * left;
    }

    bool tapped(Frame const& f) {
        auto face = onWatch() ? watchFace(f.left) : std::nullopt;
        if (!face) return tapReady_ = false;
        float away = length(f.right.pos + rotate(f.right.rot, menu::kFingertip) - face->pos) / game::monkeySize();
        if (away > 0.075f) tapReady_ = true;
        if (away > 0.045f || !tapReady_) return false;
        tapReady_ = false;
        return true;
    }

    void touch(Frame const& f, Pose const& window, float size, imgui_menu::Pointer& p) {
        using namespace imgui_menu;
        Vec3 end = f.right.pos + rotate(f.right.rot, menu::kFingertip);
        bool show = !menuSettings.hidePointer;
        if (show && !tip_.alive()) tip_ = Object::shape(Shape::Ball, {0.012f, 0.012f, 0.012f}, {}, false);
        tip_.setVisible(show);
        tip_.setColor(menu::kThemes[static_cast<size_t>(menuSettings.theme)].text);
        tip_.setPose({end, {}});
        p = {};
        if (dragging_) { touchReady_ = pressing_ = false; return; }
        Vec3 tip = rotate(inverse(window.rot), end - window.pos);
        float x = (tip.x / size + 0.5f) * kWidth, y = kHeight * 0.5f - tip.y / size * kWidth;
        bool over = tip.z < 0.1f && x >= 0 && x <= kWidth && y >= 0 && y <= kHeight;
        near_ = over && tip.z > -0.25f;
        if (!over || tip.z < -0.1f) { touchReady_ = over, pressing_ = false; return; }
        if (tip.z < -0.02f) touchReady_ = true, pressing_ = false;
        else if (tip.z > -0.005f && touchReady_) pressing_ = true;
        p.on = true, p.x = x, p.y = y, p.down = pressing_;
    }

    imgui_menu::Pointer point(Frame& f, float size) {
        using namespace imgui_menu;
        bool left = menuSettings.rightHand && !onWatch();
        constexpr Quat kFingers{menu::kHalf, 0, 0, menu::kHalf};
        Pose hand = left ? f.left : f.right;
        hand.rot = hand.rot * kFingers;
        bool &grab = left ? f.in.leftGrab : f.in.rightGrab, held = grab;
        float &trigger = left ? f.in.leftTrigger : f.in.rightTrigger, pull = trigger;
        if (!held) waitGrip_ = false;
        if (pull < 0.5f) waitTrigger_ = false;
        if (dragging_) {
            if (held) {
                Pose to = hand * inHand_;
                place_ = {to.pos - f.pos, lookAlong(forward(to.rot))};
            } else dragging_ = false;
        }
        Pose window = at(f);
        Pointer p;
        Vec3 from = rotate(inverse(window.rot), hand.pos - window.pos), d = rotate(inverse(window.rot), forward(hand.rot));
        float t = d.z > 0.01f ? -from.z / d.z : -1;
        Vec3 hit = (from + d * t) * (1 / size);
        p.x = (hit.x + 0.5f) * kWidth;
        p.y = kHeight * 0.5f - hit.y * kWidth;
        p.on = t > 0 && t < 5 && p.x >= 0 && p.x <= kWidth && p.y >= 0 && p.y <= kHeight;
        p.down = pull > 0.5f && !dragging_ && !waitTrigger_;
        p.scroll = (left ? f.in.leftStick : f.in.rightStick).y;
        near_ = false;
        if (onWatch()) touch(f, window, size, p);
        else tip_.setVisible(false);
        bool show = p.on && !onWatch() && !menuSettings.hidePointer;
        if (show && !beam_.alive()) beam_ = Object::shape(Shape::Cube, {}, {}, false);
        beam_.setVisible(show);
        if (show) {
            beam_.setColor(menu::kThemes[static_cast<size_t>(menuSettings.theme)].on);
            beam_.setSize({0.004f, 0.004f, t});
            beam_.setPose({hand.pos + forward(hand.rot) * (t / 2), hand.rot});
        }
        if (p.on && !dragging_ && held && !waitGrip_) {
            dragging_ = true;
            Quat back = inverse(hand.rot);
            inHand_ = {rotate(back, window.pos - hand.pos), back * window.rot};
        }
        if (!p.on && held) waitGrip_ = true;
        if (!p.on && pull > 0.5f) waitTrigger_ = true;
        aimed = p.on || dragging_ || near_;
        if (p.on || dragging_) grab = false;
        if ((p.on || dragging_) && !onWatch()) trigger = 0;
        return p;
    }

    std::vector<Mod*> tabMods() {
        if (tab_ == all_) {
            std::vector<Mod*> every;
            for (auto& c : categories()) for (auto& m : c.mods) every.push_back(&m);
            if (menuSettings.alphabetical) std::stable_sort(every.begin(), every.end(), [](Mod* a, Mod* b) { return before(a->name, b->name); });
            return every;
        }
        auto inHand = nav;
        nav.category = categoryAt(tab_);
        auto mods = openMods();
        nav = inHand;
        return mods;
    }

    imgui_menu::View describe(Frame const& f, std::vector<Mod*>& mods, bool hologram = false) {
        using imgui_menu::kWatchFound, imgui_menu::kWatchPage;
        imgui_menu::View v;
        v.hologram = hologram;
        for (int i = 0; i <= static_cast<int>(categories().size()); i++) v.tabs.push_back(mainRow(i));
        int find = static_cast<int>(v.tabs.size());
        if (!menuSettings.hideSearch) v.tabs.push_back("Search");
        all_ = hologram ? static_cast<int>(v.tabs.size()) : -1;
        if (hologram) v.tabs.push_back("All Mods");
        tab_ = std::min(tab_, static_cast<int>(v.tabs.size()) - 1);
        v.tab = tab_;
        v.searching = (tab_ == find && tab_ != all_) || coding;
        v.query = query;
        v.prompt = coding ? (sounding ? "Sound" : "Code") : "Search";
        v.hint = "Hold " + std::string(askButton()) + ": info";
        if (about) {
            auto words = aboutMod(*about);
            v.title = about->name, v.what = words.what, v.how = words.how;
            mods = {about};
            v.searching = false;
        } else if (v.searching) mods = foundMods();
        else mods = tabMods();
        if (hologram && !about) {
            int per = v.searching ? kWatchFound : kWatchPage, count = static_cast<int>(mods.size());
            if (std::exchange(pagedTab_, tab_) != tab_ || std::exchange(pagedQuery_, query) != query) page_ = 0;
            v.pages = menu::Navigator::pages(count, per);
            page_ = (page_ + v.pages) % v.pages;
            v.page = page_;
            bool turned = std::exchange(first_, page_ * per) != page_ * per;
            mods.assign(mods.begin() + std::min(first_, count), mods.begin() + std::min(first_ + per, count));
            if (turned || top_ < first_ || top_ >= first_ + per) top_ = first_;
        }
        for (auto* m : mods) {
            imgui_menu::Row r;
            r.kind = m->kind == Mod::Toggle ? r.Toggle : m->kind == Mod::Action ? r.Action : r.Choice;
            r.name = m->note ? m->label() : m->name;
            if (m->kind == Mod::Choice) r.value = m->options[static_cast<size_t>(*m->value)];
            r.on = m->enabled;
            r.id = m;
            if (!game::has(m->need)) r.note = "Not in this version of the game";
            else if (!unlocked(*m)) r.note = "Locked in this lobby";
            r.usable = r.note.empty();
            v.rows.push_back(std::move(r));
        }
        v.rings = menuSettings.theme == kRingTheme;
        v.empty = v.searching ? nothingFound() : "Nothing is on yet";
        if (f.time - statusAt_ > (menuSettings.slowFps ? 3 : 0.5) || shownLobby_ != lobby) {
            statusAt_ = f.time;
            shownLobby_ = lobby;
            status_ = lobbyText(lobby);
            if (menuSettings.showFps) status_ += "   " + std::to_string(static_cast<int>(fps + 0.5f)) + " fps";
            if (auto users = othersStatus(); !users.empty()) status_ += "   " + users;
        }
        v.status = status_;
        v.locked = !modsAllowed(lobby);
        v.canLeave = game::has(game::Need::Leave) && !menuSettings.hideLeave;
        auto const& theme = menu::kThemes[static_cast<size_t>(menuSettings.theme)];
        v.top = panelColor(f.time, 0), v.bottom = panelColor(f.time, 1);
        v.off = theme.off, v.on = theme.on;
        v.text = menuSettings.rainbowText ? rainbow(static_cast<float>(f.time) * 0.25f) : theme.text;
        return v;
    }

    game::Panel panel_;
    game::PanelMesh shape_;
    Object beam_, tip_;
    Pose place_, inHand_;
    bool open_ = false, failed_ = false, dragging_ = false, waitTrigger_ = false, waitGrip_ = false;
    bool asked_ = false, wasDown_ = false;
    bool tapReady_ = false, touchReady_ = false, toured_ = false, near_ = false, pressing_ = false;
    int page_ = 0, first_ = 0, pagedTab_ = -1;
    std::string pagedQuery_;
    int tab_ = 1, top_ = 0, all_ = -1;
    double openedAt_ = 0;
    double drawn_ = -1, statusAt_ = -100;
    Lobby shownLobby_ = Lobby::Unknown;
    std::string status_;
} window;

MenuNote yourMenu(Frame const& f) {
    MenuNote n;
    if (!menuOpen) return n;
    n.where = MenuNote::Hand;
    n.size = menuSettings.size, n.rightHand = menuSettings.rightHand, n.flip = menuSettings.flip;
    n.rainbow = menuSettings.rainbow, n.outline = menuSettings.outline;
    n.pressed = lastPress.button, n.presses = lastPress.count, n.did = lastPress.mod;
    if (window.isOpen()) window.note(f, n);
    else if (onScreen) window.noteList(n);
    else {
        if (searching) {
            Quat turn = menu::floatingMenu(spot).rot * inverse(menu::kFacing);
            n.where = MenuNote::Floating, n.at = menu::floatingMenu(spot).pos, n.yaw = yawOf(turn);
        }
        n.searching = searching && !coding;
        bool main = onMain();
        auto mods = main ? std::vector<Mod*>{} : openMods();
        int count = itemCount();
        n.page = openPage(), n.pages = menu::Navigator::pages(count, rowsShown());
        n.title.code = codeOf(coding && !sounding ? kCodePage : searching ? kSearchPage : main ? kMainMenu : nav.category == kEnabledTab ? kEnabledList : tabName(openCategory().name));
        n.title.value = count;
        for (int i = firstRow(); i < menu::kRows && itemAt(i) < count; i++) {
            int item = itemAt(i);
            auto& row = n.rows[static_cast<size_t>(i)];
            if (!main) row = itemOf(*mods[static_cast<size_t>(item)]);
            else if (item == kEnabledTab) row = {codeOf(kEnabledList), static_cast<int>(enabledMods().size())};
            else row = {codeOf(tabName(mainRow(item))), 0};
        }
    }
    if (about) {
        n.reading = true;
        n.title = itemOf(*about);
        n.rows = {};
        n.rows.back() = n.title;
    }
    return n;
}

void updateMenu(Frame& f) {
    asking = f.in.a || (menuSettings.rightHand && f.in.x);
    takeForMenu(f.in);
    aimed = false;
    static std::string botStatus;
    if (botStatus != bot::status()) botStatus = bot::status(), view.dirty = true;
    static bool windowed = floats(), wristed = onWatch();
    menuWatch(onWatch() && window.usable() ? &f : nullptr);
#ifdef HV_STEAM
    if (int key = std::exchange(steam::desktop.toggle, 0); key == 2 || (key == 1 && !steam::typing)) {
        onScreen = !onScreen;
        if (searching) search(false, f);
        if (view.open()) view.close();
        window.close();
        window.leaveScreen();
    }
    if (onScreen) { menuOpen = true; window.onScreenFrame(f); return; }
#endif
    if (floats() && window.usable()) {
        if (searching) search(false, f);
        if (view.open()) { view.close(); about = nullptr; }
        window.prepare();
        if (bool wrist = onWatch(); !windowed || wristed != wrist) {
            window.close();
            if (!wrist) window.open(f);
            wristed = wrist;
        }
        windowed = true;
        window.update(f);
        if (window.usable()) return;
    }
    if (windowed) { window.close(); query.clear(); view.dirty = true; }
    windowed = false;
    bool onRight = menuSettings.rightHand;
    auto button = onRight ? &game::Input::b : &game::Input::y;
    if (searching) {
        if (f.pressed(button) || length(f.head.pos - spot.head) > menu::kFollow) putInFront(f);
    }
    menuOpen = searching || f.in.*button;
    if (!menuOpen) {
        for (auto& finger : fingers) finger.press(-1, f.time);
        if (view.open()) view.close();
        about = nullptr;
        if (menuSettings.hideReturn) nav.back();
        return;
    }
    if (!view.open()) view.build();
    auto tip = [&f](bool left) { Pose h = left ? f.left : f.right; return h.pos + rotate(h.rot, menu::kFingertip); };
    auto size = [] { return menu::kScales[static_cast<size_t>(menuSettings.size)]; };
    auto place = [&f] {
        if (searching) return menu::floatingMenu(spot);
        Pose hand = menuSettings.rightHand ? f.right : f.left;
        if (menuSettings.rightHand != menuSettings.flip) hand.rot = hand.rot * Quat{0, 0, 1, 0};
        return hand;
    };
    for (bool left : {false, true}) {
        if (!searching && left != onRight) continue;
        Vec3 off = rotate(inverse(place().rot), tip(left) - place().pos) * (1 / size()) - menu::kPanel.pos;
        if (std::fabs(off.x) < 0.12f && std::fabs(off.y) < 0.24f && std::fabs(off.z) < 0.27f) aimed = true;
        int touched = menu::touchedButton(place(), size(), tip(left)), key = -1;
        if (searching && touched < 0) key = menu::touchedKey(menu::floatingKeys(spot, size()), size(), tip(left));
        bool pressed = fingers[left].press(touched >= 0 ? touched : key, f.time, key >= 0 ? menu::kKeyCooldown : menu::kCooldown);
        if (!pressed || f.time < quietUntil) continue;
        if (touched >= 0) onButton(touched, left, f);
        else onKey(key, left, f);
    }
    if (searching) {
        if (!keyboard.open()) keyboard.build(f.time);
        keyboard.draw(menu::floatingKeys(spot, size()), size(), f.time);
    }
    Vec3 second = tip(!onRight);
    view.draw(place(), tip(onRight), searching ? &second : nullptr, f.time);
}

}

static double seconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

void beforeMovement() { beforeMovement(seconds()); }
#ifdef HV_STEAM
static std::string folder;
void setSaveFolder(char const* f) { folder = f; }
std::string configFolder() { return folder; }
static std::string saveFile() { return folder + "/hyperviper-steam-menu.txt"; }
imgui_menu::Picture const& menuLetters() { return letters(); }
game::PanelMesh const* screenMenu() { return onScreen ? &window.shape() : nullptr; }
#else
static std::string saveFile() {
    for (std::string dir : {"/sdcard/Android/data/com.AnotherAxiom.GorillaTag/files",
                            "/data/data/com.AnotherAxiom.GorillaTag/files"})
        if (access(dir.c_str(), W_OK) == 0) return dir + "/hyperviper-menu.txt";
    LOGE("nowhere to save settings");
    return "";
}
#endif

void modFrame() {
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        if (auto path = saveFile(); !path.empty()) loadMods(path, std::filesystem::path(path).replace_filename("private-platforms.txt").string());
    }
    modFrame(seconds());
    if (double wait = frameWait(seconds()); wait > 0) std::this_thread::sleep_for(std::chrono::duration<double>(wait));
}

void beforeMovement(double now) {
    if (!active || !modsAllowed(classifyLobby(game::lobbyInfo()))) return;
    auto in = game::input();
    if (in) takeForMenu(*in);
    changeMovement(in && in->rightGrab);
    if (in && predictionsOn()) predictHands(now, *in);
}

static float frameTime = 0.014f;
void beforeRig() { restoreRig(); }
static bool allowedNow() { return active && modsAllowed(classifyLobby(game::lobbyInfo())); }
void afterRig() {
    if (!allowedNow()) return;
    poseRig();
    bot::posed(frameTime);
}
bool beforeBend() {
    if (allowedNow()) return bendRig();
    restoreRig();
    return false;
}

void modFrame(double now) {
    restoreMovement();
    restoreHands();
    game::tidyProjectiles();
    static double last = -1;
    static game::Input was{};
    float dt = last < 0 ? 0.014f : std::clamp(static_cast<float>(now - last), 0.001f, 0.05f);
    last = now;
    frameTime = dt;
    fps += (1 / dt - fps) * 0.05f;
    Lobby current = classifyLobby(game::lobbyInfo());
    if (current != lobby) {
        lobby = current;
        view.dirty = true;
    }
    bool together = lobby == Lobby::Private || lobby == Lobby::Modded;
    if (!together) leaveOthers(now, lobby != Lobby::NotInRoom);
    if (active && !modsAllowed(lobby)) {
        active = false;
        pauseMods();
    }
    auto in = game::input();
    auto left = game::hand(true), right = game::hand(false), head = game::head();
    if (!in || !left || !right || !head) return;
    if (!active && modsAllowed(lobby)) {
        active = true;
        resumeMods();
    }
    game::watchRig(beforeRig, afterRig, beforeBend);
    Frame f{*in, was, *head, *left, *right, game::velocity(), game::position(), dt, now};
    was = *in;
#ifdef HV_STEAM
    steam::aim(f.right);
    if (active && steam::desktop.turn != 0 && !steam::typing) game::turn(steam::desktop.turn);
#endif
    Vec3 vel = f.vel, pos = f.pos;

    updateMenu(f);
    micFrame(f);
    if (!active) return;
    tickMods(f);
    if (together) othersFrame(f, yourMenu);
    if (game::has(game::Need::Move)) {
        bool moved = length(f.pos - pos) > 0;
        if (moved) game::setPosition(f.pos);
        if (moved || length(f.vel - vel) > 0) game::setVelocity(f.vel);
    }
}
