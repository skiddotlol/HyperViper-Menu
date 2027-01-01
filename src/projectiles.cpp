#include "projectiles.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <vector>

#include "props.hpp"

using game::Need, game::Object;

std::string projectileName(std::string name) {
    for (std::string_view extra : {"(Clone)", "Projectile", "projectile", "Prefab", "Variant"})
        for (size_t at; (at = name.find(extra)) != name.npos;) name.replace(at, extra.size(), " ");
    std::string out;
    for (size_t i = 0; i < name.size(); i++) {
        auto is = [&name](size_t at, auto test) { return at < name.size() && test(static_cast<unsigned char>(name[at])); };
        auto upper = [](unsigned char c) { return std::isupper(c) != 0; };
        auto lower = [](unsigned char c) { return std::islower(c) != 0 || std::isdigit(c) != 0; };
        bool starts = i && is(i, upper) && (is(i - 1, lower) || (is(i - 1, upper) && is(i + 1, [](unsigned char c) { return std::islower(c) != 0; })));
        char c = name[i] == '_' || name[i] == '-' ? ' ' : name[i];
        if ((starts || c == ' ') && !out.empty() && out.back() != ' ') out += ' ';
        if (c != ' ') out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (!out.empty()) out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out.empty() ? "Projectile" : out;
}

namespace {

constexpr double kPause = 1 / 8.0;
constexpr float kSpeed = 50;
constexpr float kDrop = 6;
constexpr double kChange = 1;
constexpr float kOut = 0.25f;

std::vector<game::Projectile> all;
double lookedAt = -100;
std::string picked;
bool anyone = false;

void look(double now) {
    if (now >= lookedAt && now - lookedAt < 5 && !all.empty()) return;
    if (now >= lookedAt && now - lookedAt < 1) return;
    lookedAt = now;
    all = game::projectiles();
    for (auto& p : all) p.name = projectileName(p.name);
    std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.name != b.name ? a.name < b.name : a.id < b.id; });
    for (size_t i = 0, same = 1; i + 1 < all.size(); i++) {
        auto first = all[i + 1 - same].name;
        if (all[i + 1].name == first) all[i + 1].name += " " + std::to_string(++same);
        else same = 1;
    }
}
int place() {
    for (size_t i = 0; i < all.size(); i++) if (all[i].id == picked) return static_cast<int>(i);
    return -1;
}
char const* seenByOthers() {
    static std::string words;
    words = game::lobbySees();
    return words.c_str();
}
char const* pickedName() {
    static std::string words;
    int at = place();
    if (anyone) words = "Random";
    else if (at < 0) words = all.empty() ? "None loaded yet" : all[0].name;
    else words = all[static_cast<size_t>(at)].name + " (" + std::to_string(at + 1) + "/" + std::to_string(all.size()) + ")";
    return words.c_str();
}
template <int By> void step(Frame& f) {
    look(f.time);
    if (all.empty()) return;
    int n = static_cast<int>(all.size()), at = place();
    picked = all[static_cast<size_t>(at < 0 ? 0 : ((at + By) % n + n) % n)].id;
}

enum Kind { Drop, Launch, AtGun };
void fire(Frame& f, Kind kind, props::Every& ready, Pose const& hand, Vec3 vel) {
    look(f.time);
    if (all.empty()) return;
    static std::string random;
    static double changedAt = -100, thrownAt = -100;
    if (anyone && (random.empty() || f.time < changedAt || f.time - changedAt > kChange))
        changedAt = f.time, random = all[static_cast<size_t>(std::rand()) % all.size()].id;
    auto id = anyone ? random : all[static_cast<size_t>(std::max(0, place()))].id;
    game::holdProjectile(id);
    props::clock_ = f.time;
    if (!ready(kPause)) return;

    Vec3 way = pointing(hand), at = hand.pos + way * kOut, speed = vel + way * kSpeed;
    if (kind == Drop) at = hand.pos - Vec3{0, kOut, 0}, speed = vel - Vec3{0, kDrop, 0};
    if (kind == AtGun) {
        Vec3 normal{0, 1, 0};
        auto hit = game::raycast(hand.pos, way, 200, &normal);
        if (!hit) return;
        game::launchProjectile(id, *hit + normal * kOut, normal * -kDrop);
    } else game::launchProjectile(id, at, speed);
    if (f.time >= thrownAt && f.time - thrownAt < kPause * 0.9) return;
    if (game::throwForEveryone(at, speed)) thrownAt = f.time;
}

Object aimDot;
Mod mod(char const* name, void (*tick)(Frame&), void (*off)() = nullptr) { return {name, Mod::Toggle, Need::Projectiles, tick, nullptr, off, 0, nullptr, {}, false}; }
Mod button(char const* name, void (*run)(Frame&)) { return {name, Mod::Action, Need::Projectiles, run, nullptr, nullptr, 0, nullptr, {}, false}; }

}

std::string const& pickedProjectile() { return picked; }
void pickProjectile(std::string const& id) { picked = id; }

Category projectileCategory() {
    Mod current = button("Projectile", step<1>);
    current.note = pickedName;
    Mod seen = button("Others See", [](Frame& f) { lookedAt = -100, look(f.time); });
    seen.note = seenByOthers;
    return {"Projectiles", {
        current,
        seen,
        button("Previous Projectile", step<-1>),
        button("Skip 10 Projectiles", step<10>),
        {"Random Projectile", Mod::Toggle, Need::Projectiles, nullptr, [] { anyone = true; }, [] { anyone = false; }, 0, nullptr, {}, false},
        mod("Spam Projectile [A]", [](Frame& f) {
            static props::Every ready;
            if (f.in.a) fire(f, Drop, ready, f.right, f.vel);
        }),
        mod("Projectile Launcher [RG]", [](Frame& f) {
            static props::Every ready;
            if (f.in.rightGrab) fire(f, Launch, ready, f.right, f.vel);
        }),
        mod("Projectile Gun [RG + RT]", [](Frame& f) {
            static props::Every ready;
            auto hand = gunHand(f);
            auto hit = hand.grip ? game::raycast(hand.hand.pos, pointing(hand.hand), 200) : std::nullopt;
            if (!hit) return aimDot.destroy();
            if (!aimDot.alive()) { aimDot.destroy(); aimDot = props::ball(0.12f, props::kColors[4]); }
            aimDot.setPose({*hit, props::kNoTurn});
            if (hand.trigger) fire(f, AtGun, ready, hand.hand, {});
        }, [] { aimDot.destroy(); }),
    }};
}
