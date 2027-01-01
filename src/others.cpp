#include "others.hpp"

#include <algorithm>
#include <charconv>
#include <climits>
#include <cstdio>
#include <map>
#include <utility>
#include <vector>

#include "about.hpp"
#include "rounded.hpp"

using game::Object, game::Shape;

bool hideFromOthers = false;

unsigned codeOf(std::string_view name) {
    unsigned h = 2166136261u;
    for (char c : name) h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
    h = (h ^ h >> 24) & 0xffffff;
    return h ? h : 1;
}
std::string tabName(std::string const& category) { return "#" + category; }
MenuNote::Item itemOf(Mod const& m) { return {codeOf(m.name), m.kind == Mod::Choice ? *m.value : m.enabled}; }

namespace {

constexpr int kStep = 20;
constexpr int kMostValue = 35;
constexpr double kPause = 0.25;
constexpr float kReadable = 15;
constexpr size_t kMostMenus = 6;
constexpr double kGone = 0.5;
constexpr int kFirstThemes = 9, kOldTheme = 3;
constexpr unsigned kThemeBits = 27, kMostThemes = 15;
static_assert(menu::kThemes.size() <= kFirstThemes + kMostThemes && Visuals::kNames.size() + Effects::kNames.size() <= kThemeBits);

struct Known { std::string text; Mod const* mod = nullptr; };
Known const* known(unsigned code) {
    static std::map<unsigned, Known> const all = [] {
        std::map<unsigned, Known> m;
        for (auto& c : categories()) {
            m[codeOf(tabName(c.name))] = {c.name};
            for (auto& mod : c.mods) m[codeOf(mod.name)] = {mod.name, &mod};
        }
        m[codeOf(kMainMenu)] = {"HyperViper Menu"}, m[codeOf(kEnabledList)] = {"Enabled"};
        m[codeOf(kSearchPage)] = {"Search"}, m[codeOf(kCodePage)] = {"Bot Code"};
        return m;
    }();
    auto at = all.find(code);
    return at == all.end() ? nullptr : &at->second;
}
std::string wordsFor(MenuNote::Item i) {
    auto* k = known(i.code);
    if (!k) return "Something new";
    if (i.code == codeOf(kEnabledList)) return "Enabled (" + std::to_string(i.value) + ")";
    if (!k->mod || k->mod->kind != Mod::Choice) return k->text;
    auto const& options = k->mod->options;
    return k->text + (static_cast<size_t>(i.value) < options.size() ? ": " + std::string(options[static_cast<size_t>(i.value)]) : "");
}

struct Reader {
    std::string_view left;
    bool ok = true;
    int number(int least, int most, int base = 10) {
        unsigned bits = 0;
        int n = 0;
        auto* end = left.data() + left.size();
        auto r = base == 16 ? std::from_chars(left.data(), end, bits, 16) : std::from_chars(left.data(), end, n);
        if (base == 16) n = static_cast<int>(bits);
        if (r.ec != std::errc() || (base != 16 && (n < least || n > most))) { ok = false; return 0; }
        left.remove_prefix(static_cast<size_t>(r.ptr - left.data()));
        return n;
    }
    void skip(char c) {
        if (left.empty() || left[0] != c) ok = false;
        else left.remove_prefix(1);
    }
    int any() { skip(','); return ok ? number(INT_MIN, INT_MAX) : 0; }
    int next(int least, int most) { return std::clamp(any(), least, most); }
    void finish() {
        while (ok && !left.empty() && left[0] != ';') left.remove_prefix(1);
    }
    Vec3 place() {
        constexpr int kFar = 40000;
        float x = static_cast<float>(next(-kFar, kFar)), y = static_cast<float>(next(-kFar, kFar)), z = static_cast<float>(next(-kFar, kFar));
        return Vec3{x, y, z} * (1.0f / kStep);
    }
    MenuNote::Item item() {
        MenuNote::Item i;
        if (left.size() < 7) { ok = false; return i; }
        auto code = left.substr(0, 6);
        auto r = std::from_chars(code.data(), code.data() + 6, i.code, 16);
        char v = left[6];
        i.value = v >= '0' && v <= '9' ? v - '0' : v >= 'a' && v <= 'z' ? v - 'a' + 10 : -1;
        if (r.ec != std::errc() || r.ptr != code.data() + 6 || i.value < 0) ok = false;
        left.remove_prefix(7);
        return i;
    }
};
int steps(float metres) { return static_cast<int>(std::lround(std::clamp(metres, -1999.0f, 1999.0f) * kStep)); }

class TheirMenu {
public:
    bool open() const { return panel_.alive(); }
    void close() {
        for (auto* r : {&panel_, &outline_, &line_, &card_, &lens_, &glass_}) r->destroy();
        for (auto& b : buttons_) b.box.destroy(), b.text.destroy();
        for (auto& d : dots_) d.destroy();
        for (auto* o : {&title_, &status_, &about_, &handle_, &finger_}) o->destroy();
        scale_ = -1;
    }
    void read(MenuNote const& now, MenuNote const& was, double time) {
        dirty_ = true;
        if (now.presses != was.presses) {
            flashed_ = now.pressed, flashedAt_ = time;
            if (now.did.code && (now.did.code != was.did.code || now.did.value != was.did.value || !now.reading)) toldAt_ = time;
        }
        if (now.where != was.where) placed_ = false;
    }
    void draw(MenuNote const& m, int theme, game::Body const& body, float dt, double now) {
        auto const& colors = menu::kThemes[static_cast<size_t>(theme)];
        if (!open()) build(), openedAt_ = now;
        bool telling = now - toldAt_ < 4;
        if (dirty_ || telling != telling_) telling_ = telling, write(m, colors);
        dirty_ = false;
        panel_.setColors([&](float level) {
            if (m.rainbow) return rainbow(static_cast<float>(now) * 0.15f - level * 0.3f);
            return lerp(colors.panelA, colors.panelB, 0.5f + 0.5f * static_cast<float>(std::sin(now * 2 - level * 1.6)));
        });

        Pose at = m.rightHand ? body.right : body.left;
        if (m.where == MenuNote::Hand) {
            if (m.rightHand != m.flip) at.rot = at.rot * Quat{0, 0, 1, 0};
        } else {
            Quat turn = yaw(m.yaw) * Quat{std::sin(m.pitch / 2), 0, 0, std::cos(m.pitch / 2)} * menu::kFacing;
            float t = placed_ ? std::min(1.0f, 10 * dt) : 1;
            floating_ = {floating_.pos + (m.at - floating_.pos) * t, mix(floating_.rot, turn, t)};
            placed_ = true;
            at = floating_;
        }
        float left = 1 - std::min(1.0f, static_cast<float>(now - openedAt_) / 0.15f);
        float scale = menu::kScales[static_cast<size_t>(m.size)] * (m.where == MenuNote::Window ? 1.6f : 1) * (1 - 0.3f * left * left * left);
        bool resize = scale != scale_;
        scale_ = scale;
        float sink = 0;
        if (flashed_ >= 0) {
            float t = std::min(1.0f, static_cast<float>(now - flashedAt_) / 0.35f);
            auto& b = buttons_[static_cast<size_t>(flashed_)];
            b.box.setColor(lerp(colors.text, b.color, t));
            sink = 0.003f * (1 - t);
            if (t >= 1) flashed_ = -1;
        }
        auto put = [&](Object& o, Vec3 pos, Vec3 size, Quat rot) {
            o.setSize(size * scale);
            o.setPose(at * Pose{pos * scale, rot});
        };
        auto text = [&](Object& o, Vec3 pos) { put(o, pos, {1, 1, 1}, menu::kTextRot); };
        for (auto* r : {&panel_, &outline_, &line_, &card_, &lens_, &glass_}) r->place(at, scale, resize);
        put(handle_, menu::box(menu::kSearch).pos + Vec3{0.0045f, -0.0051f, -0.0051f}, {0.002f, 0.0026f, 0.0085f}, {-0.38268343f, 0, 0, 0.92387953f});
        text(title_, menu::kTitle.pos);
        text(status_, menu::kStatus.pos);
        if (about_.alive()) text(about_, {0.064f, 0, menu::kAbout.pos.z + menu::kAbout.size.z / 2 - 0.009f - aboutHeight_ / 2});
        for (int i = 0; i < menu::kButtonCount; i++) {
            auto& b = buttons_[static_cast<size_t>(i)];
            float in = i == flashed_ ? sink : 0;
            b.box.place(at, scale, resize, in);
            text(b.text, menu::label(i).pos - Vec3{in, 0, 0});
            if (i < menu::kRows) dots_[static_cast<size_t>(i)].place(at, scale, resize, in);
        }
        Pose hand = m.rightHand ? body.left : body.right;
        finger_.setPose({hand.pos + rotate(hand.rot, menu::kFingertip), {}});
        finger_.setVisible(m.where != MenuNote::Window);
    }

private:
    struct Button { Rounded box; Object text; Color color; };
    void build() {
        close();
        panel_.build(menu::kPanel, menu::kPanelRadius, 6);
        outline_.build(menu::kOutline, menu::kPanelRadius + 0.006f);
        line_.build(menu::kLine, 1);
        card_.build(menu::kAbout, 0.012f);
        Vec3 at = menu::box(menu::kSearch).pos + Vec3{0.0045f, 0.0018f, 0.0018f};
        lens_.build({at, {0.002f, 0.014f, 0.014f}}, 1);
        glass_.build({at + Vec3{0.0005f, 0, 0}, {0.002f, 0.0095f, 0.0095f}}, 1);
        handle_ = Object::shape(Shape::Cube, {0.002f, 0.0026f, 0.0085f}, {}, false);
        finger_ = Object::shape(Shape::Ball, {0.01f, 0.01f, 0.01f}, {}, false);
        title_ = Object::text(menu::kTitle.size, {});
        status_ = Object::text(menu::kStatus.size, {});
        for (int i = 0; i < menu::kButtonCount; i++) {
            buttons_[static_cast<size_t>(i)].box.build(menu::box(i), 1);
            buttons_[static_cast<size_t>(i)].text = Object::text(menu::label(i).size, {});
        }
        for (int i = 0; i < menu::kRows; i++) dots_[static_cast<size_t>(i)].build({menu::lamp(i), {0.003f, menu::kDotSize, menu::kDotSize}}, 1);
        aboutOf_ = nullptr;
        dirty_ = true;
    }
    static std::string deed(MenuNote::Item i) {
        auto* k = known(i.code);
        if (!k || !k->mod) return "";
        if (k->mod->kind == Mod::Choice) return "Set " + wordsFor(i);
        return (k->mod->kind == Mod::Action ? "Used " : i.value ? "Turned on " : "Turned off ") + k->text;
    }
    void set(int i, bool shown, std::string const& words, Color box, Color ink) {
        auto& b = buttons_[static_cast<size_t>(i)];
        b.color = box;
        b.box.setVisible(shown), b.text.setVisible(shown);
        if (!shown) return;
        b.box.setColor(box), b.text.setColor(ink);
        b.text.setText(words);
    }
    void write(MenuNote const& m, menu::Theme const& c) {
        Color dark = lerp(c.off, {0, 0, 0, 1}, 0.55f);
        auto* page = known(m.title.code);
        for (auto* o : {&title_, &status_, &handle_, &finger_}) o->setColor(c.text);
        title_.setText(page ? page->text : "Something new");
        std::string told = telling_ ? deed(m.did) : "";
        status_.setText(!told.empty() ? told : m.reading ? "Reading about it" : "Page " + std::to_string(m.page + 1) + " of " + std::to_string(m.pages));
        outline_.setColor(m.outline ? c.on : lerp(c.on, {0, 0, 0, 1}, 0.6f));
        line_.setColor(lerp(c.on, c.text, 0.6f));
        lens_.setColor(c.text);
        glass_.setColor(m.searching ? c.on : c.off);
        card_.setColor(dark);
        Mod const* read = m.reading && page ? page->mod : nullptr;
        card_.setVisible(m.reading);
        if (read != aboutOf_) {
            about_.destroy();
            aboutOf_ = read;
            if (read) {
                int lines = 0;
                auto words = aboutPage(*read, lerp(c.on, c.text, 0.45f), false, lines);
                aboutHeight_ = menu::kAboutLine * static_cast<float>(lines);
                about_ = Object::text({menu::kAboutWidth, aboutHeight_}, c.text, true);
                about_.setText(words);
            }
        }
        for (int i = 0; i < menu::kRows; i++) {
            auto const& row = m.rows[static_cast<size_t>(i)];
            auto* what = known(row.code);
            bool toggle = what && what->mod && what->mod->kind == Mod::Toggle, on = toggle && row.value;
            bool box = m.searching && !m.reading && i == 0;
            set(i, row.code || box, box ? "Search" : wordsFor(row), box ? dark : on ? c.on : c.off, c.text);
            dots_[static_cast<size_t>(i)].setVisible(toggle);
            dots_[static_cast<size_t>(i)].setColor(on ? c.text : dark);
        }
        set(menu::kPrevious, true, "<", c.off, c.text);
        set(menu::kNext, true, ">", c.off, c.text);
        set(menu::kLeave, true, "Disconnect", c.off, c.text);
        set(menu::kBack, m.reading || m.title.code != codeOf(kMainMenu), "Return", c.off, c.text);
        set(menu::kSearch, true, "", m.searching ? c.on : c.off, c.text);
    }

