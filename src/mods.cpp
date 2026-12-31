// SPDX-License-Identifier: GPL-3.0-or-later
#include "mods.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "bot.hpp"
#include "consent.hpp"
#include "effects.hpp"
#include "log.hpp"
#include "menu_state.hpp"
#include "others.hpp"
#include "projectiles.hpp"
#include "rig.hpp"
#include "sound.hpp"
#include "visual.hpp"
#ifdef HV_STEAM
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#include "steam.hpp"
#endif

using game::Need, game::Object, game::Shape, game::Tune, game::Quality;
using In = game::Input;
using namespace props;

constinit MenuSettings menuSettings = {};
bool menuOpen = false;

std::string Mod::label() const {
    if (note) return name + ": " + note();
    return kind == Choice ? name + ": " + options[static_cast<size_t>(*value)] : name;
}

namespace {

constexpr float kGravity = 9.81f;
constexpr Vec3 kUp{0, 1, 0};

// ---- Making a mod ----
using K = Mod::Kind;
constexpr int kFreezeGroup = 7001, kTagGroup = 7002;
Mod toggle(char const* n, Need need, void (*tick)(Frame&), void (*off)() = nullptr, void (*on)() = nullptr, int group = 0) {
    return {n, K::Toggle, need, tick, on, off, group, nullptr, {}, false};
}

// ---- Choices ----
int flySpeed = 1, boost = 1, armLength = 1, turnSpeed = 1;
int platSize = 1, platShape = 0, platColor = 0, buildColor = 0, drawSize = 1;
constexpr float kFlySpeeds[]{5, 10, 20, 35};
constexpr float kBoosts[][2]{{7.5f, 1.15f}, {8.5f, 1.3f}, {11, 1.6f}, {16, 2.2f}};
constexpr float kArms[]{1.1f, 1.2f, 1.35f, 1.6f};
bool predictions = false, picoHands = false;
int predictionAmount = 1;
constexpr float kPredictions[]{0.0125f, 0.025f, 0.05f, 0.1f};  // seconds ahead, twice ii's amounts
constexpr float kTurnSpeeds[]{60, 120, 200};
constexpr Vec3 kPlatSizes[]{{0.025f, 0.15f, 0.2f}, {0.025f, 0.3f, 0.4f}, {0.025f, 0.3f, 0.8f}, {0.025f, 1, 1}};
std::vector<char const*> colorNames() {
    return {"Orange", "Blue", "Red", "Green", "Purple", "Pink", "White", "Black"};
}
float fly() { return kFlySpeeds[flySpeed]; }

// ---- Objects made by mods ----
Pool ice{40, 3}, leftovers{12, 5}, builds{150, 0}, drawing{250, 0}, shots{40, 5};

// ---- Movement helpers ----
void push(Frame& f, Vec3 accel) { f.vel = f.vel + accel * f.dt; }
void glide(Frame& f, Vec3 direction, float speed) { f.pos = f.pos + direction * (speed * f.dt); f.vel = {}; }
template <int Percent>
void gravity(Frame& f) { push(f, kUp * (kGravity * (1 - Percent / 100.0f))); }

float oldView, oldLod, oldTexture, oldSmoothing;
bool speedBoost, gripBoost, uncapped, alwaysMax, noJumps, slideControl, slippery, grippy;
std::vector<std::pair<Tune, float>> changed;  // what to put back after the game has moved you
void change(Tune t, float value) {
    changed.emplace_back(t, game::tune(t));
    game::setTune(t, value);
}
template <float* Old, Quality Q, int Value> void lowerQuality() { *Old = game::quality(Q); game::setQuality(Q, Value); }
template <float* Old, Quality Q> void restoreQuality() { game::setQuality(Q, *Old); }

// ---- Refresh rate ----
int hz = 0;
constexpr float kRates[]{0, 144, 120, 90, 80, 72, 60, 45, 30};  // 0 = the game's own
float oldRate = 0;      // the screen's rate before it was changed
bool holdBack = false;  // the screen runs faster than the chosen rate
double nextFrame = 0, framePeriod = 0;
void applyRate(float want) {
    holdBack = false;
    if (want == 0) {
        if (oldRate > 0) game::setDisplayRate(oldRate);
        oldRate = 0;
        return;
    }
    if (oldRate == 0) oldRate = game::displayRate();
    // Best screen rate: an exact multiple (so frames are evenly spaced), else the next one up,
    // else the highest there is.
    float multiple = 0, above = 0, highest = 0;
    for (float r : game::displayRates()) {
        highest = std::max(highest, r);
        if (r < want - 0.5f) continue;
        if (above == 0 || r < above) above = r;
        float times = r / want;
        if (std::fabs(times - std::round(times)) < 0.02f && (multiple == 0 || r < multiple)) multiple = r;
    }
    float screen = multiple > 0 ? multiple : above > 0 ? above : highest;
    if (screen > 0) game::setDisplayRate(screen);
    else screen = game::displayRate();
    holdBack = screen == 0 || want < screen - 1;
    nextFrame = 0;
    framePeriod = 1 / static_cast<double>(want);
}

// ---- Platforms ----
std::array<Object, 2> platforms, outlines;  // right, left
bool platTrigger = false, platStay = false, platRainbow = false, platOutline = false, platLoose = false, platFalls = false;
Shape platformShape() { return std::array{Shape::Cube, Shape::Ball, Shape::Column}[static_cast<size_t>(platShape)]; }
Color platformColor() { return platRainbow ? rainbow(static_cast<float>(clock_) * 0.3f) : kColors[platColor]; }
Vec3 platformSize() {
    if (platShape == 0) return kPlatSizes[platSize];
    float s = std::array{0.2f, 0.333f, 0.5f, 0.9f}[static_cast<size_t>(platSize)];
    return {s, s, s};
}
// Just past the palm, so the hand doesn't start inside it.
Vec3 palm(Pose hand, float thickness, bool left) {
    float d = 0.025f + thickness / 2;
    return hand.pos + rotate(hand.rot, {left ? d : -d, 0, 0});
}
void platform(Frame& f, bool left) {
    auto& p = platforms[left];
    bool wanted = platTrigger ? (left ? f.in.leftTrigger : f.in.rightTrigger) > 0.5f
                              : (left ? f.in.leftGrab : f.in.rightGrab);
    if (!wanted) {
        if ((platStay || platFalls) && p.alive()) {
            if (platFalls) p.addPhysics({});
            leftovers.add(std::move(p));
        }
        p.destroy();
        outlines[left].destroy();
        return;
    }
    if (p.alive()) {  // stays where it was placed
        if (platRainbow) p.setColor(platformColor());
        return;
    }
    Pose hand = left ? f.left : f.right;
    p = Object::shape(platformShape(), platformSize(), platformColor(), true);
    Pose at{palm(hand, platformSize().x, left), hand.rot};
    // Flat under your hand, so there is nothing to hold on to
    if (platLoose) at = {hand.pos - kUp * (0.06f + platformSize().x / 2), yaw(yawOf(hand.rot)) * Quat{0, 0, menu::kHalf, menu::kHalf}};
    p.setPose(at);
    if (platOutline && platShape == 0) {
        Vec3 s = platformSize();
        outlines[left].destroy();
        outlines[left] = cube({s.x * 0.8f, s.y + 0.03f, s.z + 0.03f}, {0, 0, 0});
        outlines[left].setPose(at);
    }
}
Object underfoot, bigFloor;

// ---- Teleporting ----
struct Spot { bool set = false; Vec3 pos; Object marker; };
std::array<Spot, 3> spots;
bool hasLast = false;
Vec3 lastPlace;
void go(Frame& f, Vec3 to) {
    lastPlace = f.pos;
    hasLast = true;
    f.pos = to;
    f.vel = {};
}
template <int I> void saveSpot(Frame& f) { spots[I].set = true; spots[I].pos = f.pos; spots[I].marker.destroy(); }
template <int I> void goSpot(Frame& f) { if (spots[I].set) go(f, spots[I].pos); }
std::deque<std::pair<Vec3, double>> history;
struct Hook { bool on = false; Vec3 at; std::array<Object, 12> rope; };
std::array<Hook, 2> hooks;  // right, left
template <bool Left> void grapple(Frame& f) {
    auto& h = hooks[Left];
    Pose hand = Left ? f.left : f.right;
    bool held = (Left ? f.in.leftTrigger : f.in.rightTrigger) > 0.5f;
    if (!held) {
        if (h.on) for (auto& r : h.rope) r.destroy();
        h.on = false;
        return;
    }
    if (!h.on) {
        auto hit = game::raycast(hand.pos, pointing(hand), 60);
        if (!hit) return;
        h.on = true;
        h.at = *hit;
        for (auto& r : h.rope) r = ball(0.03f, {1, 1, 1});
    }
    Vec3 to = h.at - hand.pos;
    if (length(to) > 1) push(f, normalized(to) * 28);
    for (size_t i = 0; i < h.rope.size(); i++)
        h.rope[i].setPose({hand.pos + to * (static_cast<float>(i + 1) / static_cast<float>(h.rope.size())), kNoTurn});
}
template <bool Left> void dropHook() { for (auto& r : hooks[Left].rope) r.destroy(); hooks[Left].on = false; }

}  // namespace

GunHand gunHand(Frame const& f) {
    bool left = menuSettings.gunLeft;
    bool grip = menuSettings.gripless || (left ? f.in.leftGrab : f.in.rightGrab);
    bool trigger = menuSettings.triggerless ? grip : (left ? f.in.leftTrigger : f.in.rightTrigger) > 0.5f;
    return {left ? f.left : f.right, grip, trigger, (left ? f.in.rightTrigger : f.in.leftTrigger) > 0.5f};
}

