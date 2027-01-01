#include "rig.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

using game::Need, game::RigPose, game::Torso;

namespace {

constexpr Vec3 kUp{0, 1, 0};
constexpr Vec3 kGone{0, -99999, 0};

Frame now{};
RigPose real;
RigPose shown;
Torso tracked;
bool posed = false;

enum Slot { kWhere, kBody, kLimbs, kHead, kShow, kSlots };
using Step = void (*)(RigPose&);
std::array<Step, kSlots> steps{};
struct Memory {
    bool fresh = true;
    double start = 0;
    RigPose from;
    Vec3 pos, vel;
    float angle = 0, pitch = 0;
};
std::array<Memory, kSlots> memory;

template <Slot S, Step Run> void stepOn() { steps[S] = Run; memory[S] = {}; }
template <Slot S, Step Run> void stepOff() { if (steps[S] == Run) steps[S] = nullptr; }
template <Slot S, Step Run>
Mod pose(char const* name, void (*tick)(Frame&) = nullptr) {
    return {name, Mod::Toggle, Need::Rig, tick, stepOn<S, Run>, stepOff<S, Run>, 100 + S, nullptr, {}, false};
}

RigPose frozen(RigPose r) {
    if (r.torso.kind == Torso::Live) r.torso = tracked;
    return r;
}
bool hold(Memory& m, bool button, RigPose const& r) {
    if (!button) { m = {}; return false; }
    if (m.fresh) { m.fresh = false; m.from = frozen(r); m.pos = r.body.pos; m.start = now.time; }
    return true;
}

float random(float from, float to) { return from + (to - from) * static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }
Quat randomTurn() { return euler(random(0, 360), random(0, 360), random(0, 360)); }
Vec3 shake(float most) { return {random(-most, most), random(-most, most), random(-most, most)}; }
float wave(float speed) { return static_cast<float>(std::sin(now.time * static_cast<double>(speed))); }
float spin(float degreesPerSecond) { return static_cast<float>(std::fmod(now.time * static_cast<double>(degreesPerSecond), 360)); }
float headYaw() { return yawOf(now.head.rot) * 180 / kPi; }
Vec3 middle(RigPose const& r) { return r.body.pos - kUp * 0.15f; }

void move(RigPose& r, Vec3 by) { for (auto* p : {&r.body, &r.head, &r.left, &r.right}) p->pos = p->pos + by; }
void moveTo(RigPose& r, Vec3 to) { move(r, to - r.body.pos); }
void turnAll(RigPose& r, Quat to) {
    Pose old = r.body;
    r.body.rot = to;
    for (auto* p : {&r.head, &r.left, &r.right})
        *p = r.body * Pose{rotate(inverse(old.rot), p->pos - old.pos), inverse(old.rot) * p->rot};
}
void turnBody(RigPose& r, Quat to) {
    r.body.rot = to;
    r.torso.kind = Torso::Straight;
}
void moveBody(RigPose& r, Vec3 by) { r.body.pos = r.body.pos + by; r.head.pos = r.head.pos + by; }
void hands(RigPose& r, Vec3 left, Vec3 right, Quat rot) {
    r.left = {left, rot * r.leftTwist};
    r.right = {right, rot * r.rightTwist};
    r.torso.kind = Torso::Straight;
}
Vec3 at(RigPose const& r, float x, float y, float z) { return r.body.pos + rotate(r.body.rot, {x, y, z}); }
void spazHead(RigPose& r) { r.head.rot = r.head.rot * randomTurn(); }
bool nowAndThen(Memory& m) {
    if (now.time > m.start) {
        m.fresh = !m.fresh;
        m.start = now.time + static_cast<double>(m.fresh ? random(1, 4) : random(0.2f, 1));
    }
    return !m.fresh;
}
float turnTowards(float from, float to, float part) { return from + std::remainder(to - from, 360.0f) * part; }

void steer(Memory& m) {
    if (m.fresh) { m.fresh = false; m.angle = headYaw(); }
    Vec2 l = now.in.leftStick, r = now.in.rightStick, s = std::hypot(l.x, l.y) > std::hypot(r.x, r.y) ? l : r;
    if (std::hypot(s.x, s.y) < 0.05f) return;
    m.angle += s.x * 200 * now.dt;
    m.pitch -= s.y * 200 * now.dt;
}

bool ghost = false, hidden = false;
RigPose ghostPose;
bool ghostFresh = false;
bool updateNow = false;

game::Object marker;
bool placing = false;
Vec3 place;
void aimRig(Frame& f) {
    auto gun = gunHand(f);
    auto hit = gun.grip ? game::raycast(gun.hand.pos, pointing(gun.hand), 200) : std::nullopt;
    placing = hit && gun.trigger;
    if (!hit) { marker.destroy(); return; }
    if (!marker.alive()) { marker.destroy(); marker = game::Object::shape(game::Shape::Ball, {0.12f, 0.12f, 0.12f}, {0.6f, 0.25f, 0.85f}, false); }
    marker.setPose({*hit, {}});
    place = *hit + kUp;
}
void rigGun(RigPose& r) { if (placing) moveTo(r, place); }

void physics(RigPose& r) {
    auto& m = memory[kWhere];
    if (!hold(m, now.in.rightTrigger > 0.5f, r)) return;
    if (m.start == now.time) m.vel = now.vel;
    m.vel = m.vel - kUp * (9.81f * now.dt);
    Vec3 step = m.vel * now.dt, normal;
    float speed = length(m.vel);
    if (auto hit = game::raycast(m.pos, normalized(step), length(step) + 0.25f, &normal); hit && length(normal) > 0) {
        m.vel = (m.vel - normal * (2 * dot(m.vel, normal))) * 0.5f;
        step = m.vel * now.dt;
    }
    m.pos = m.pos + step;
    m.angle += std::min(speed, 8.0f) * 60 * now.dt;
    RigPose thrown = m.from;
    turnAll(thrown, m.from.body.rot * euler(m.angle, 0, 0));
    moveTo(thrown, m.pos);
    r = thrown;
}

void arms(RigPose& r) { hands(r, at(r, -1, 0, 0), at(r, 1, 0, 0), r.body.rot); }
void upright(RigPose& r) { r.head.rot = r.body.rot; }
void spinning(RigPose& r, Memory const& m, Vec3 where) {
    moveTo(r, where);
    r.body.rot = m.from.body.rot * yaw(static_cast<float>(std::fmod((now.time - m.start) * 720, 360)) * kPi / 180);
    upright(r);
    arms(r);
}

struct Slow { Vec3 pos; Quat rot; };
std::array<Slow, 3> slow;
void ghostly(RigPose& r) {
    auto& m = memory[kLimbs];
    std::array<Pose*, 3> parts{&r.head, &r.left, &r.right};
    Vec3 neck = r.body.pos - r.head.pos;
    for (size_t i = 0; i < 3; i++) {
        auto& s = slow[i];
        if (m.fresh) s = {parts[i]->pos, parts[i]->rot};
        Vec3 left = parts[i]->pos - s.pos;
        if (length(left) > 0.05f) s.pos = s.pos + normalized(left) * std::min(length(left), 0.9f * now.dt);
        float angle = angleBetween(s.rot, parts[i]->rot);
        if (angle > 11.5f) s.rot = mix(s.rot, parts[i]->rot, std::min(1.0f, 180 * now.dt / angle));
        *parts[i] = {s.pos, s.rot};
    }
    m.fresh = false;
    turnBody(r, yaw(yawOf(r.head.rot)));
    r.body.pos = r.head.pos + neck;
}

long frame = 0;
bool swapped() {
    static bool first = false;
    static double picked = 0;
    if (now.time - picked > 0.1) { picked = now.time; first = std::rand() / 7 % 2; }
    return (frame % 2 != 0) != first;
}

void reset(Frame&) {
    for (auto& c : categories())
        if (c.name == "Rig")
            for (auto& m : c.mods) {
                if (m.running && m.off) m.off();
                m.running = m.enabled = false;
            }
    ghost = hidden = false;
}

}