    Rounded panel_, outline_, line_, card_, lens_, glass_;
    std::array<Button, menu::kButtonCount> buttons_;
    std::array<Rounded, menu::kRows> dots_;
    Object title_, status_, about_, handle_, finger_;
    Mod const* aboutOf_ = nullptr;
    float aboutHeight_ = 0, scale_ = -1;
    Pose floating_;
    bool dirty_ = true, telling_ = false, placed_ = false;
    int flashed_ = -1;
    double flashedAt_ = 0, openedAt_ = 0, toldAt_ = -100;
};

struct Other { std::string text; Visuals visuals; MenuNote menu; TheirMenu view; bool clear = true; uintptr_t rig = 0; double there = -100; };
std::map<int, Other> others;
void hide(int who, Other& o) {
    if (!o.rig) return;
    o.rig = 0;
    o.view.close();
    forgetVisuals(who);
}
void forget(std::map<int, Other>::iterator at) {
    hide(at->first, at->second);
    others.erase(at);
}

std::string shared;
bool mayBeThere = false;
bool lost = false;
bool together = false;
size_t unreadable = 0;
double sharedAt = -100, readAt = -100, checkedAt = -100;

void share(std::string const& text, double now) {
    if (!text.empty()) mayBeThere = true;
    game::shareNote(text);
    shared = text;
    sharedAt = now;
}
void takeAway(double now, bool inRoom) {
    if (!mayBeThere || (now >= checkedAt && now - checkedAt < (inRoom ? 1 : 0.05))) return;
    checkedAt = now;
    shared.clear();
    if (game::sharedNote().empty()) mayBeThere = false;
    else game::shareNote("");
}
std::string yourNote(Frame const& f, MenuNote const& m) {
    static double fpsAt = -100;
    static int fps = 72;
    static float average = 72;
    average += (1 / f.dt - average) * 0.3f;
    if (f.time < fpsAt || f.time - fpsAt > 5) fpsAt = f.time, fps = static_cast<int>(std::lround(average / 5) * 5);
    Visuals v = yourVisuals();
    auto bit = [&](auto const& names, unsigned first) {
        for (auto& c : categories())
            if (c.name == "Visual" || c.name == "Effects")
                for (auto& mod : c.mods)
                    if (mod.running)
                        for (size_t i = 0; i < names.size(); i++) if (mod.name == names[i]) v.on |= 1u << (first + i);
    };
    bit(Visuals::kNames, 0);
    bit(Effects::kNames, Visuals::kCount);
    if (v.has(Visuals::Watch)) v.fps = std::clamp(fps, 1, 999);
    if (v.on) bit(std::array{"Rainbow Trails"}, 31);
    return writeNote(v, m);
}

}

