#include "bot.hpp"

#include <chrono>
#include <memory>
#include <utility>

#include "bot_link.hpp"
#include "legs.hpp"

namespace bot {
namespace {
using botlink::Mode;
using In = game::Input;
using game::Need;

std::string pairing;
std::unique_ptr<botlink::Link> link;
Mode mode = Mode::Stop;
bool asked = false, inRoom = false;
double time_ = 0, comeUntil = -1;

Legs legs;
std::optional<BotPose> human;
Vec3 lastHead;
float eyes = 0.1f;

bool ready() {
    auto s = link ? link->state(time_) : botlink::kNone;
    return inRoom ? s == botlink::kReady && link->report().room == game::roomName() : s == botlink::kNoRoom;
}
void letGo() {
    if (!human) return;
    human.reset();
    legs.reset();
    game::showPlayer(-1, std::nullopt);
}
template <Mode M> void begin() { mode = M; }
template <Mode M> void end() { if (mode == M) mode = Mode::Stop; }

void carry(Frame& f, float height, float speed) {
    static bool jumping = false;
    if (!ready()) { jumping = false; return; }
    auto floor = game::raycast(f.head.pos, {0, -1, 0}, 60);
    float above = floor ? f.head.pos.y - floor->y - height : 1e9f;
    if (f.pressed(&In::a) && std::fabs(above) < 0.25f) { jumping = true; f.vel.y = 5.5f; }
    else if (jumping && (f.vel.y > 0 || above > 0.05f)) {}
    else if (above < 1.5f) { jumping = false; f.vel.y = std::fmin(6.0f, std::fmax(-8.0f, -above * 10)); }
    Vec2 s = f.in.leftStick;
    Vec3 way = flat(forward(f.head.rot)) * s.y + flat(right(f.head.rot)) * s.x;
    if (float n = length(way); n > 1) way = way * (1 / n);
    else if (n < 0.15f) way = {};
    float t = std::fmin(1.0f, 6 * f.dt);
    f.vel.x += (way.x * speed - f.vel.x) * t, f.vel.z += (way.z * speed - f.vel.z) * t;
}
void ride(Frame& f) { carry(f, 1.04f, 4); }
void walkAsHuman(Frame& f) { carry(f, legs.height(length(Vec3{f.vel.x, 0, f.vel.z})) + eyes, 3); }

constexpr int kModes = 1000;
template <Mode M> Mod move(char const* name, Need need = Need::None, void (*tick)(Frame&) = nullptr) {
    return {name, Mod::Toggle, need, tick, begin<M>, end<M>, kModes, nullptr, {}, false};
}
Mod action(char const* name, void (*run)(Frame&)) { return {name, Mod::Action, Need::None, run, nullptr, nullptr, 0, nullptr, {}, false}; }
}

std::string const& code() { return pairing; }
bool wantsCode() { return std::exchange(asked, false); }

bool setCode(std::string const& c) {
    if (!c.empty() && !botlink::isCode(c)) return false;
    link.reset();
    pairing = c;
    if (!c.empty()) link = std::make_unique<botlink::Link>(c);
    return true;
}

char const* status() {
    if (!link) return "Type the code first";
    if (link->failed()) return "No network";
    switch (link->state(time_)) {
        case botlink::kReady: return ready() ? "Connected" : "In another lobby";
        case botlink::kNoRoom: return inRoom ? "Not in a lobby" : "Connected";
        case botlink::kLocked: return "In a locked lobby";
        default: return "Looking for it";
    }
}

void pause() {
    letGo();
    if (link) link->close();
}

void posed(float dt) {
    auto you = mode == Mode::Human && ready() ? game::rig() : std::nullopt;
    if (!you) return letGo();
    eyes += (std::fmin(0.35f, std::fmax(0.0f, lastHead.y - you->body.pos.y)) - eyes) * 0.05f;
    human = legs.update(you->body, game::torsoTurn(), dt, [](Vec3 from, float deepest) -> std::optional<float> {
        auto hit = game::raycast(from, {0, -1, 0}, deepest);
        return hit ? std::optional(hit->y) : std::nullopt;
    });
    if (inRoom) game::showPlayer(link->report().actor, game::RigPose{human->body, human->head, human->left, human->right, {}, {}, {}});
}

void tick(Frame& f) {
    time_ = f.time;
    lastHead = f.head.pos;
    if (!link) return;
    auto lobby = game::lobbyInfo();
    inRoom = lobby.inRoom.value_or(false);
    botlink::Control c;
    c.mode = mode == Mode::Human && !human ? Mode::Stop : mode;
    c.stick = f.in.leftStick;
    if (f.in.a && !menuOpen) c.buttons |= botlink::kJump;
    if (f.time < comeUntil && inRoom) c.buttons |= botlink::kCome, c.room = game::roomName();
    c.body = {f.head.pos, yaw(yawOf(f.head.rot))}, c.left = f.left, c.right = f.right;
    if (auto rig = game::has(Need::Rig) ? game::rig() : std::nullopt) c.body = {rig->body.pos, rig->body.rot * game::torsoTurn()}, c.left = rig->left, c.right = rig->right;
    c.head = {f.head.pos, f.head.rot};
    if (human) {
        auto p = legs.ahead(*human, std::fmin(0.15f, link->delay() + 0.015f));
        c.body = p.body, c.head = p.head, c.left = p.left, c.right = p.right;
    }
    double clock = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    link->update(f.time, clock, c);
}

Category category() {
    Mod state = action("Bot Status", [](Frame&) { if (!pairing.empty()) setCode(std::string(pairing)); else asked = true; });
    state.note = status;
    return {"Bot", {
        state,
        action("Type Bot Code", [](Frame&) { asked = true; }),
        action("Stop Bot", [](Frame& f) {
            for (auto& c : categories())
                for (auto& m : c.mods)
                    if (m.group == kModes && m.enabled) return press(m, f);
        }),
        action("Call Bot", [](Frame& f) { comeUntil = f.time + 1; }),
        move<Mode::Human>("Gorilla Human [LS + A]", Need::Rig, walkAsHuman),
        move<Mode::Ride>("Ride Bot [LS + A]", Need::Raycast, ride),
        move<Mode::Drive>("Drive Bot [LS + A]"),
        move<Mode::Follow>("Follow Me"),
        move<Mode::Copy>("Copy Me"),
        move<Mode::Mirror>("Mirror Me"),
        move<Mode::Dance>("Bot Dance"),
        move<Mode::Record>("Record Bot Race"),
        move<Mode::Race>("Bot Race"),
        action("Forget Bot Code", [](Frame&) { setCode(""); }),
    }};
}
}