namespace {

// ---- Guns ----
// Hold the right grip to aim and pull the right trigger to use it. The gun settings can change both.
Vec3 dotPlace(Frame& f, Object& dot, Vec3 last, Vec3 to) {
    return menuSettings.smoothDot && dot.alive() ? last + (to - last) * std::min(1.0f, 12 * f.dt) : to;
}
struct Gun {
    Object dot;
    bool held = false, clicked = false, other = false, otherClicked = false;
    Pose hand;
    Vec3 shown;
    std::optional<Vec3> aim(Frame& f, float size = 0.12f, Color color = kColors[4]) {
        auto now = gunHand(f);
        clicked = now.trigger && !held;
        otherClicked = now.other && !other;
        held = now.trigger;
        other = now.other;
        hand = now.hand;
        auto hit = now.grip ? game::raycast(hand.pos, pointing(hand), 200) : std::nullopt;
        if (!hit) { dot.destroy(); return hit; }
        shown = dotPlace(f, dot, shown, *hit);
        if (!dot.alive()) { dot.destroy(); dot = ball(size, color); }
        dot.setPose({shown, kNoTurn});
        return hit;
    }
};
enum { kTagGun, kUntagGun, kExceptGun, kFlyGun, kTeleportGun, kStrikeGun, kPlatGun, kDrawGun, kPortalGun, kGuns };
std::array<Gun, kGuns> guns;
template <int I> void dropGun() { guns[I].dot.destroy(); }
// Moves you so that your head ends up at `to`.
void goHead(Frame& f, Vec3 to) { go(f, f.pos + (to - f.head.pos)); }

bool noclipWanted = false;  // set again every frame by whichever mod wants it

// ---- Tagging others: whoever agreed, or everyone in the HYPERVIPER lobby ----
// The host decides who is tagged, so for them it happens at once. Anyone else has to be tagged, goes to the
// player, tags them like a touch does, and comes back.
std::vector<std::pair<int, bool>> tagQueue;
int auraRange = 1;
float auraSize() { return std::array{2.0f, 4.0f, 8.0f}[static_cast<size_t>(auraRange)]; }
Consent consent;
#ifdef HV_FORCE_ALLOW_ALL_LOBBIES
bool inClub() { return true; }
#else
bool inClub() { return isClubLobby(game::lobbyInfo(), game::roomName()); }
#endif
// Everything below takes the players from here
std::vector<game::TagPlayer> agreedPlayers() {
    auto all = game::tagPlayers();
    if (!inClub()) std::erase_if(all, [](auto& p) { return !consent.agreed(p.who); });
    return all;
}
void watchSigns(double now) {
    static Every ready;
    if (!ready(0.1)) return;
    auto lobby = game::lobbyInfo();
    if (!canAgree(lobby)) return consent.clear();
    consent.enter(game::roomName());
    for (auto& p : game::tagPlayers()) consent.see(p.who, Consent::handOnHead(p.at, p.hand) || Consent::handOnHead(p.at, p.left), now);
    consent.tidy(now);
}
bool tagHost() { return game::tagState() != game::TagState::NotHost; }
struct { bool away = false, self = false; int who = -1, touches = 0; double since = 0; Vec3 home; } visit;
void stopTags() { tagQueue.clear(); visit = {}; consent.clear(); }
void tickTags(Frame& f) {
    watchSigns(f.time);
    auto stay = [&f](int who, Vec3 at) {
        auto& v = visit;
        if (!v.away) v.away = true, v.home = f.pos, v.who = -1;
        if (v.who != who) v.who = who, v.since = f.time, v.touches = 0;
        f.pos = f.pos + (at - f.head.pos);
        f.vel = {};
        noclipWanted = true;
        return f.time - v.since;
    };
    if (visit.self) {
        // Into a tagged player's hand, until they tag you
        auto all = game::taggedAround();
        auto closest = std::min_element(all.begin(), all.end(), [&](auto& a, auto& b) {
            auto away = [&](auto& p) { return p.who == visit.who ? -1.0f : length(p.at - f.head.pos); };
            return away(a) < away(b);
        });
        if (game::amTagged().value_or(true) || closest == all.end() || stay(closest->who, closest->hand) > 3) visit.self = false;
        else return;
    }
    if (!tagQueue.empty() && tagHost()) {
        static Every ready;
        if (ready(0.1)) {
            auto [who, on] = tagQueue.front();
            tagQueue.erase(tagQueue.begin());
            auto all = agreedPlayers();
            if (all.empty()) tagQueue.clear();
            else if (std::any_of(all.begin(), all.end(), [who](auto& p) { return p.who == who; })) game::tagOther(who, on);
        }
    } else if (!tagQueue.empty()) {
        auto [who, on] = tagQueue.front();
        auto all = agreedPlayers();
        auto p = std::find_if(all.begin(), all.end(), [who](auto& o) { return o.who == who; });
        if (!on || !game::amTagged().value_or(false) || all.empty()) tagQueue.clear();
        else if (p == all.end() || p->tagged) tagQueue.erase(tagQueue.begin());
        else {
            // Half a meter from them, on the side you came from
            Vec3 back = (visit.away ? visit.home : f.pos) - p->at;
            back.y = 0;
            back = length(back) > 0.01f ? normalized(back) : Vec3{0, 0, 1};
            double there = stay(who, p->at + back * 0.5f);
            // The host has to see you there first. One more try, then the next player.
            if (there > 0.4 + 0.5 * visit.touches && visit.touches < 2) visit.touches++, game::touchTag(who);
            if (there > 1.5) tagQueue.erase(tagQueue.begin());
            return;
        }
        if (!tagQueue.empty()) return;
    }
    if (visit.away) go(f, visit.home), visit = {};
}
void tagSelf() {
    if (tagHost()) game::tagMe(true);
    else if (!game::amTagged().value_or(true)) visit.self = true, visit.who = -1;
}
void queueTags(std::vector<game::TagPlayer> const& who, bool on) {
    tagQueue.clear();
    if (!on && !tagHost()) return;
    bool one = on && game::onlyOneIt();
    for (auto& p : who) {
        if (p.tagged == on) continue;
        tagQueue.push_back({p.who, on});
        if (one) break;
    }
}
// Nearest to you first
std::vector<game::TagPlayer> tagTargets(Frame& f, bool tagged) {
    auto all = agreedPlayers();
    std::erase_if(all, [&](auto& p) { return p.tagged != tagged; });
    std::sort(all.begin(), all.end(), [&](auto& a, auto& b) { return length(a.at - f.head.pos) < length(b.at - f.head.pos); });
    return all;
}
void tagNear(Frame& f, bool on) {
    static Every again;
    if (!tagQueue.empty() || visit.away) return;
    auto all = tagTargets(f, !on);
    std::erase_if(all, [&](auto& p) { return length(p.at - f.head.pos) > auraSize(); });
    if (!all.empty() && (tagHost() || again(2))) queueTags(all, on);
}
void tagAura(Frame& f) { if (game::amTagged().value_or(false)) tagNear(f, true); }
template <int I> std::optional<game::TagPlayer> aimedPlayer(Frame& f) {
    if (!guns[I].aim(f) || !guns[I].clicked) return {};
    Vec3 from = guns[I].hand.pos, way = pointing(guns[I].hand);
    std::optional<game::TagPlayer> best;
    float nearest = 0.6f;
    for (auto& p : agreedPlayers()) {
        float along = dot(p.at - from, way), off = length(p.at - (from + way * along));
        if (along > 0 && off < nearest) nearest = off, best = p;
    }
    return best;
}
char const* clubNote() {
    if (!canAgree(game::lobbyInfo())) return "Join a private lobby";
    if (!game::amTagged()) return "No tag game";
    if (!inClub() && !consent.count()) return "Nobody agreed yet";
    return tagHost() ? "Ready" : *game::amTagged() ? "Ready, not host" : "Get tagged first";
}
char const* askNote() {
    static std::string text;
    if (inClub()) return "Not needed here";
    text = std::to_string(consent.count()) + " of " + std::to_string(consent.around()) + " agreed";
    if (int left = consent.asking(clock_)) text += ", " + std::to_string(left) + " s";
    return text.c_str();
}

struct Pearl { bool holding = false, flying = false; Vec3 at, vel, hand; double thrown = 0; Object ball; } pearl;
void enderPearl(Frame& f) {
    auto& p = pearl;
    if (f.in.leftGrab) {
        if (!p.holding || !p.ball.alive()) { p.ball.destroy(); p.ball = ball(0.09f, {0.1f, 0.55f, 0.5f}); p.vel = {}; p.hand = f.left.pos; }
        p.holding = true;
        p.flying = false;
        p.vel = p.vel + ((f.left.pos - p.hand) * (1 / f.dt) - p.vel) * std::min(1.0f, f.dt / 0.05f);
        p.hand = p.at = f.left.pos;
    } else if (p.holding) {
        p.holding = false;
        p.flying = true;
        p.vel = p.vel * 1.5f;
        p.thrown = f.time;
    }
    if (p.flying) {
        p.vel = p.vel - kUp * (kGravity * 0.6f * f.dt);
        Vec3 step = p.vel * f.dt, normal;
        auto hit = game::raycast(p.at, normalized(step), length(step) + 0.05f, &normal);
        p.at = p.at + step;
        if (hit) goHead(f, *hit + normal * 0.4f + kUp * 0.6f);
        if (hit || f.time - p.thrown > 8) { p.flying = false; p.ball.destroy(); }
    }
    p.ball.setPose({p.at, kNoTurn});
}

struct Portal { bool set = false; Vec3 at; std::array<Object, 14> ring; };
std::array<Portal, 2> portals;
bool insidePortal = false;  // you have to step out before one works again
void portalGun(Frame& f) {
    auto at = guns[kPortalGun].aim(f);
    bool left = guns[kPortalGun].otherClicked;
    if (at && (guns[kPortalGun].clicked || left)) {
        auto& p = portals[left];
        p.set = true;
        p.at = *at - pointing(guns[kPortalGun].hand) * 0.3f + kUp * 1.0f;
        insidePortal = true;
        for (auto& o : p.ring) if (!o.alive()) { o.destroy(); o = ball(0.12f, left ? kColors[0] : kColors[1]); }
    }
    for (auto& p : portals) {
        if (!p.set) continue;
        // Turned to face you, so it looks like a ring from anywhere
        Pose center{p.at, lookAlong(p.at - f.head.pos)};
        for (size_t i = 0; i < p.ring.size(); i++) {
            float a = static_cast<float>(i) * 2 * kPi / static_cast<float>(p.ring.size()) + static_cast<float>(clock_);
            p.ring[i].setPose(center * Pose{{std::cos(a) * 0.6f, std::sin(a) * 0.95f, 0}, kNoTurn});
        }
    }
    if (!portals[0].set || !portals[1].set) return;
    auto in = [&f](Portal const& p) { Vec3 d = f.head.pos - p.at; return std::hypot(d.x, d.z) < 0.5f && std::fabs(d.y) < 1; };
    bool one = in(portals[0]), two = in(portals[1]);
    if ((one || two) && !insidePortal) {
        Vec3 keep = f.vel;
        goHead(f, portals[one ? 1 : 0].at);
        f.vel = keep;
        insidePortal = true;
    } else if (!one && !two) insidePortal = false;
}
void dropPortals() {
    dropGun<kPortalGun>();
    for (auto& p : portals) { p.set = false; for (auto& o : p.ring) o.destroy(); }
}

Vec3 wall;                  // points into the last wall you touched
void wallWalk(Frame& f) {
    bool holding = false;
    for (bool left : {true, false}) {
        if (!(left ? f.in.leftGrab : f.in.rightGrab)) continue;
        holding = true;
        Vec3 reach = (left ? f.left : f.right).pos - f.head.pos, normal;
        if (game::raycast(f.head.pos, normalized(reach), length(reach) + 0.25f, &normal)) wall = normal * -1;
    }
    if (!holding) wall = {};
    else if (length(wall) > 0) push(f, (kUp + wall) * kGravity);
}

Vec3 torso(Frame& f) { return f.head.pos - kUp * 0.35f; }

// ---- Touching surfaces ----
struct Contact { bool now[2]{}, before[2]{}; Vec3 normal[2]{kUp, kUp}; double at = -1; } contacts;  // right, left
// What each hand touches in this frame and touched in the last, and which way that surface faces.
Contact& contact(Frame& f) {
    auto& c = contacts;
    if (c.at == f.time) return c;
    bool stale = f.time - c.at > 0.1;
    c.at = f.time;
    for (bool left : {false, true}) {
        bool touching = game::touching(left);
        c.before[left] = stale ? touching : c.now[left];
        c.now[left] = touching;
        if (!touching) continue;
        Vec3 reach = (left ? f.left : f.right).pos - f.head.pos, normal = kUp;
        c.normal[left] = game::raycast(f.head.pos, normalized(reach), length(reach) + 0.25f, &normal) ? normal : kUp;
    }
    return c;
}

// Moves you a little further each time a hand pushes off, without changing your speed.
int pullPower = 0;
constexpr float kPulls[]{0.05f, 0.1f, 0.2f, 0.4f};
void pull(Frame& f) {
    auto& c = contact(f);
    for (bool left : {false, true}) {
        if (!(left ? f.in.leftGrab : f.in.rightGrab) || c.now[left] || !c.before[left]) continue;
        Vec3 speed{f.vel.x, 0, f.vel.z}, along = normalized(speed - c.normal[left] * dot(speed, c.normal[left]));
        float fastest = game::has(Need::Jump) ? std::max(game::tune(Tune::MaxJumpSpeed), 1.0f) : 6.5f;
        float step = length(speed) / fastest * kPulls[pullPower] * 5;
        // Not into a wall
        if (auto hit = game::raycast(f.head.pos, along, step + 0.3f)) step = std::max(0.0f, length(*hit - f.head.pos) - 0.3f);
        f.pos = f.pos + along * step;
    }
}

bool alongWall = false, wallTrigger = false;
Vec3 wallSide;
void wallHelper(Frame& f) {
    auto& c = contact(f);
    bool touching = c.now[0] || c.now[1], released = !touching && (c.before[0] || c.before[1]);
    bool trigger = f.in.leftTrigger > 0.5f || f.in.rightTrigger > 0.5f;
    if (touching) wallSide = c.normal[c.now[1]];
    if (released && f.in.rightGrab) alongWall = true;
    else if (touching || !f.in.rightGrab) alongWall = false;
    bool boosted = trigger && (released || !wallTrigger);
    wallTrigger = trigger;
    if (!alongWall) return;
    if (float away = dot(f.vel, wallSide); away > 0) f.vel = f.vel - wallSide * away;
    if (boosted && f.vel.y > 0) f.vel.y = std::max(f.vel.y, std::min(f.vel.y * 1.5f, 8.0f));
}

void barkFly(Frame& f) {
    Vec3 want = flat(right(f.head.rot)) * f.in.leftStick.x + kUp * f.in.rightStick.y + flat(forward(f.head.rot)) * f.in.leftStick.y;
    f.vel = f.vel + (want * fly() - f.vel) * (1 - std::exp(-10 * f.dt));
    push(f, kUp * kGravity);
}

void stickyDrive(Frame& f) {
    Vec2 s = f.in.leftStick;
    Vec3 way = flat(forward(f.head.rot)) * s.y + flat(right(f.head.rot)) * s.x;
    if (length(way) < 0.1f) return;
    Vec3 step = way * (fly() * f.dt);
    f.vel = {};
    if (game::raycast(f.head.pos, normalized(step), length(step) + 0.3f)) return;  // a wall
    if (auto ground = game::raycast(f.head.pos + step, kUp * -1, 50)) f.pos = f.pos + (*ground + kUp * 0.75f - f.head.pos);
}

struct { bool on = false; double until = 0; Vec3 vel; } jump;
void longJump(Frame& f) {
    if (!f.in.a) { jump.on = false; return; }
    if (!jump.on) jump = {true, f.time + 0.5, f.vel};
    if (f.time < jump.until) f.vel = jump.vel;
    Vec3 step = Vec3{jump.vel.x, 0, jump.vel.z} * (0.6f * f.dt);
    if (!game::raycast(f.head.pos, normalized(step), length(step) + 0.3f)) f.pos = f.pos + step;
}

Object bomb, checkpoint;
Vec3 bombAt, checkpointAt;
void c4(Frame& f) {
    if (f.in.rightGrab) {
        if (!bomb.alive()) { bomb.destroy(); bomb = ball(0.2f, kColors[2]); }
        bombAt = f.right.pos;
        bomb.setPose({bombAt, kNoTurn});
    }
    if (!bomb.alive() || !f.pressed(&In::a)) return;
    f.vel = f.vel + normalized(torso(f) - bombAt) * 25;
    bomb.destroy();
}
void placeCheckpoint(Frame& f) {
    if (f.in.rightGrab) {
        if (!checkpoint.alive()) { checkpoint.destroy(); checkpoint = ball(0.2f, kColors[3]); }
        checkpointAt = f.right.pos;
        checkpoint.setPose({checkpointAt, kNoTurn});
    }
    if (checkpoint.alive() && f.pressed(&In::a)) goHead(f, checkpointAt);
}
struct Flagged { Object ball; Vec3 at; };
std::deque<Flagged> flags;
int flagPicked = 0;
void manyCheckpoints(Frame& f) {
    if (f.pressed(&In::rightGrab)) {
        if (flags.size() >= 12) { flags.front().ball.destroy(); flags.pop_front(); }
        flags.push_back({ball(0.2f, kColors[3]), f.right.pos});
        flags.back().ball.setPose({f.right.pos, kNoTurn});
        flagPicked = static_cast<int>(flags.size()) - 1;
    }
    if (flags.empty()) return;
    int count = static_cast<int>(flags.size());
    float x = f.in.leftStick.x, before = f.was.leftStick.x;
    if (std::fabs(x) > 0.6f && std::fabs(before) <= 0.6f) flagPicked = (flagPicked + (x > 0 ? 1 : -1) + count) % count;
    flagPicked = std::min(flagPicked, count - 1);
    for (int i = 0; i < count; i++) flags[static_cast<size_t>(i)].ball.setColor(kColors[i == flagPicked ? 0 : 3]);
    if (f.pressed(&In::a)) goHead(f, Vec3(flags[static_cast<size_t>(flagPicked)].at));
}
Pool dropped{12, 0};
void dropPlatform(Frame& f) {
    static Every ready;
    if (!f.pressed(&In::a) || !ready(0.4)) return;
    auto o = cube({1.5f, 0.1f, 1.5f}, platformColor(), true);
    o.setPose({f.head.pos - kUp * 1.05f, kNoTurn});
    dropped.add(std::move(o));
}

// ---- Moving your hands ----
// Changes where the game thinks your hands are, just before it moves you. Put back straight after.
struct Hands {
    Vec3 at[2], speed[2];  // right, left. The speed is compared to your head.
    Pose head;
    game::Input in;
    double time;
    float dt;
    Vec3 body() const { return head.pos - kUp * 0.35f; }
};
using HandStep = void (*)(Hands&);
std::vector<HandStep> handSteps;
struct { bool on[2]{}; Vec3 at[2], vel[2]; } thrown, flicked, frozen;
template <HandStep Run> void handsOn() { thrown = {}; flicked = {}; frozen = {}; handSteps.push_back(Run); }
template <HandStep Run> void handsOff() { std::erase(handSteps, Run); }
template <HandStep Run> Mod handMod(char const* name, int group = 0) {
    // The tick does nothing: the work is done before the game moves you
    return toggle(name, Need::Hands, nullptr, handsOff<Run>, handsOn<Run>, group);
}
float turned(Hands& h, double speed) { return static_cast<float>(std::fmod(h.time * speed, 2 * static_cast<double>(kPi))); }
template <int Sideways, int Upwards> void stretch(Hands& h) {
    float longer = kArms[armLength];
    for (auto& p : h.at) {
        Vec3 d = p - h.head.pos;
        float s = Sideways ? longer : 1;
        p = h.head.pos + Vec3{d.x * s, d.y * (Upwards ? longer : 1), d.z * s};
    }
}
void autoWalk(Hands& h) {
    Vec2 s = h.in.leftStick;
    if (std::fabs(s.x) < 0.05f && std::fabs(s.y) < 0.05f) return;
    Vec3 ahead = flat(forward(h.head.rot)), side = flat(right(h.head.rot));
    float a = turned(h, 9);
    for (bool left : {false, true}) {
        float swing = std::sin(a) * (left ? 0.45f : -0.45f), lift = std::cos(a) * (left ? 0.2f : -0.2f);
        h.at[left] = h.body() + ahead * (swing * s.y) + side * (swing * s.x + (left ? -0.2f : 0.2f)) + kUp * (lift - 0.3f);
    }
}
void funnyRun(Hands& h) {
    if (!h.in.rightGrab) return;
    Vec3 ahead = flat(forward(h.head.rot)), side = flat(right(h.head.rot));
    for (bool left : {false, true}) {
        float a = turned(h, 30) + (left ? kPi : 0);
        h.at[left] = h.head.pos + ahead * (std::cos(a) / 10) + side * (left ? -0.05f : 0.05f) - kUp * (0.5f + std::sin(a) / 7);
    }
}
template <bool Both> void climb(Hands& h) {
    if (!h.in.rightGrab) return;
    float a = turned(h, 24), wide = 0.4f + std::cos(a) * 0.4f;
    for (bool left : {false, true}) {
        if (left && !Both) continue;
        h.at[left] = h.head.pos + right(h.head.rot) * (left ? -wide : wide) + rotate(h.head.rot, {0, std::sin(a) * 0.6f, 0.75f});
    }
}
void flickJump(Hands& h) { if (h.in.a) h.at[0] = h.at[0] - kUp * 1.5f; }
void flipHands(Hands& h) { std::swap(h.at[0], h.at[1]); }
template <bool Left> void freezeHand(Hands& h) {  // stays where it was compared to your head
    if (!frozen.on[Left]) { frozen.on[Left] = true; frozen.at[Left] = h.at[Left] - h.head.pos; }
    h.at[Left] = h.head.pos + frozen.at[Left];
}
void throwHands(Hands& h) {
    for (bool left : {false, true}) {
        if (!(left ? h.in.x : h.in.a)) { thrown.on[left] = false; continue; }
        if (!thrown.on[left]) { thrown.on[left] = true; thrown.at[left] = h.at[left]; thrown.vel[left] = h.speed[left]; }
        thrown.vel[left] = thrown.vel[left] - kUp * (kGravity * h.dt);
        thrown.at[left] = thrown.at[left] + thrown.vel[left] * h.dt;
        h.at[left] = thrown.at[left];
    }
}
void flickHands(Hands& h) {  // like a controller that lost tracking: it flies on the way it was going
    for (bool left : {false, true}) {
        if (!(left ? h.in.x : h.in.a)) { flicked.on[left] = false; continue; }
        if (!flicked.on[left]) { flicked.on[left] = true; flicked.at[left] = h.at[left] - h.head.pos; flicked.vel[left] = h.speed[left]; }
        flicked.at[left] = flicked.at[left] + flicked.vel[left] * h.dt;
        h.at[left] = h.head.pos + flicked.at[left];
    }
}
void stickArms(Hands& h) {
    for (bool left : {false, true})
        if (auto hand = game::hand(left)) h.at[left] = h.at[left] + forward(hand->rot) * (kArms[armLength] - 1);
}
int timerSpeed = 3;
constexpr float kTimers[]{0.1f, 0.5f, 0.75f, 1.25f, 1.5f, 2};
float extended = 0;
void extenders(Frame& f) {
    extended = std::clamp(extended + (f.in.rightTrigger > 0.5f ? -f.dt : f.dt), 0.0f, 1.0f);
    game::setArmLength(1 + (kArms[armLength] - 1) * extended);
}

// Where you'd land if you let go now
std::array<Object, 24> path;
void trajectory(Frame& f) {
    Vec3 at = f.head.pos - kUp * 0.4f, v = f.vel;
    bool landed = length(v) < 1.5f;
    for (auto& o : path) {
        if (landed) { o.destroy(); continue; }
        Vec3 step = v * 0.07f;
        auto hit = game::raycast(at, normalized(step), length(step));
        at = hit ? *hit : at + step;
        v = v - kUp * (kGravity * 0.07f);
        landed = hit.has_value();
        if (!o.alive()) { o.destroy(); o = ball(0.05f, kColors[4]); }
        o.setPose({at, kNoTurn});
    }
}

// ---- Building ----
// Pieces go in front of you, facing the way you look, with their base at chest height minus a metre.
struct Site { Pose at; Color color; };
Site site(Frame& f, float ahead) {
    Vec3 d = flat(forward(f.head.rot));
    return {{f.head.pos + d * ahead - kUp, yaw(std::atan2(d.x, d.z))}, kColors[buildColor]};
}
void piece(Site const& s, Shape shape, Vec3 offset, Vec3 size, Quat rot = {}) {
    auto o = Object::shape(shape, size, s.color, true);
    o.setPose(s.at * Pose{offset, rot});
    builds.add(std::move(o));
}
Quat tilt(float radians) { return {std::sin(radians / 2), 0, 0, std::cos(radians / 2)}; }
void draw(Frame& f, Color c) {
    static Every ready;
    if (f.in.rightTrigger < 0.5f || !ready(0.03)) return;
    auto o = ball(std::array{0.015f, 0.03f, 0.06f}[static_cast<size_t>(drawSize)], c);
    o.setPose({f.right.pos, kNoTurn});
    drawing.add(std::move(o));
}

// ---- Effects ----
bool rainbowTrails = false;
float seconds() { return static_cast<float>(clock_); }
Effects effects;
template <Effects::Kind K> Mod effect() {
    return toggle(Effects::kNames[K], Need::None, [](Frame& f) { effects.tick(K, {f.head, f.left, f.right}, rainbowTrails); }, [] { effects.stop(K); });
}

// ---- HUD ----
Object hudText;
bool hudSpeed, hudHeight, hudFps, hudClock, hudLobby, hudTravel, hudCompass, hudTimer, hudCoords, hudPlaytime,
    hudFrames, hudFrameTime, hudAverage, hudMemory, hudAngle, hudName, hudNameLength, hudColor, hudGravity, hudTimeScale, hudBeat, hudPing;
struct { double start = -1; long frames = 0; } session;
double timerStart = 0;
float travelled = 0, fps = 72;
template <bool* Flag> void setFlag() { *Flag = true; }
template <bool* Flag> void clearFlag() { *Flag = false; }
template <bool MenuSettings::* M> void setFlagM() { menuSettings.*M = true; }
template <bool MenuSettings::* M> void clearFlagM() { menuSettings.*M = false; }
long memoryUsed() {
#ifdef HV_STEAM
    PROCESS_MEMORY_COUNTERS now{};
    return GetProcessMemoryInfo(GetCurrentProcess(), &now, sizeof(now)) ? static_cast<long>(now.WorkingSetSize >> 20) : 0;
#else
    std::ifstream in("/proc/self/status");
    for (std::string word; in >> word;)
        if (long kb = 0; word == "VmRSS:" && in >> kb) return kb / 1024;
    return 0;
#endif
}
void hud(Frame& f) {
    static Every ready;
    static int shown = 0;
    int lines = hudSpeed + hudHeight + hudFps + hudClock + hudLobby + hudTravel + hudCompass + hudTimer + hudCoords + hudPlaytime +
                hudFrames + hudFrameTime + hudAverage + hudMemory + hudAngle + hudName + hudNameLength + hudColor + hudGravity + hudTimeScale + hudBeat + hudPing;
    if (!lines) { hudText.destroy(); return; }
    float height = std::max(0.06f, 0.022f * static_cast<float>(lines));  // grows, so the text stays readable
    if (!hudText.alive() || lines != shown) { hudText.destroy(); hudText = Object::text({0.3f, height}, {1, 0.75f, 0.49f}); ready.last = -1; }
    shown = lines;
    // Floats above the right wrist, facing you
    Vec3 at = f.right.pos + kUp * (0.06f + height / 2);
    hudText.setPose({at, lookAlong(at - f.head.pos)});
    if (!ready(0.2)) return;
    std::string s;
    auto line = [&s](char const* format, auto... v) {
        char b[64];
        std::snprintf(b, sizeof b, format, v...);
        s += s.empty() ? "" : "\n";
        s += b;
    };
    if (hudSpeed) line("%.1f m/s", length(f.vel));
    if (hudHeight) line("Height %.1f m", f.pos.y);
    if (hudFps) line("%.0f FPS", fps);
    if (hudClock) {
        std::time_t t = std::time(nullptr);
        auto* now = std::localtime(&t);
        line("%02d:%02d", now->tm_hour, now->tm_min);
    }
    if (hudLobby) line("%s", lobbyText(classifyLobby(game::lobbyInfo())));
    if (hudTravel) line("Travelled %.0f m", travelled);
    if (hudCompass) {
        constexpr char const* names[]{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        int i = static_cast<int>(std::lround(yawOf(f.head.rot) / (kPi / 4)) + 8) % 8;
        line("Facing %s", names[i]);
    }
    if (hudAngle) {
        Vec3 d = forward(f.head.rot);
        line("Angle %.0f, %.0f", yawOf(f.head.rot) * 180 / kPi, std::asin(std::clamp(d.y, -1.0f, 1.0f)) * 180 / kPi);
    }
    if (hudTimer) { int t = static_cast<int>(clock_ - timerStart); line("%d:%02d", t / 60, t % 60); }
    if (hudCoords) line("%.1f, %.1f, %.1f", f.pos.x, f.pos.y, f.pos.z);
    int played = static_cast<int>(clock_ - session.start);
    if (hudPlaytime) line("Played %d:%02d:%02d", played / 3600, played / 60 % 60, played % 60);
    if (hudFrames) line("Frame %ld", session.frames);
    if (hudFrameTime) line("%.1f ms", 1000 / fps);
    if (hudAverage) line("Average %.0f FPS", static_cast<double>(session.frames) / std::max(1.0, clock_ - session.start));
    if (hudMemory) line("Memory %ld MB", memoryUsed());
    if (hudName) line("%.40s", game::nickname().c_str());
    if (hudNameLength) line("%zu chars", game::nickname().size());
    if (hudColor) {
        Color c = game::monkeyColor();
        auto part = [](float v) { return static_cast<int>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); };
        line("#%02X%02X%02X", part(c.r), part(c.g), part(c.b));
    }
    if (hudGravity) line("Gravity %.1f", game::worldGravity());
    if (hudTimeScale) line("Time x%.2f", game::timeScale());
    if (hudBeat) line("%s", session.frames / 60 % 2 ? ".." : "bump");
    if (hudPing) line("Ping %d ms", game::ping());
    hudText.setText(s);
}

// ---- Enabled mods on screen ----
// Like ii's list: top left of your view, longest name first.
Object listText;
std::string listShown;
void enabledList(Frame& f) {
    constexpr size_t kMost = 18;
    constexpr float kLine = 0.02f, kWidth = 0.4f;
    std::vector<std::string> names;
    if (menuSettings.showList)
        for (auto& c : categories())
            if (!c.alwaysAllowed)
                for (auto& m : c.mods)
                    if (m.running) names.push_back(m.name);
    std::stable_sort(names.begin(), names.end(), [](auto& a, auto& b) { return a.size() > b.size(); });
    if (names.size() > kMost) {
        std::string more = "+" + std::to_string(names.size() - kMost + 1) + " more";
        names.resize(kMost - 1);
        names.push_back(more);
    }
    float height = kLine * static_cast<float>(names.size());
    std::string text;
    for (auto& n : names) text += (text.empty() ? "" : "\n") + n;
    if (text != listShown || (!text.empty() && !listText.alive())) {
        listText.destroy();
        listShown = text;
        if (text.empty()) return;
        listText = Object::text({kWidth, height}, {1, 1, 1}, true);
        listText.setText(text);
    }
    if (text.empty()) return;
    auto const& theme = menu::kThemes[static_cast<size_t>(menuSettings.theme)];
    listText.setColor(menuSettings.rainbow ? rainbow(seconds() * 0.15f) : theme.panelA);
    listText.setPose(f.head * Pose{{-0.32f + kWidth / 2, 0.24f - height / 2, 0.8f}, kNoTurn});
}

// ---- The list ----
Mod action(char const* n, Need need, void (*run)(Frame&)) { return {n, K::Action, need, run, nullptr, nullptr, 0, nullptr, {}, false}; }
Mod choice(char const* n, int* v, std::vector<char const*> o, Need need = Need::None, void (*run)(Frame&) = nullptr) {
    return {n, K::Choice, need, run, nullptr, nullptr, 0, v, std::move(o), false};
}
template <bool* Flag> Mod flag(char const* n, Need need = Need::None, int group = 0) {
    return toggle(n, need, nullptr, clearFlag<Flag>, setFlag<Flag>, group);
}
template <bool MenuSettings::* M> Mod flag(char const* n, Need need = Need::None, int group = 0) {
    return toggle(n, need, nullptr, clearFlagM<M>, setFlagM<M>, group);
}
enum Group { kNoGroup, kGravityGroup, kTime, kSlide, kRain, kFog, kSound, kTurn, kHands, kCap, kCase, kScale, kStretch, kAutoHands };

std::vector<Category> build() {
    std::vector<Category> all;

    all.push_back({"Fly", {
        toggle("Fly [A]", Need::Move, [](Frame& f) { if (f.in.a) glide(f, forward(f.head.rot), fly()); }),
        toggle("Trigger Fly [RT]", Need::Move, [](Frame& f) { if (f.in.rightTrigger > 0.5f) glide(f, forward(f.head.rot), fly()); }),
        toggle("Joystick Fly [LS]", Need::Move, [](Frame& f) {
            Vec2 s = f.in.leftStick;
            if (std::fabs(s.x) < 0.3f && std::fabs(s.y) < 0.3f) return;
            glide(f, forward(f.head.rot) * s.y + right(f.head.rot) * s.x, fly());
        }),
#ifdef HV_STEAM
        toggle("Keyboard Fly [W A S D]", Need::Move, [](Frame& f) { steam::keyboardFly(f.vel, f.head, fly()); }),
#endif
        toggle("Hand Fly [RG]", Need::Move, [](Frame& f) { if (f.in.rightGrab) glide(f, pointing(f.right), fly()); }),
        toggle("Superman [Both Grips]", Need::Move, [](Frame& f) {
            Vec3 d = (f.left.pos + f.right.pos) * 0.5f - f.head.pos;
            if (f.in.leftGrab && f.in.rightGrab) glide(f, normalized(d), fly() * 1.5f);
        }),
        toggle("Slingshot Fly [A]", Need::Move, [](Frame& f) { if (f.in.a) push(f, forward(f.head.rot) * (fly() * 2)); }),
        toggle("Iron Man [X / A]", Need::Move, [](Frame& f) {
            if (f.in.x) push(f, right(f.left.rot) * -fly());
            if (f.in.a) push(f, right(f.right.rot) * fly());
        }),
        toggle("Jetpack [LT]", Need::Move, [](Frame& f) { if (f.in.leftTrigger > 0.1f) push(f, kUp * (22 * f.in.leftTrigger)); }),
        toggle("Bird Fly [Flap]", Need::Move, [](Frame& f) {
            static float last = 0;
            float y = (f.left.pos.y + f.right.pos.y) / 2 - f.head.pos.y;
            float down = (last - y) / f.dt;
            last = y;
            if (down > 1 && down < 15) push(f, kUp * (down * 14) + flat(forward(f.head.rot)) * (down * 5));
        }),
        toggle("Up and Down [LT / RT]", Need::Move, [](Frame& f) {
            float d = f.in.rightTrigger - f.in.leftTrigger;
            if (std::fabs(d) > 0.2f) glide(f, kUp, d * fly());
        }),
        toggle("Hover [Hold B]", Need::Move, [](Frame& f) { if (f.in.b) f.vel = {}; push(f, kUp * (f.in.b ? kGravity : 0)); }),
        toggle("Velocity Fly [A]", Need::Move, [](Frame& f) { if (f.in.a) push(f, forward(f.head.rot) * 40); }),
        toggle("Right & Left Fly [RT / LT]", Need::Move, [](Frame& f) {
            float d = f.in.rightTrigger - f.in.leftTrigger;
            if (std::fabs(d) > 0.2f) glide(f, right(f.head.rot), d * fly());
        }),
        toggle("Forward & Backward Fly [RT / LT]", Need::Move, [](Frame& f) {
            float d = f.in.rightTrigger - f.in.leftTrigger;
            if (std::fabs(d) > 0.2f) glide(f, forward(f.head.rot), d * fly());
        }),
        toggle("Fly Towards Gun [RG + RT]", Need::Raycast, [](Frame& f) {
            auto at = guns[kFlyGun].aim(f);
            if (at && guns[kFlyGun].held && length(*at - f.head.pos) > 1) glide(f, normalized(*at - f.head.pos), fly());
        }, dropGun<kFlyGun>),
        toggle("Noclip Fly [A]", Need::Noclip, [](Frame& f) {
            if (!f.in.a) return;
            noclipWanted = true;
            glide(f, forward(f.head.rot), fly());
        }),
        toggle("Dash Fly [A]", Need::Move, [](Frame& f) { if (f.in.a) f.vel = forward(f.head.rot) * 8; }),
        toggle("Bark Fly [Sticks]", Need::Move, barkFly),
        toggle("Slingshot Bark Fly [Sticks]", Need::Move, [](Frame& f) {
            for (float v : {f.in.leftStick.x, f.in.leftStick.y, f.in.rightStick.x, f.in.rightStick.y})
                if (std::fabs(v) > 0.3f) return barkFly(f);
        }),
        toggle("Zero Gravity Slingshot Fly [A]", Need::Move, [](Frame& f) { if (f.in.a) push(f, kUp * kGravity + forward(f.head.rot) * fly()); }),
        choice("Fly Speed", &flySpeed, {"Slow", "Normal", "Fast", "Insane"}),
    }});

    all.push_back({"Speed", {
        flag<&speedBoost>("Speed Boost", Need::Jump),
        flag<&gripBoost>("Grip Speed Boost [RG]", Need::Jump),
        choice("Boost Strength", &boost, {"Light", "Normal", "Strong", "Insane"}),
        flag<&uncapped>("Uncap Max Velocity", Need::Jump, kCap),
        flag<&alwaysMax>("Always Max Velocity", Need::Jump, kCap),
        flag<&noJumps>("PBBV Walk", Need::Jump, kCap),
        toggle("Funny Movement", Need::Move, [](Frame& f) { if (length(f.vel) < 60) f.vel = f.vel * (1 + f.dt); }),
        toggle("Dynamic Strafe", Need::Touch, [](Frame& f) {
            Vec3 d = flat(forward(f.head.rot)), now{f.vel.x, 0, f.vel.z};
            if (length(d) == 0 || game::touching(true) || game::touching(false)) return;
            Vec3 turned = normalized(now + d * (length(now) * 6 * f.dt)) * length(now);
            f.vel = {turned.x, f.vel.y, turned.z};
        }),
        toggle("Dash [A]", Need::Move, [](Frame& f) { if (f.pressed(&In::a)) f.vel = f.vel + forward(f.head.rot) * fly(); }),
        toggle("Dash Back [X]", Need::Move, [](Frame& f) { if (f.pressed(&In::x)) f.vel = f.vel - forward(f.head.rot) * fly(); }),
        toggle("Dash Up [B]", Need::Move, [](Frame& f) { if (f.pressed(&In::b)) f.vel.y = std::max(f.vel.y, 0.0f) + 8; }),
        action("Super Launch", Need::Move, [](Frame& f) { f.vel = f.vel + kUp * 22; }),
        toggle("Auto Run", Need::Move, [](Frame& f) {
            Vec3 d = flat(forward(f.head.rot));
            if (dot(f.vel, d) < 6) push(f, d * 25);
        }),
        toggle("Drive [LS]", Need::Move, [](Frame& f) {
            Vec3 d = flat(forward(f.head.rot)) * f.in.leftStick.y + flat(right(f.head.rot)) * f.in.leftStick.x;
            if (length(d) > 0.2f) f.vel = {d.x * fly(), f.vel.y, d.z * fly()};
        }),
        toggle("Strafe", Need::Move, [](Frame& f) {
            Vec3 d = flat(forward(f.head.rot)) * length({f.vel.x, 0, f.vel.z});
            if (length(d) > 0) f.vel = {d.x, f.vel.y, d.z};  // nothing to follow when you look straight up
        }),
        toggle("Bunny Hop", Need::Touch, [](Frame& f) {
            static Every ready;
            if ((game::touching(true) || game::touching(false)) && ready(0.35)) f.vel.y = 6;
        }),
        toggle("Bouncy Hands", Need::Touch, [](Frame& f) {
            static bool was = false;
            static Vec3 before;
            bool now = game::touching(true) || game::touching(false);
            if (now && !was && before.y < -1) f.vel.y = -before.y * 0.9f;
            was = now;
            before = f.vel;
        }),
        toggle("Brake [LG]", Need::Move, [](Frame& f) { if (f.in.leftGrab) f.vel = f.vel * std::max(0.0f, 1 - 6 * f.dt); }),
        toggle("Reverse [X]", Need::Move, [](Frame& f) { if (f.pressed(&In::x)) f.vel = f.vel * -1; }),
        toggle("Speed Limit", Need::Move, [](Frame& f) { if (length(f.vel) > 8) f.vel = normalized(f.vel) * 8; }),
        toggle("Slow Motion", Need::TimeScale, [](Frame&) { game::setTimeScale(0.5f); }, [] { game::setTimeScale(1); }, nullptr, kTime),
        toggle("Fast Motion", Need::TimeScale, [](Frame&) { game::setTimeScale(1.5f); }, [] { game::setTimeScale(1); }, nullptr, kTime),
        toggle("Cinematic Slow Motion", Need::TimeScale, [](Frame&) { game::setTimeScale(0.25f); }, [] { game::setTimeScale(1); }, nullptr, kTime),
        toggle("Cinematic Fast Motion", Need::TimeScale, [](Frame&) { game::setTimeScale(1.25f); }, [] { game::setTimeScale(1); }, nullptr, kTime),
        toggle("Launch Burst [Both Triggers]", Need::Move, [](Frame& f) {
            static bool was = false;
            bool both = f.in.leftTrigger > 0.5f && f.in.rightTrigger > 0.5f;
            if (both && !was) f.vel = f.vel + forward(f.head.rot) * 12 + kUp * 5;
            was = both;
        }),
        toggle("Cruise Assist", Need::Touch, [](Frame& f) {  // in the air, you don't lose the speed you had
            static float best = 0;
            float now = length({f.vel.x, 0, f.vel.z});
            if (game::touching(true) || game::touching(false)) { best = std::min(now, 20.0f); return; }
            if (now > 1 && now < best) f.vel = {f.vel.x * best / now, f.vel.y, f.vel.z * best / now};
            else best = std::min(now, 20.0f);
        }),
        toggle("Side Glide [LS]", Need::Move, [](Frame& f) {
            if (std::fabs(f.in.leftStick.x) > 0.3f) push(f, flat(right(f.head.rot)) * (f.in.leftStick.x * 15));
        }),
        toggle("Hop Assist", Need::Touch, [](Frame& f) {  // a little extra height when you push off
            static bool was = false;
            bool now = game::touching(true) || game::touching(false);
            if (was && !now && f.vel.y > 1) f.vel.y = std::min(f.vel.y * 1.3f, std::max(f.vel.y, 12.0f));
            was = now;
        }),
        toggle("Soft Bounce", Need::Touch, [](Frame& f) {
            static bool was = false;
            static Vec3 before;
            bool now = game::touching(true) || game::touching(false);
            if (now && !was && before.y < -1) f.vel.y = -before.y * 0.4f;
            was = now;
            before = f.vel;
        }),
        toggle("Anchor Movement [LG]", Need::Move, [](Frame& f) { if (f.in.leftGrab) f.vel = kUp * (kGravity * f.dt); }),
        toggle("Pull Mod [Grips]", Need::Touch, pull),
        choice("Pull Mod Power", &pullPower, {"Normal", "Medium", "Strong", "Powerful"}),
        toggle("Dash Left [A]", Need::Move, [](Frame& f) { if (f.pressed(&In::a)) f.vel = f.vel - right(f.head.rot) * fly(); }),
        toggle("Dash Right [A]", Need::Move, [](Frame& f) { if (f.pressed(&In::a)) f.vel = f.vel + right(f.head.rot) * fly(); }),
        toggle("Noclip Dash [A]", Need::Noclip, [](Frame& f) {
            if (!f.in.a) return;
            noclipWanted = true;
            push(f, forward(f.head.rot) * 12);
        }),
        toggle("Sticky Drive [LS]", Need::Raycast, stickyDrive),
        toggle("Long Jump [A]", Need::Move, longJump, [] { jump.on = false; }),
        toggle("Ground Helper [RG]", Need::Move, [](Frame& f) { if (f.in.rightGrab) f.vel.y = std::min(f.vel.y, 0.0f); }),
        toggle("Timer", Need::TimeScale, [](Frame&) { game::setTimeScale(kTimers[timerSpeed]); }, [] { game::setTimeScale(1); }, nullptr, kTime),
        choice("Timer Speed", &timerSpeed, {"0.1x", "0.5x", "0.75x", "1.25x", "1.5x", "2x"}),
        toggle("Freeze Movement", Need::Freeze, [](Frame&) { game::setFrozen(true); }, [] { game::setFrozen(false); }, nullptr, kFreezeGroup),
    }});

    auto g = [](char const* n, void (*tick)(Frame&)) { return toggle(n, Need::Move, tick, nullptr, nullptr, kGravityGroup); };
    all.push_back(rigCategory());

    all.push_back({"Gravity", {
        g("Low Gravity", gravity<40>), g("Moon Gravity", gravity<17>), g("Mars Gravity", gravity<38>),
        g("Zero Gravity", gravity<0>), g("High Gravity", gravity<170>), g("Jupiter Gravity", gravity<250>),
        g("Reverse Gravity", gravity<-60>),
        g("Gravity Where You Look", [](Frame& f) { push(f, kUp * kGravity + forward(f.head.rot) * kGravity); }),
        g("Gravity to Right Hand", [](Frame& f) { push(f, kUp * kGravity + normalized(f.right.pos - f.head.pos) * kGravity); }),
        g("Pulsing Gravity", [](Frame& f) { push(f, kUp * (kGravity * (1 + std::sin(seconds() * 2)))); }),
        toggle("Feather Falling", Need::Move, [](Frame& f) { f.vel.y = std::max(f.vel.y, -2.5f); }),
        toggle("Gentle Landing", Need::Raycast, [](Frame& f) {  // slows you just before the ground
            if (f.vel.y < -3 && game::raycast(f.head.pos, kUp * -1, 1 - f.vel.y * 0.3f)) f.vel.y = -3;
        }),
        toggle("Float [Hold RT]", Need::Move, [](Frame& f) { if (f.in.rightTrigger > 0.5f) push(f, kUp * kGravity); }),
        toggle("Slam Down [LT]", Need::Move, [](Frame& f) { if (f.in.leftTrigger > 0.5f) push(f, kUp * -45); }),
    }});

    all.push_back({"Platforms", {
        toggle("Platforms [Grips]", Need::None, [](Frame& f) { platform(f, true); platform(f, false); },
               [] { for (auto& p : platforms) p.destroy(); for (auto& o : outlines) o.destroy(); leftovers.clear(); }),
        flag<&platTrigger>("Use Triggers Instead"),
        flag<&platStay>("Platforms Stay 5 Seconds"),
        flag<&platRainbow>("Rainbow Platforms"),
        flag<&platOutline>("Platform Outlines"),
        flag<&platLoose>("Non-Sticky Platforms"),
        flag<&platFalls>("Platform Gravity", Need::Physics),
        toggle("Platform Gun [RG + RT]", Need::Raycast, [](Frame& f) {
            static Every ready;
            auto at = guns[kPlatGun].aim(f);
            if (!at || !guns[kPlatGun].held || !ready(0.1)) return;
            auto o = cube({0.6f, 0.05f, 0.6f}, platformColor(), true);
            Vec3 way = pointing(guns[kPlatGun].hand);
            o.setPose({*at, yaw(std::atan2(way.x, way.z))});
            shots.add(std::move(o));
        }, [] { dropGun<kPlatGun>(); shots.clear(); }),
        choice("Platform Size", &platSize, {"Small", "Normal", "Long", "Huge"}),
        choice("Platform Shape", &platShape, {"Cube", "Ball", "Column"}),
        choice("Platform Color", &platColor, colorNames()),
        toggle("Air Walk [Hold X]", Need::None, [](Frame& f) {
            if (!f.in.x) { underfoot.destroy(); return; }
            Vec3 at = f.head.pos - kUp * 1.05f;
            static float y = 0;
            if (!underfoot.alive()) { underfoot.destroy(); underfoot = cube({2, 0.05f, 2}, kColors[platColor], true); y = at.y; }
            underfoot.setPose({{at.x, y, at.z}, kNoTurn});
        }, [] { underfoot.destroy(); }),
        toggle("Drop Platform [A]", Need::None, dropPlatform, [] { dropped.clear(); }),
        toggle("Ice Trail [Grips]", Need::None, [](Frame& f) {
            static Every ready;
            if (!(f.in.leftGrab || f.in.rightGrab) || !ready(0.05)) return;
            for (bool left : {true, false}) {
                if (!(left ? f.in.leftGrab : f.in.rightGrab)) continue;
                Pose hand = left ? f.left : f.right;
                auto o = cube({0.025f, 0.3f, 0.4f}, {0.6f, 0.9f, 1}, true);
                o.setPose({palm(hand, 0.025f, left), hand.rot});
                ice.add(std::move(o));
            }
        }, [] { ice.clear(); }),
        toggle("Big Floor Below You", Need::None, [](Frame& f) {
            if (bigFloor.alive()) return;
            bigFloor.destroy();
            bigFloor = cube({30, 0.1f, 30}, kColors[platColor], true);
            bigFloor.setPose({f.head.pos - kUp * 1.3f, kNoTurn});
        }, [] { bigFloor.destroy(); }),
    }});

    all.push_back({"Teleport", {
        toggle("Teleport Gun [RG + RT]", Need::Raycast, [](Frame& f) {
            auto& gun = guns[kTeleportGun];
            auto hit = gun.aim(f, 0.2f, kColors[0]);
            if (hit && gun.clicked) goHead(f, *hit - pointing(gun.hand) * 0.4f + kUp * 0.6f);
        }, dropGun<kTeleportGun>),
        toggle("Airstrike [RG + RT]", Need::Raycast, [](Frame& f) {
            auto at = guns[kStrikeGun].aim(f);
            if (!at || !guns[kStrikeGun].clicked) return;
            goHead(f, *at + kUp * 30);
            f.vel = kUp * -20;
        }, dropGun<kStrikeGun>),
        toggle("Ender Pearl [Throw with LG]", Need::Raycast, enderPearl, [] { pearl.ball.destroy(); pearl = {}; }),
        toggle("Portal Gun [RG + RT / LT]", Need::Raycast, portalGun, dropPortals),
        toggle("Checkpoint [RG / A]", Need::Move, placeCheckpoint, [] { checkpoint.destroy(); }),
        toggle("Advanced Checkpoints [RG / LS / A]", Need::Move, manyCheckpoints, [] { for (auto& c : flags) c.ball.destroy(); flags.clear(); flagPicked = 0; }),
        toggle("C4 [RG / A]", Need::Move, c4, [] { bomb.destroy(); }),
        action("Teleport Up", Need::Move, [](Frame& f) { go(f, f.pos + kUp * 10); }),
        action("Teleport Down", Need::Move, [](Frame& f) { go(f, f.pos - kUp * 10); }),
        toggle("Right Grapple [RT]", Need::Raycast, grapple<false>, dropHook<false>),
        toggle("Left Grapple [LT]", Need::Raycast, grapple<true>, dropHook<true>),
        toggle("Blink Forward [B]", Need::Move, [](Frame& f) { if (f.pressed(&In::b)) go(f, f.pos + forward(f.head.rot) * 5); }),
        toggle("Blink Up [X]", Need::Move, [](Frame& f) { if (f.pressed(&In::x)) go(f, f.pos + kUp * 5); }),
        toggle("Rewind [Hold LG]", Need::Move, [](Frame& f) {
            if (f.in.leftGrab) {
                if (history.empty()) return;
                f.pos = history.back().first;
                f.vel = {};
                history.pop_back();
                return;
            }
            history.emplace_back(f.pos, f.time);
            while (f.time - history.front().second > 15) history.pop_front();
        }, [] { history.clear(); }),
        action("Save Spot 1", Need::Move, saveSpot<0>), action("Go to Spot 1", Need::Move, goSpot<0>),
        action("Save Spot 2", Need::Move, saveSpot<1>), action("Go to Spot 2", Need::Move, goSpot<1>),
        action("Save Spot 3", Need::Move, saveSpot<2>), action("Go to Spot 3", Need::Move, goSpot<2>),
        action("Undo Last Teleport", Need::Move, [](Frame& f) { if (hasLast) go(f, Vec3(lastPlace)); }),
        toggle("Show Saved Spots", Need::None, [](Frame&) {
            for (size_t i = 0; i < spots.size(); i++) {
                if (!spots[i].set || spots[i].marker.alive()) continue;
                spots[i].marker.destroy();
                spots[i].marker = Object::shape(Shape::Column, {0.15f, 1.5f, 0.15f}, kColors[i], false);
                spots[i].marker.setPose({spots[i].pos + kUp, kNoTurn});
            }
        }, [] { for (auto& s : spots) s.marker.destroy(); }),
    }});

    all.push_back({"Build", {
        action("Spawn Cube", Need::None, [](Frame& f) { piece(site(f, 1.5f), Shape::Cube, {0, 0.25f, 0}, {0.5f, 0.5f, 0.5f}); }),
        action("Spawn Ball", Need::None, [](Frame& f) { piece(site(f, 1.5f), Shape::Ball, {0, 0.3f, 0}, {0.6f, 0.6f, 0.6f}); }),
        action("Spawn Column", Need::None, [](Frame& f) { piece(site(f, 1.5f), Shape::Column, {0, 1.5f, 0}, {0.4f, 1.5f, 0.4f}); }),
        action("Spawn Wall", Need::None, [](Frame& f) { piece(site(f, 2), Shape::Cube, {0, 1.25f, 0}, {3, 2.5f, 0.1f}); }),
        action("Spawn Ramp", Need::None, [](Frame& f) { piece(site(f, 2.5f), Shape::Cube, {0, 0.8f, 0}, {1.5f, 0.1f, 4}, tilt(-0.45f)); }),
        action("Spawn Stairs", Need::None, [](Frame& f) {
            auto s = site(f, 1.5f);
            for (int i = 0; i < 8; i++) { float n = static_cast<float>(i); piece(s, Shape::Cube, {0, 0.15f + n * 0.3f, n * 0.4f}, {1.5f, 0.1f, 0.4f}); }
        }),
        action("Spawn Tower", Need::None, [](Frame& f) {
            auto s = site(f, 2.5f);
            for (int i = 0; i < 10; i++) { float n = static_cast<float>(i); piece(s, Shape::Cube, {0, 0.3f + n * 0.6f, 0}, {0.9f, 0.5f, 0.9f}, yaw(n * 0.3f)); }
        }),
        action("Spawn Bridge", Need::None, [](Frame& f) {
            auto s = site(f, 1);
            for (int i = 0; i < 12; i++) piece(s, Shape::Cube, {0, 0, static_cast<float>(i) * 0.7f}, {1.5f, 0.08f, 0.6f});
        }),
        action("Spawn Arch", Need::None, [](Frame& f) {
            auto s = site(f, 2.5f);
            for (int i = 0; i <= 8; i++) { float a = kPi * static_cast<float>(i) / 8; piece(s, Shape::Cube, {std::cos(a) * 1.5f, std::sin(a) * 2, 0}, {0.4f, 0.4f, 0.4f}); }
        }),
        action("Spawn Room", Need::None, [](Frame& f) {
            auto s = site(f, 0);
            piece(s, Shape::Cube, {0, -0.1f, 0}, {5, 0.1f, 5});
            piece(s, Shape::Cube, {0, 3, 0}, {5, 0.1f, 5});
            for (float d : {-2.5f, 2.5f}) { piece(s, Shape::Cube, {d, 1.45f, 0}, {0.1f, 3, 5}); piece(s, Shape::Cube, {0, 1.45f, d}, {5, 3, 0.1f}); }
        }),
        action("Spawn Parkour", Need::None, [](Frame& f) {
            auto s = site(f, 1.5f);
            for (int i = 0; i < 10; i++) { float n = static_cast<float>(i); piece(s, Shape::Cube, {std::sin(n * 1.3f) * 1.2f, n * 0.35f, n * 1.3f}, {0.7f, 0.15f, 0.7f}); }
        }),
        toggle("Throw Balls [A]", Need::Physics, [](Frame& f) {
            if (!f.pressed(&In::a)) return;
            auto o = ball(0.18f, kColors[buildColor], true);
            o.setPose({f.right.pos + pointing(f.right) * 0.3f, kNoTurn});
            o.addPhysics(pointing(f.right) * 12);
            leftovers.add(std::move(o));
        }),
        toggle("Air Draw [RT]", Need::None, [](Frame& f) { draw(f, kColors[buildColor]); }),
        toggle("Rainbow Draw [RT]", Need::None, [](Frame& f) { draw(f, rainbow(seconds() * 0.4f)); }),
        toggle("Draw Gun [RG + RT]", Need::Raycast, [](Frame& f) {
            static Every ready;
            auto at = guns[kDrawGun].aim(f);
            if (!at || !guns[kDrawGun].held || !ready(0.03)) return;
            auto o = ball(std::array{0.05f, 0.1f, 0.2f}[static_cast<size_t>(drawSize)], kColors[buildColor]);
            o.setPose({*at, kNoTurn});
            drawing.add(std::move(o));
        }, dropGun<kDrawGun>),
        choice("Build Color", &buildColor, colorNames()),
        choice("Brush Size", &drawSize, {"Thin", "Normal", "Thick"}),
        action("Undo Last Piece", Need::None, [](Frame&) { if (!builds.items.empty()) { builds.items.back().first.destroy(); builds.items.pop_back(); } }),
        action("Clear Builds", Need::None, [](Frame&) { builds.clear(); }),
        action("Clear Drawing", Need::None, [](Frame&) { drawing.clear(); }),
    }});

    all.push_back(projectileCategory());

    // Only what changes you, or the rules of a lobby that you host
    Mod tagged = action("Tag Status", Need::Tagging, [](Frame&) {});
    tagged.note = []() -> char const* {
        auto on = game::amTagged();
        if (!on) return "No tag game";
        return tagHost() ? *on ? "Tagged" : "Not tagged" : *on ? "Tagged, not host" : "Free, not host";
    };
    all.push_back({"Advantages", {
        tagged,
        action("Tag Self", Need::Tagging, [](Frame&) { tagSelf(); }),
        action("Untag Self", Need::Tagging, [](Frame&) { game::tagMe(false); }),
        toggle("Anti Tag", Need::Tagging, [](Frame&) {
            // The game tells the whole lobby each time, and may pick you again
            static Every ready;
            if (game::tagState() == game::TagState::Tagged && ready(1)) game::tagMe(false);
        }),
        toggle("No Tag Freeze", Need::Freeze, [](Frame&) { game::setFrozen(false); }, nullptr, nullptr, kFreezeGroup),
        toggle("Infection to Tag", Need::Tagging, [](Frame&) { game::setInfectionFrom(99); }, [] { game::setInfectionFrom({}); }, nullptr, kTagGroup),
        toggle("Tag to Infection", Need::Tagging, [](Frame&) { game::setInfectionFrom(1); }, [] { game::setInfectionFrom({}); }, nullptr, kTagGroup),
    }});

    Mod club = action("Lobby Status", Need::Tagging, [](Frame&) {});
    club.note = clubNote;
    Mod ask = action("Ask to Join", Need::Tagging, [](Frame& f) { if (canAgree(game::lobbyInfo())) consent.ask(f.time); });
    ask.note = askNote;
    all.push_back({"Tag Mods", {
        club,
        ask,
        toggle("Tag Gun [RG + RT]", Need::Tagging, [](Frame& f) { if (auto p = aimedPlayer<kTagGun>(f)) queueTags({*p}, true); }, dropGun<kTagGun>),
        toggle("Untag Gun [RG + RT]", Need::Tagging, [](Frame& f) { if (auto p = aimedPlayer<kUntagGun>(f)) queueTags({*p}, false); }, dropGun<kUntagGun>),
        toggle("Tag All Except Gun [RG + RT]", Need::Tagging, [](Frame& f) {
            auto p = aimedPlayer<kExceptGun>(f);
            if (!p) return;
            auto all = tagTargets(f, false);
            std::erase_if(all, [&](auto& o) { return o.who == p->who; });
            queueTags(all, true);
        }, dropGun<kExceptGun>),
        action("Tag All", Need::Tagging, [](Frame& f) { queueTags(tagTargets(f, false), true); }),
        action("Untag All", Need::Tagging, [](Frame& f) { queueTags(tagTargets(f, true), false); }),
        action("Tag Random", Need::Tagging, [](Frame& f) {
            if (auto all = tagTargets(f, false); !all.empty()) queueTags({all[static_cast<size_t>(std::rand()) % all.size()]}, true);
        }),
        action("Tag Nearest", Need::Tagging, [](Frame& f) { if (auto all = tagTargets(f, false); !all.empty()) queueTags({all.front()}, true); }),
        action("Tag Farthest", Need::Tagging, [](Frame& f) { if (auto all = tagTargets(f, false); !all.empty()) queueTags({all.back()}, true); }),
        toggle("Tag Aura", Need::Tagging, tagAura),
        toggle("Grip Tag Aura [RG]", Need::Tagging, [](Frame& f) { if (f.in.rightGrab) tagAura(f); }),
        toggle("Untag Aura [RG]", Need::Tagging, [](Frame& f) { if (f.in.rightGrab) tagNear(f, false); }),
        toggle("Tag Aura All", Need::Tagging, [](Frame& f) {
            if (!tagQueue.empty() || !tagHost()) return;
            auto free = tagTargets(f, false), tagged = tagTargets(f, true);
            std::erase_if(free, [&](auto& p) { return std::none_of(tagged.begin(), tagged.end(), [&](auto& t) { return length(t.at - p.at) <= auraSize(); }); });
            if (!free.empty()) queueTags(free, true);
        }),
        choice("Tag Aura Range", &auraRange, {"Short", "Normal", "Far"}),
        toggle("No Tagging", Need::Tagging, [](Frame&) { game::stopTagging(true); }, [] { game::stopTagging(false); }),
    }});
    all.push_back({"Effects", {
        effect<Effects::LeftTrail>(), effect<Effects::RightTrail>(),
        flag<&rainbowTrails>("Rainbow Trails"),
        effect<Effects::Breadcrumbs>(), effect<Effects::Halo>(), effect<Effects::Crown>(), effect<Effects::OrbitingBalls>(), effect<Effects::BodyRing>(),
        effect<Effects::HandCubes>(), effect<Effects::Wings>(), effect<Effects::Tail>(), effect<Effects::Fireflies>(), effect<Effects::SparkleHands>(),
        effect<Effects::LaserPointers>(),
        toggle("Jump Trajectory", Need::Raycast, trajectory, [] { for (auto& o : path) o.destroy(); }),
        effect<Effects::DiscoFloor>(),
    }});

    auto fog = [](char const* n, void (*tick)(Frame&)) { return toggle(n, Need::Fog, tick, game::resetFog, nullptr, kFog); };
    all.push_back(visualCategory());
    for (auto& m : {
        flag<&hudName>("Nickname Overlay", Need::Nickname), flag<&hudNameLength>("Nickname Length Overlay", Need::Nickname), flag<&hudColor>("Color Overlay", Need::Rig),
        flag<&hudGravity>("Gravity Overlay", Need::Gravity), flag<&hudTimeScale>("Time Scale Overlay", Need::Clock), flag<&hudBeat>("Heartbeat Overlay"),
        flag<&hudPing>("Ping Overlay", Need::Ping)}) all.back().mods.push_back(m);
    all.push_back(bot::category());
    all.push_back({"World", {
        action("Morning", Need::Sky, [](Frame&) { game::setTimeOfDay(1); }),
        action("Day", Need::Sky, [](Frame&) { game::setTimeOfDay(3); }),
        action("Evening", Need::Sky, [](Frame&) { game::setTimeOfDay(7); }),
        action("Night", Need::Sky, [](Frame&) { game::setTimeOfDay(0); }),
        action("Next Time of Day", Need::Sky, [](Frame&) { game::stepTimeOfDay(1); }),
        action("Previous Time of Day", Need::Sky, [](Frame&) { game::stepTimeOfDay(-1); }),
        toggle("Fast Day Cycle", Need::Sky, [](Frame&) { static Every ready; if (ready(4)) game::stepTimeOfDay(1); }, game::resetTimeOfDay),
        action("Reset Time", Need::Sky, [](Frame&) { game::resetTimeOfDay(); }),
        toggle("Rain", Need::Weather, nullptr, game::resetWeather, [] { game::setRain(true); }, kRain),
        toggle("Clear Skies", Need::Weather, nullptr, game::resetWeather, [] { game::setRain(false); }, kRain),
        fog("No Fog", [](Frame&) { game::setFog({0, 0, 0, 0}, 0, 0, 0); }),
        fog("White Fog", [](Frame&) { game::setFog({0.9f, 0.9f, 0.95f, 0.6f}, 25, 10, 40); }),
        fog("Pink Fog", [](Frame&) { game::setFog({1, 0.4f, 0.75f, 0.5f}, 30, 10, 40); }),
        fog("Blue Fog", [](Frame&) { game::setFog({0.2f, 0.4f, 1, 0.5f}, 30, 10, 40); }),
        fog("Toxic Fog", [](Frame&) { game::setFog({0.3f, 0.9f, 0.2f, 0.5f}, 30, 10, 40); }),
        fog("Rainbow Fog", [](Frame&) { Color c = rainbow(seconds() * 0.1f); c.a = 0.5f; game::setFog(c, 30, 10, 40); }),
        toggle("Fullbright", Need::Light, [](Frame&) { game::setFullbright(true); }, [] { game::setFullbright(false); }),
    }});

    all.push_back({"Movement", {
        flag<&picoHands>("Pico 4 Physics", Need::Hands, kHands),
        flag<&predictions>("Predictions", Need::Hands, kHands),
        choice("Prediction Amount", &predictionAmount, {"Low", "Normal", "High", "Extreme"}, Need::Hands),
        toggle("Smooth Turn [RS]", Need::Turn, [](Frame& f) { float x = f.in.rightStick.x; if (std::fabs(x) > 0.3f) game::turn(x * kTurnSpeeds[turnSpeed] * f.dt); }, nullptr, nullptr, kTurn),
        choice("Turn Speed", &turnSpeed, {"Slow", "Normal", "Fast"}),
        toggle("Quick 180 [RS Down]", Need::Turn, [](Frame& f) { if (f.in.rightStick.y < -0.8f && f.was.rightStick.y >= -0.8f) game::turn(180); }),
        toggle("Spin", Need::Turn, [](Frame& f) { game::turn(180 * f.dt); }, nullptr, nullptr, kTurn),
        toggle("Long Arms", Need::Arms, [](Frame&) { game::setArmLength(kArms[armLength]); }, [] { game::setArmLength(1); }, nullptr, kScale),
        choice("Arm Length", &armLength, {"Slightly Long", "Long", "Very Long", "Huge"}),
        toggle("Extenders [RT]", Need::Arms, extenders, [] { game::setArmLength(1); }, [] { extended = 0; }, kScale),
        handMod<stickArms>("Stick Long Arms", kStretch), handMod<stretch<1, 1>>("Multiplied Long Arms", kStretch),
        handMod<stretch<0, 1>>("Vertical Long Arms", kStretch), handMod<stretch<1, 0>>("Horizontal Long Arms", kStretch),
        flag<&slideControl>("Slide Control", Need::Slide),
        flag<&slippery>("Slippery Hands", Need::Slide, kSlide),
        flag<&grippy>("Grippy Hands", Need::Slide, kSlide),
        toggle("Noclip [RT]", Need::Noclip, [](Frame& f) { if (f.in.rightTrigger > 0.5f) noclipWanted = true; }),
        toggle("Wall Walk [Grips]", Need::Raycast, wallWalk),
        toggle("Legitimate Wall Walk [Grips]", Need::Touch, [](Frame& f) {
            auto& c = contact(f);
            for (bool left : {false, true}) {
                Vec3 normal;
                if ((left ? f.in.leftGrab : f.in.rightGrab) && game::raycast((left ? f.left : f.right).pos, c.normal[left] * -1, 0.2f, &normal))
                    push(f, normal * -2);
            }
        }),
        toggle("Wall Helper [RG]", Need::Touch, wallHelper, [] { alongWall = wallTrigger = false; }),
        toggle("Play Space Drag [Grips]", Need::Move, [](Frame& f) {
            static Vec3 last[2];
            for (bool left : {false, true}) {
                Vec3 reach = (left ? f.left : f.right).pos - f.head.pos;
                if (left ? f.in.leftGrab && f.was.leftGrab : f.in.rightGrab && f.was.rightGrab) f.vel = f.vel - (reach - last[left]) * 10;
                last[left] = reach;
            }
        }),
        handMod<autoWalk>("Auto Walk [LS]", kAutoHands), handMod<funnyRun>("Auto Funny Run [RG]", kAutoHands),
        handMod<climb<true>>("Auto Pinch Climb [RG]", kAutoHands), handMod<climb<false>>("Auto Elevator Climb [RG]", kAutoHands),
        handMod<flickJump>("Flick Jump [A]"), handMod<throwHands>("Throw Controllers [X / A]", kAutoHands),
        handMod<flickHands>("Controller Flick [X / A]", kAutoHands), handMod<flipHands>("Flip Hands"),
        handMod<freezeHand<true>>("Freeze Left Hand"), handMod<freezeHand<false>>("Freeze Right Hand"),
        toggle("Lock Height", Need::Move, [](Frame& f) { f.vel.y = kGravity * f.dt; }),
        toggle("Clockwise Rotating Playspace", Need::Turn, [](Frame& f) { game::turn(40 * f.dt); }, nullptr, nullptr, kTurn),
        toggle("Counter Clockwise Rotating Playspace", Need::Turn, [](Frame& f) { game::turn(-40 * f.dt); }, nullptr, nullptr, kTurn),
        toggle("Zero Gravity Menu", Need::Move, [](Frame& f) { if (menuOpen) push(f, kUp * kGravity); }),
        toggle("Freeze Player in Menu", Need::Move, [](Frame& f) { if (menuOpen) f.vel = kUp * (kGravity * f.dt); }),
        toggle("Rumble", Need::None, [](Frame&) {
            static Every ready;
            if (ready(0.05)) for (bool left : {true, false}) game::vibrate(left, 1, 0.06f);
        }),
    }});

    all.push_back(soundCategory());
    all.push_back(micCategory());

    all.push_back({"Info Display", {
        flag<&hudSpeed>("Speed"), flag<&hudHeight>("Height"), flag<&hudFps>("FPS"), flag<&hudClock>("Clock"),
        flag<&hudLobby>("Lobby Type"), flag<&hudTravel>("Distance Travelled"), flag<&hudCompass>("Compass"),
        toggle("Stopwatch", Need::None, nullptr, clearFlag<&hudTimer>, [] { hudTimer = true; timerStart = clock_; }),
        flag<&hudCoords>("Coordinate Overlay"), flag<&hudPlaytime>("Playtime Overlay"), flag<&hudFrames>("Frame Counter Overlay"),
        flag<&hudFrameTime>("Frametime Counter"), flag<&hudAverage>("Average FPS Counter"), flag<&hudMemory>("Memory Overlay"), flag<&hudAngle>("Angle Overlay"),
        action("Reset Distance", Need::None, [](Frame&) { travelled = 0; }),
    }});

    all.push_back({"Performance", {
        choice("Hz", &hz, {"Default", "144", "120", "90", "80", "72", "60", "45", "30"}, Need::None, [](Frame&) { applyRate(kRates[hz]); }),
        toggle("Low Detail Models", Need::Lod, nullptr, restoreQuality<&oldLod, Quality::Lod>, [] { oldLod = game::quality(Quality::Lod); game::setQuality(Quality::Lod, 0.4f); }),
        toggle("Potato Textures", Need::Textures, nullptr, restoreQuality<&oldTexture, Quality::TextureLimit>, lowerQuality<&oldTexture, Quality::TextureLimit, 3>),
        toggle("No Edge Smoothing", Need::Smoothing, nullptr, restoreQuality<&oldSmoothing, Quality::AntiAliasing>, lowerQuality<&oldSmoothing, Quality::AntiAliasing, 0>),
        toggle("Short View Distance", Need::View, nullptr, [] { game::setViewDistance(oldView); }, [] { oldView = game::viewDistance(); game::setViewDistance(60); }),
        toggle("Mute Game", Need::Volume, nullptr, [] { game::setVolume(1); }, [] { game::setVolume(0); }, kSound),
        toggle("Half Volume", Need::Volume, nullptr, [] { game::setVolume(1); }, [] { game::setVolume(0.5f); }, kSound),
    }});

    all.push_back({"Menu Settings", {
        action("Turn Everything Off", Need::None, [](Frame&) { turnAllOff(); }),
        flag<&MenuSettings::imgui>("ImGui Menu", Need::Panel),
        choice("Theme", &menuSettings.theme, {"HyperViper", "ii Orange", "Midnight", "Ocean", "Forest", "Bubblegum", "Blood", "Grape", "Hacker"}),
        flag<&MenuSettings::rainbow>("Rainbow Menu"),
        choice("Menu Size", &menuSettings.size, {"Small", "Normal", "Big"}),
        choice("Click Sound", &menuSettings.sound, {"Creamy", "Click", "Can"}),
        choice("Click Volume", &menuSettings.volume, {"Off", "Quiet", "Normal", "Loud"}),
        choice("Vibration", &menuSettings.haptics, {"Off", "Normal", "Strong"}),
        flag<&MenuSettings::rightHand>("Right Hand Menu [B]"),
        flag<&MenuSettings::flip>("Flip Menu"),
        flag<&MenuSettings::outline>("Outline Menu"),
        flag<&MenuSettings::checkboxes>("Checkbox Buttons"),
        flag<&MenuSettings::rainbowText>("Rainbow Text"),
        flag<&MenuSettings::lower>("Lowercase Mode", Need::None, kCase),
        flag<&MenuSettings::upper>("Uppercase Mode", Need::None, kCase),
        flag<&MenuSettings::smallCaps>("Small-Caps Text", Need::None, kCase),
        flag<&MenuSettings::underline>("Underline Text"),
        flag<&MenuSettings::strike>("Strikethrough Text"),
        flag<&MenuSettings::hidePointer>("Hide Pointer"),
        flag<&MenuSettings::hidePages>("Disable Page Number"),
        flag<&MenuSettings::hideTitle>("Disable Menu Title"),
        flag<&MenuSettings::hideLeave>("Disable Disconnect Button"),
        flag<&MenuSettings::hideSearch>("Disable Search Button"),
        flag<&MenuSettings::hideReturn>("Disable Return Button"),
        flag<&MenuSettings::alphabetical>("Alphabetize Menu"),
        flag<&MenuSettings::slowFade>("Slow Gradient Fade"),
        flag<&MenuSettings::flipFade>("Flip Gradients"),
        flag<&MenuSettings::swapColors>("Swap Button Colors"),
        flag<&MenuSettings::slowFps>("Slow FPS Counter"),
        flag<&MenuSettings::gripless>("Gripless Guns"),
        flag<&MenuSettings::triggerless>("Triggerless Guns"),
        flag<&MenuSettings::gunLeft>("Swap Gun Hand"),
        flag<&MenuSettings::smoothDot>("Smooth Gun Pointer"),
        toggle("Hide Enabled Mods List", Need::None, nullptr, [] { menuSettings.showList = true; }, [] { menuSettings.showList = false; }),
        toggle("Hide FPS", Need::None, nullptr, [] { menuSettings.showFps = true; }, [] { menuSettings.showFps = false; }),
        flag<&hideFromOthers>("Hide From Menu Users", Need::Others),
    }, true});
    return all;
}

void setRunning(Mod& m, bool on) {
    if (m.running == on) return;
    m.running = on;
    if (on ? m.on : m.off) (on ? m.on : m.off)();
}

// ---- Saving ----
// One line per item, by name, so the file still works after mods are added or moved.
std::string savePath, guardPath;
bool guardWanted = false;
double guardUntil = 0;
void endGuard() {
    if (guardUntil != 0) std::remove(guardPath.c_str());
    guardUntil = 0;
}

constexpr char const* kBotCode = "Bot Pairing Code";
constexpr char const* kPicked = "Picked Projectile";
void save() {
    if (savePath.empty()) return;
    std::string temp = savePath + ".new";
    {
        std::ofstream out(temp, std::ios::binary);
        for (auto& c : categories())
            for (auto& m : c.mods) {
                if (m.kind == Mod::Choice) out << m.name << '\t' << m.options[static_cast<size_t>(*m.value)] << '\n';
                if (m.kind == Mod::Toggle && m.enabled) out << m.name << "\ton\n";
            }
        if (!bot::code().empty()) out << kBotCode << '\t' << bot::code() << '\n';
        if (!pickedProjectile().empty()) out << kPicked << '\t' << pickedProjectile() << '\n';
        if (!out.flush()) { LOGE("couldn't save settings"); return; }
    }
    // Replaced in one step, so closing the game midway can't leave half a file.
    std::error_code error;
    std::filesystem::rename(temp, savePath, error);
    if (error) LOGE("couldn't save settings");
}

}  // namespace