std::string writeNote(Visuals const& v, MenuNote const& m) {
    char text[160];
    bool hovers = v.has(Visuals::Weight) && v.held < 0;
    Vec3 bell = hovers ? v.bell : Vec3{};
    int newer = std::max(0, v.theme - kFirstThemes + 1);
    std::snprintf(text, sizeof text, "1;%x,%d,%d,%d,%d,%d,%d,%d,%d", v.on | static_cast<unsigned>(newer) << kThemeBits, newer ? kOldTheme : v.theme, v.reps, v.held, steps(bell.x), steps(bell.y), steps(bell.z),
                  static_cast<int>(std::lround(std::clamp(v.shape, -1.0f, 1.0f) * 50)), v.fps);
    std::string all = text;
    if (m.where == MenuNote::Closed) return all;
    int flags = m.rightHand | m.flip << 1 | m.rainbow << 2 | m.outline << 3 | m.reading << 4 | m.searching << 5;
    Vec3 at = m.where == MenuNote::Hand ? Vec3{} : m.at;
    auto degrees = [&](float a) { return m.where == MenuNote::Hand ? 0 : static_cast<int>(std::lround(std::remainder(a, 2 * kPi) * 36 / kPi)) * 5; };
    std::snprintf(text, sizeof text, ";%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d;", m.where, m.size, flags, steps(at.x), steps(at.y), steps(at.z),
                  degrees(m.yaw), degrees(m.pitch), std::min(m.page, 999), std::min(m.pages, 999), m.pressed, m.presses);
    all += text;
    auto add = [&](MenuNote::Item i) {
        int n = std::clamp(i.value, 0, kMostValue);
        std::snprintf(text, sizeof text, "%06x%c", i.code, n < 10 ? '0' + n : 'a' + n - 10);
        all += text;
    };
    add(m.title), add(m.did);
    for (auto& r : m.rows) add(r);
    return all;
}