Category rigCategory() {
    using P = RigPose;
    return {"Rig", {
        {"Ghost [A]", Mod::Toggle, Need::Rig, [](Frame& f) {
            if (!f.pressed(&game::Input::a)) return;
            ghost = !ghost;
            ghostFresh = true;
        }, nullptr, [] { ghost = false; }, 0, nullptr, {}, false},
        {"Invisible [B]", Mod::Toggle, Need::Rig, [](Frame& f) { if (f.pressed(&game::Input::b)) hidden = !hidden; },
         nullptr, [] { hidden = false; }, 0, nullptr, {}, false},
        {"Reset Rig", Mod::Action, Need::Rig, reset, nullptr, nullptr, 0, nullptr, {}, false},

        {"Rig Gun [RG + RT]", Mod::Toggle, Need::Rig, aimRig, stepOn<kWhere, rigGun>, [] {
            stepOff<kWhere, rigGun>();
            placing = false;
            marker.destroy();
        }, 100 + kWhere, nullptr, {}, false},
        pose<kWhere, [](P& r) { if (now.in.rightGrab) { moveTo(r, now.right.pos); turnAll(r, now.right.rot); } }>("Grab Rig [RG]"),
        pose<kWhere, physics>("Rig Physics [RT]"),
        pose<kWhere, [](P& r) { moveBody(r, kUp * (0.65f + wave(2.25f) * 0.2f)); }>("Floating Rig"),
        pose<kWhere, [](P& r) { if (now.in.rightGrab) move(r, forward(r.body.rot) * (wave(4) * 2)); }>("Draw Line [RG]"),
        pose<kWhere, [](P& r) { if (now.in.rightGrab) move(r, rotate(yaw(spin(229) * kPi / 180), {0, 0, 2})); }>("Draw Circle [RG]"),

        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(spin(600), 0, 0); }>("Spin Head X"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, spin(600), 0); }>("Spin Head Y"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, 0, spin(600)); }>("Spin Head Z"),
        pose<kHead, spazHead>("Spaz Head Rotation"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(random(0, 360), 0, 0); }>("Spaz Head X"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, random(0, 360), 0); }>("Spaz Head Y"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, 0, random(0, 360)); }>("Spaz Head Z"),
        pose<kHead, [](P& r) { moveBody(r, shake(0.1f)); }>("Spaz Head Position"),
        pose<kHead, [](P& r) { if (nowAndThen(memory[kHead])) spazHead(r); }>("Random Spaz Head Rotation"),
        pose<kHead, [](P& r) { if (nowAndThen(memory[kHead])) moveBody(r, shake(0.1f)); }>("Random Spaz Head Position"),
        pose<kHead, [](P& r) { r.head.rot = r.body.rot * euler(160, 90, 0); }>("Decapitate Rig"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, 0, 180); }>("Upside Down Head"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, 180, 0); }>("Backwards Head"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, 90, 0); }>("Sideways Head"),
        pose<kHead, [](P& r) { r.head.rot = r.head.rot * euler(0, 0, 90); }>("Broken Neck"),
        pose<kHead, [](P& r) {
            double beat = std::fmod(now.time, 60 / 159.0);
            r.head.rot = r.head.rot * euler(50 * static_cast<float>(std::exp(-7.6 * beat)), 0, 0);
        }>("Head Bang"),

        pose<kBody, [](P& r) { turnAll(r, euler(90, headYaw(), 0)); }>("Lay Down"),
        pose<kBody, [](P& r) { turnAll(r, euler(-90, headYaw(), 0)); }>("Flat On Back"),
        pose<kBody, [](P& r) { turnAll(r, euler(90, headYaw(), 90)); }>("Sideways"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, headYaw(), 45)); }>("Tilt Left"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, headYaw(), -45)); }>("Tilt Right"),
        pose<kBody, [](P& r) { turnAll(r, euler(45, headYaw(), 0)); }>("Lean Forward"),
        pose<kBody, [](P& r) { turnAll(r, euler(-45, headYaw(), 0)); }>("Lean Back"),
        pose<kBody, [](P& r) { turnAll(r, euler(180, headYaw(), 0)); }>("Butt Head"),
        pose<kBody, [](P& r) { move(r, kUp * -0.3f); turnAll(r, euler(90, headYaw(), 0)); r.head.rot = now.head.rot; }>("Spider Crawl"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, headYaw() + 180, 0)); }>("Backwards Rig"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, headYaw(), 180)); }>("Upside Down Rig Full"),
        pose<kBody, [](P& r) {
            Vec3 center = middle(r);
            Quat to = r.body.rot * euler(0, 0, 180);
            Vec3 offset = rotate(to, rotate(inverse(r.body.rot), r.body.pos - center));
            turnAll(r, to);
            moveTo(r, center + offset);
        }>("Upside Down Rig"),
        pose<kBody, [](P& r) { turnAll(r, euler(-86, headYaw(), 0)); }>("Forwards Rig"),
        pose<kBody, [](P& r) { turnAll(r, euler(87, headYaw(), 0)); }>("Crawling Rig"),
        pose<kBody, [](P& r) { turnAll(r, randomTurn()); }>("Spaz Rig Full"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, spin(280), 0)); }>("Spin Body Y"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, headYaw(), spin(280))); }>("Spin Body Z"),
        pose<kBody, [](P& r) { turnAll(r, euler(spin(280), headYaw(), 0)); }>("Spin Body X"),
        pose<kBody, [](P& r) { turnAll(r, euler(-86, spin(280), 0)); }>("Spin Body Forwards"),
        pose<kBody, [](P& r) { turnAll(r, euler(87, spin(280), 0)); }>("Spin Body Crawling"),
        pose<kBody, [](P& r) { turnAll(r, euler(0, spin(280), 180)); }>("Upside Down Spin Bot"),
        pose<kBody, [](P& r) { turnAll(r, r.body.rot * euler(0, spin(720), 0)); }>("Spin Bot"),
        pose<kBody, [](P& r) { auto& m = memory[kBody]; steer(m); turnAll(r, euler(m.pitch, m.angle, 0)); }>("Control Rig Rotation [Sticks]"),
        pose<kBody, [](P& r) {
            auto& m = memory[kBody];
            if (m.fresh && (now.in.a || now.in.b)) { m.fresh = false; m.start = now.time; m.angle = now.in.a ? -360 : 360; }
            float t = static_cast<float>(now.time - m.start);
            if (m.fresh || t >= 1) { m.fresh = true; return; }
            turnAll(r, r.body.rot * euler(m.angle * t, 0, 0));
        }>("Flip [A / B]"),

        pose<kBody, [](P& r) { turnBody(r, euler(0, spin(180), 0)); }>("Spin Rig Body"),
        pose<kBody, [](P& r) { turnBody(r, randomTurn()); }>("Spaz Rig Body"),
        pose<kBody, [](P& r) { turnBody(r, euler(0, headYaw() + 180, 0)); }>("Reverse Rig Body"),
        pose<kBody, [](P& r) { turnBody(r, euler(0, headYaw(), 180)); }>("Upside Down Body"),
        pose<kBody, [](P& r) { turnBody(r, euler(-86, headYaw(), 0)); }>("Forwards Body"),
        pose<kBody, [](P& r) { turnBody(r, euler(87, headYaw(), 0)); }>("Crawling Body"),
        pose<kBody, [](P& r) { turnBody(r, euler(-180, headYaw(), 0)); }>("Upwards Body"),
        pose<kBody, [](P& r) { turnBody(r, euler(-35 + wave(22) * 20, headYaw() + std::cos(static_cast<float>(std::fmod(now.time * 22, 2 * 3.14159265358979))) * 10, 0)); }>("Bellydance Body"),
        pose<kBody, [](P& r) { turnBody(r, now.head.rot); }>("Static Body Tracking"),
        pose<kBody, [](P& r) { auto& m = memory[kBody]; steer(m); turnBody(r, euler(m.pitch, m.angle, 0)); }>("Control Body Rotation [Sticks]"),
        pose<kBody, [](P& r) {
            auto& m = memory[kBody];
            m.angle = m.fresh ? headYaw() : turnTowards(m.angle, headYaw(), std::min(1.0f, now.dt * 6.5f));
            m.fresh = false;
            turnBody(r, euler(0, m.angle, 0));
        }>("Rec Room Body"),
        pose<kBody, [](P& r) {
            auto& m = memory[kBody];
            float to = headYaw();
            Vec3 ahead = flat(forward(now.head.rot)), reach = flat((now.left.pos + now.right.pos) * 0.5f - now.head.pos);
            bool down = now.left.pos.y < now.head.pos.y && now.right.pos.y < now.head.pos.y;
            if (Vec3 d = ahead * 0.55f + reach * 0.45f; down && dot(d, ahead) > 0) to = std::atan2(d.x, d.z) * 180 / kPi;
            m.angle = m.fresh || !down ? to : turnTowards(m.angle, to, 0.8f);
            m.fresh = false;
            turnBody(r, euler(0, m.angle, 0));
        }>("Semi Full Body"),
        pose<kBody, [](P& r) {
            auto& m = memory[kBody];
            if (!now.in.rightGrab || m.fresh) m.angle = headYaw();
            m.fresh = false;
            turnBody(r, euler(0, m.angle, 0));
        }>("Freeze Body Rotation [RG]"),

        pose<kLimbs, [](P& r) {
            if (!now.in.a) return;
            moveBody(r, shake(0.1f));
            for (auto* p : {&r.left, &r.right}) p->pos = p->pos + shake(0.1f);
        }>("Spaz Rig [A]"),
        pose<kLimbs, [](P& r) {
            if (!now.in.a) return;
            r.torso.kind = Torso::Straight;
            for (auto* p : {&r.left, &r.right}) { p->rot = randomTurn(); p->pos = p->pos + forward(p->rot) * 3; }
        }>("Spaz Rig Hands [A]"),
        pose<kLimbs, [](P& r) { hands(r, at(r, -0.08f, -0.03f, 0), at(r, 0.08f, -0.03f, 0), r.body.rot * euler(0, 180, 180)); }>("Paralyze Rig"),
        pose<kLimbs, [](P& r) {
            move(r, kUp * -0.35f);
            turnAll(r, euler(80, headYaw(), 25));
            hands(r, at(r, -0.35f, -0.3f, 0.1f), at(r, 0.3f, -0.45f, 0.1f), r.body.rot * euler(0, 0, 90));
        }>("Ragdoll Rig"),
        pose<kLimbs, [](P& r) { hands(r, at(r, 0.2f, -0.35f, 0), at(r, -0.2f, -0.35f, 0), r.body.rot); }>("Chicken Rig"),
        pose<kLimbs, [](P& r) {
            hands(r, at(r, -0.08f, -0.03f, 0), at(r, 0.08f, -0.03f, 0), r.body.rot * euler(0, 180, 180));
            r.head.rot = r.body.rot * euler(160, 90, 0);
        }>("Amputate Rig"),
        pose<kLimbs, [](P& r) {
            if (!now.in.a) return;
            move(r, right(r.body.rot) * (wave(4) * 0.3f) + kUp * std::fabs(wave(4) * 0.2f));
            upright(r);
            hands(r, at(r, -0.4f, 0.3f + wave(4) * 0.2f, 0.2f), at(r, 0.4f, 0.3f - wave(4) * 0.2f, 0.2f), r.body.rot);
        }>("Auto Dance [A]"),
        pose<kLimbs, [](P& r) {
            auto& m = memory[kLimbs];
            if (!hold(m, now.in.a, r)) return;
            r = m.from;
            m.pos = m.pos + forward(r.body.rot) * (5 * now.dt);
            moveTo(r, m.pos);
            upright(r);
            float swing = 0.5f * wave(8), down = -std::sqrt(std::max(0.0f, 0.25f - swing * swing));
            hands(r, at(r, -0.33f, down, swing), at(r, 0.33f, down, swing), r.body.rot);
        }>("Auto Griddy [A]"),
        pose<kLimbs, [](P& r) { if (now.in.a) { upright(r); arms(r); } }>("T Pose [A]"),
        pose<kLimbs, [](P& r) {
            auto& m = memory[kLimbs];
            if (hold(m, now.in.a, r)) spinning(r, m, m.from.body.pos + kUp * (3.6f * static_cast<float>(now.time - m.start)));
        }>("Helicopter [A]"),
        pose<kLimbs, [](P& r) { auto& m = memory[kLimbs]; if (hold(m, now.in.a, r)) spinning(r, m, r.body.pos); }>("Beyblade [A]"),
        pose<kLimbs, [](P& r) { auto& m = memory[kLimbs]; if (hold(m, now.in.a, r)) spinning(r, m, m.from.body.pos); }>("Still Beyblade [A]"),
        pose<kLimbs, [](P& r) {
            if (!now.in.a) return;
            float a = spin(860) * kPi / 180;
            upright(r);
            hands(r, at(r, std::sin(a) * 2, std::cos(a) * 2, 0), at(r, -std::sin(a) * 2, -std::cos(a) * 2, 0), r.body.rot);
        }>("Fan [A]"),
        pose<kLimbs, ghostly>("Ghost Animations"),
        pose<kLimbs, [](P& r) {
            float swing = now.in.a ? wave(8) : 0;
            upright(r);
            hands(r, at(r, -0.25f, -1.15f, swing), at(r, 0.25f, -1.15f, -swing), r.body.rot);
            if (now.in.b) r.right = {at(r, 0.25f, -0.15f, 0) + pointing(now.right) * 1.4f, now.right.rot * r.rightTwist};
        }>("Minecraft Animations [A / B]"),

        pose<kShow, [](P& r) {
            auto& m = memory[kShow];
            if (m.fresh || now.time - m.start > 0.5) { m.fresh = false; m.start = now.time; m.from = frozen(r); }
            r = m.from;
        }>("Laggy Rig"),
        pose<kShow, [](P& r) { if (swapped()) move(r, kGone); }>("Flash Rig"),
        pose<kShow, [](P& r) { move(r, right(r.body.rot) * (swapped() ? 0.5f : -0.5f)); game::rigTeleported(); }>("Double Rig"),
        pose<kShow, [](P& r) { if (swapped()) move(r, rotate(yaw(spin(172) * kPi / 180), {0, 1, 1})); game::rigTeleported(); }>("Double Orbit Rig"),
        pose<kShow, [](P& r) {
            auto& m = memory[kShow];
            if (m.fresh || updateNow) m.from = frozen(r);
            m.fresh = updateNow = false;
            r = m.from;
        }>("Update Rig [A]", [](Frame& f) { if (f.pressed(&game::Input::a)) updateNow = true; }),
        pose<kShow, [](P& r) {
            auto& m = memory[kShow];
            if (m.fresh) m.from = frozen(r);
            m.fresh = false;
            P held = m.from;
            turnAll(held, r.body.rot);
            moveTo(held, r.body.pos);
            r = held;
        }>("Freeze Rig Limbs"),
        pose<kShow, [](P& r) {
            auto& m = memory[kShow];
            if (m.fresh) m.from = frozen(r);
            m.fresh = false;
            r.body = m.from.body;
            r.torso = m.from.torso;
        }>("Freeze Rig Body"),
        pose<kShow, [](P& r) {
            auto& m = memory[kShow];
            if (m.fresh) m.from = frozen(r);
            m.fresh = false;
            moveTo(r, m.from.body.pos);
        }>("Freeze Rig"),
    }};
}

void rigInput(Frame const& f) { now = f; }

void restoreRig() {
    if (posed) game::setRig(real);
    posed = false;
}

void poseRig() {
    static Vec3 shownAt;
    static bool was = false;
    bool any = ghost || hidden || std::any_of(steps.begin(), steps.end(), [](Step s) { return s; });
    if (!any && !was) return;
    auto found = game::rig();
    if (!found) return;
    real = *found;
    frame++;
    if (!was) tracked = game::torso();
    RigPose r = real;
    for (Step s : steps) if (s) s(r);
    if (ghost) {
        if (ghostFresh) ghostPose = frozen(r);
        ghostFresh = false;
        r = ghostPose;
    }
    if (hidden) move(r, kGone);
    if (any) {
        game::setRig(r);
        shown = r;
        posed = true;
    }
    if (!was) shownAt = real.body.pos;
    if (length(r.body.pos - shownAt) > 3) game::rigTeleported();
    shownAt = r.body.pos;
    was = any;
}

bool bendRig() {
    if (!posed) return false;
    game::setRig(real);
    game::trackTorso();
    tracked = game::torso();
    game::setRig(shown);
    game::setTorso(shown.torso);
    return true;
}