void saveMods() { save(); }

double frameWait(double now) {
    if (!holdBack) return 0;
    double period = framePeriod;
    nextFrame += period;
    if (nextFrame < now - period || nextFrame > now + period) nextFrame = now;  // just started, or fell behind
    return std::max(0.0, nextFrame - now);
}

void changeMovement(bool rightGrab) {
    restoreMovement();
    if (speedBoost || (gripBoost && rightGrab) || uncapped || alwaysMax || noJumps) {
        // Never slower than the game's own speed, which goes up when you're tagged
        float most = game::tune(Tune::MaxJumpSpeed), multiplier = game::tune(Tune::JumpMultiplier);
        if (speedBoost || (gripBoost && rightGrab)) {
            most = std::max(most, kBoosts[boost][0]);
            multiplier = std::max(multiplier, kBoosts[boost][1]);
        }
        if (uncapped) most = 1000;
        if (alwaysMax) multiplier = 99999;
        if (noJumps) most = 0;
        change(Tune::MaxJumpSpeed, most);
        change(Tune::JumpMultiplier, multiplier);
    }
    if (slideControl) change(Tune::SlideControl, 1);
    if (slippery) game::slipThisFrame();
    // A surface counts as slippery if it's above both of these, and nothing is above 1
    if (grippy) { change(Tune::SlideFactor, 1); change(Tune::IceThreshold, 1); }
}
void restoreMovement() {
    for (auto& [tune, value] : changed) game::setTune(tune, value);
    changed.clear();
}