bool readNote(std::string_view text, Visuals& v, MenuNote& m) {
    v = {}, m = {};
    if (text.size() > 1000) return false;
    Reader r{text};
    r.number(1, 999), r.skip(';');
    if (!r.ok) return false;
    Visuals seen;
    seen.on = static_cast<unsigned>(r.number(0, 0, 16));
    int const themes = static_cast<int>(menu::kThemes.size());
    int theme = r.any(), newer = static_cast<int>(seen.on >> kThemeBits & kMostThemes);
    if (newer && kFirstThemes + newer <= themes) theme = kFirstThemes + newer - 1;
    seen.theme = theme >= 0 && theme < themes ? theme : kOldTheme;
    seen.on &= ~(kMostThemes << kThemeBits);
    seen.reps = r.next(0, 5), seen.held = r.next(-1, 1);
    seen.bell = r.place();
    seen.shape = static_cast<float>(r.next(-50, 50)) / 50;
    seen.fps = r.next(1, 999);
    r.finish();
    if (!r.ok) return false;
    v = seen;
    if (r.left.empty()) return true;
    r.skip(';');
    MenuNote n;
    n.where = static_cast<MenuNote::Where>(std::clamp(r.number(INT_MIN, INT_MAX), 1, 3));
    n.size = r.next(0, static_cast<int>(menu::kScales.size()) - 1);
    int flags = r.any();
    n.rightHand = flags & 1, n.flip = flags & 2, n.rainbow = flags & 4, n.outline = flags & 8, n.reading = flags & 16, n.searching = flags & 32;
    n.at = r.place();
    n.yaw = static_cast<float>(r.next(-180, 180)) * kPi / 180;
    n.pitch = static_cast<float>(r.next(-180, 180)) * kPi / 180;
    n.page = r.next(0, 999), n.pages = r.next(1, 999);
    int pressed = r.any();
    n.pressed = pressed >= 0 && pressed < menu::kButtonCount ? pressed : -1;
    n.presses = r.next(0, 9);
    r.finish(), r.skip(';');
    n.title = r.item(), n.did = r.item();
    for (auto& row : n.rows) row = r.item();
    if (!r.ok || (!r.left.empty() && r.left[0] != ';')) return false;
    m = n;
    return true;
}