bool predictionsOn() { return predictions || picoHands || !handSteps.empty(); }

namespace {
struct TrackedHand { Vec3 last, velocity, offset; };
TrackedHand trackedHands[2];
}

void predictHands(double now, game::Input const& in) {
    static double before = -1;
    float dt = static_cast<float>(now - before);
    bool fresh = before < 0 || dt > 0.2f;  // just switched on, or the game paused
    before = now;
    auto head = game::head();
    if (!head || dt <= 0) return;
    Hands all{{}, {}, *head, in, now, std::min(dt, 0.05f)};
    Vec3 real[2];
    bool found[2]{};
    for (bool left : {false, true}) {
        auto at = game::controller(left);
        if (!at) continue;
        auto& h = trackedHands[left];
        Vec3 reach = *at - head->pos;  // from the head, so flying or falling doesn't count
        if (fresh) h.velocity = {};
        else h.velocity = h.velocity + ((reach - h.last) * (1 / dt) - h.velocity) * std::min(1.0f, dt / (picoHands ? 0.07f : 0.04f));
        h.last = reach;
        // Pico 4 Physics is an imitation: Pico's tracking is known for hands that lead a swing and
        // glide past the point where you stop. The slower average above gives that glide.
        Vec3 ahead = h.velocity * (picoHands ? 0.035f : predictions ? kPredictions[predictionAmount] : 0);
        if (float n = length(ahead); n > 1) ahead = ahead * (1 / n);
        found[left] = true;
        real[left] = *at;
        all.at[left] = *at + ahead;
        all.speed[left] = h.velocity;
    }
    if (found[0] && found[1]) for (auto step : handSteps) step(all);
    for (bool left : {false, true}) {
        if (!found[left]) continue;
        trackedHands[left].offset = all.at[left] - real[left];
        game::setController(left, all.at[left]);
    }
}

void restoreHands() {
    for (bool left : {false, true}) {
        auto& h = trackedHands[left];
        if (length(h.offset) > 0)
            if (auto at = game::controller(left)) game::setController(left, *at - h.offset);
        h.offset = {};
    }
}

std::vector<Category>& categories() {
    static std::vector<Category> all = build();
    return all;
}

void press(Mod& m, Frame& f) {
    if (!game::has(m.need)) return;
    clock_ = f.time;
    if (m.kind == Mod::Choice) *m.value = (*m.value + 1) % static_cast<int>(m.options.size());
    if (m.kind == Mod::Toggle) {
        // Switch off the rest of the group first, so what they changed is restored before
        // this one records the original values.
        if (!m.enabled && m.group)
            for (auto& c : categories())
                for (auto& other : c.mods)
                    if (&other != &m && other.group == m.group) { other.enabled = false; setRunning(other, false); }
        m.enabled = !m.enabled;
        setRunning(m, m.enabled);
    } else if (m.tick) {
        m.tick(f);
    }
    save();  // also after an action, because Reset Rig switches mods off
}

void pauseMods() {
    endGuard();
    bot::pause();
    stopTags();
    for (auto& c : categories())
        if (!c.alwaysAllowed)
            for (auto& m : c.mods) setRunning(m, false);
    for (auto* p : {&ice, &leftovers, &builds, &drawing, &shots, &dropped}) p->clear();
    effects.clear();
    game::setCollisions(true);
    hudText.destroy();
    listText.destroy();
    applyRate(0);
}