void othersFrame(Frame const& f, MenuNote (*yours)(Frame const&)) {
    together = true;
    if (!game::has(game::Need::Others)) return;
    if (hideFromOthers) takeAway(f.time, true);
    else if (f.time < sharedAt || f.time - sharedAt >= kPause) {
        auto text = yourNote(f, yours(f));
        bool check = !text.empty() && (f.time < checkedAt || f.time - checkedAt > 3) && f.time - sharedAt > 1.5;
        if (check) checkedAt = f.time, lost = game::sharedNote() != shared;
        if (text != shared || (check && lost)) share(text, f.time);
    }
    if (f.time < readAt || f.time - readAt >= kPause) {
        readAt = f.time;
        std::map<int, std::string> now;
        for (auto& n : game::notes()) now[n.who] = n.text;
        for (auto at = others.begin(); at != others.end();) {
            auto old = at++;
            if (!now.contains(old->first)) forget(old);
        }
        for (auto& [who, text] : now) {
            auto& o = others[who];
            if (o.text == text) continue;
            Visuals v;
            MenuNote m;
            o.clear = readNote(text, v, m);
            if (o.text.empty()) o.menu.presses = m.presses, o.menu.did = m.did;
            o.view.read(m, o.menu, f.time);
            o.text = text, o.visuals = v, o.menu = m;
        }
        unreadable = static_cast<size_t>(std::count_if(others.begin(), others.end(), [](auto& o) { return !o.second.clear; }));
    }
    struct Near { float far; int who; game::Body body; };
    std::vector<Near> menus;
    for (auto& [who, o] : others) {
        auto body = game::body(who);
        if (!body) {
            if (f.time < o.there || f.time - o.there > kGone) hide(who, o);
            continue;
        }
        o.there = f.time;
        if (auto rig = game::rigMark(who); rig != o.rig) hide(who, o), o.rig = rig;
        showVisuals(who, o.visuals, *body, f.head.pos, f.dt, f.time);
        float far = length(body->head.pos - f.head.pos);
        if (o.menu.where != MenuNote::Closed && far < kReadable) menus.push_back({far, who, *body});
        else if (o.view.open()) o.view.close();
    }
    std::sort(menus.begin(), menus.end(), [](auto& a, auto& b) { return a.far < b.far; });
    for (size_t i = 0; i < menus.size(); i++) {
        auto& o = others[menus[i].who];
        if (i < kMostMenus) o.view.draw(o.menu, o.visuals.theme, menus[i].body, f.dt, f.time);
        else if (o.view.open()) o.view.close();
    }
}

void leaveOthers(double now, bool inRoom) {
    while (!others.empty()) forget(others.begin());
    together = lost = false;
    unreadable = 0;
    takeAway(now, inRoom);
}

std::string othersStatus() {
    if (!together) return "";
    if (auto* gone = game::othersMissing()) return std::string("HyperViper users: can't find ") + gone;
    std::string s = "HyperViper users: " + std::to_string(others.size()) + " of " + std::to_string(game::othersAround());
    if (unreadable) s += ", " + std::to_string(unreadable) + " on another build";
    if (hideFromOthers) s += ", you're hidden";
    else if (lost) s += ", yours isn't arriving";
    return s;
}