void resumeMods() {
    if (guardWanted) {
        std::ofstream guard(guardPath);
        guardUntil = -1;  // the time is set on the first frame
        guardWanted = false;
    }
    for (auto& c : categories())
        for (auto& m : c.mods)
            if (m.enabled) setRunning(m, true);
    if (hz) applyRate(kRates[hz]);
}

void turnAllOff() {
    pauseMods();
    for (auto& c : categories())
        if (!c.alwaysAllowed)
            for (auto& m : c.mods) m.enabled = false;
    hz = 0;
    save();
}

void loadMods(std::string const& path, std::string const& oldPath) {
    savePath = path;
    guardPath = path + ".starting";
    // Still there from last time means the game closed within seconds of switching mods on.
    // One of them may be crashing it, so keep the settings but leave the mods off.
    bool crashed = std::ifstream(guardPath).good();
    bool renamed = !std::ifstream(path).good();
    std::ifstream in(renamed ? oldPath : path, std::ios::binary);
    int count = 0;
    for (std::string line; std::getline(in, line);) {
        size_t tab = line.find('\t');
        if (tab == line.npos) continue;
        std::string name = line.substr(0, tab), value = line.substr(tab + 1);
        if (name == kBotCode) bot::setCode(value);
        if (name == kPicked) pickProjectile(value);
        if (renamed && name == "Theme") continue;  // start on the new main theme
        for (auto& c : categories())
            for (auto& m : c.mods) {
                if (m.name != name) continue;
                if (m.kind == Mod::Choice)
                    for (size_t i = 0; i < m.options.size(); i++)
                        if (value == m.options[i]) *m.value = static_cast<int>(i);
                if (m.kind != Mod::Toggle || !game::has(m.need) || (crashed && !c.alwaysAllowed)) continue;
                m.enabled = true;
                count++;
                if (c.alwaysAllowed) setRunning(m, true);
            }
    }
    if (crashed) hz = 0;
    if (crashed) LOGI("the game closed right after mods came on last time, so they stay off");
    else LOGI("restored %d saved mods", count);
    std::remove(guardPath.c_str());
    guardWanted = count > 0 && !crashed;
}

void tickMods(Frame& f) {
    clock_ = f.time;
    static Vec3 before = f.pos;
    float step = length(f.pos - before);
    if (step < 5) travelled += step;  // ignore teleports
    before = f.pos;
    fps += (1 / f.dt - fps) * 0.05f;
    if (session.start < 0) session.start = f.time;
    session.frames++;
    noclipWanted = false;
    rigInput(f);
    for (auto& c : categories())
        for (auto& m : c.mods)
            if (m.running && m.tick) m.tick(f);
    tickTags(f);
    bot::tick(f);
    game::setCollisions(!noclipWanted);
    for (auto* p : {&ice, &leftovers, &shots}) p->expire();
    effects.expire();
    hud(f);
    enabledList(f);
    if (guardUntil < 0) guardUntil = f.time + 10;
    if (guardUntil > 0 && f.time > guardUntil) endGuard();
}
