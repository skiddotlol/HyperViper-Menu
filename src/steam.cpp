#include "steam.hpp"

namespace steam {
Desktop desktop;
bool typing = false, overMenu = false;

void addKeys(game::Input& in) {
    uint32_t k = desktop.keys;
    if (overMenu) k &= ~(kRightGrab | kRightTrigger);
    if (typing) k &= kRightGrab | kRightTrigger;
    in.leftGrab |= (k & kLeftGrab) != 0, in.rightGrab |= (k & kRightGrab) != 0;
    in.x |= (k & kX) != 0, in.a |= (k & kA) != 0, in.b |= (k & kB) != 0;
    if (k & kLeftTrigger) in.leftTrigger = 1;
    if (k & kRightTrigger) in.rightTrigger = 1;
    if (!typing && (desktop.moveX != 0 || desktop.moveY != 0)) in.leftStick = {desktop.moveX, desktop.moveY};
}
void aim(Pose& hand) {
    if (!desktop.flat || length(desktop.look) < 0.5f) return;
    Vec3 to = game::raycast(desktop.eye, desktop.look, 200).value_or(desktop.eye + desktop.look * 200.0f);
    constexpr float kHalf = 0.70710678f;
    if (length(to - hand.pos) > 0.05f) hand.rot = lookAlong(to - hand.pos) * Quat{-kHalf, 0, 0, kHalf};
}
void keyboardFly(Vec3& velocity, Pose const& head, float speed) {
    if (typing) { velocity = {}; return; }
    float up = static_cast<float>((desktop.keys & kUpKey) != 0) - static_cast<float>((desktop.keys & kDownKey) != 0);
    Vec3 way = forward(head.rot) * desktop.moveY + rotate(head.rot, {1, 0, 0}) * desktop.moveX + Vec3{0, up, 0};
    if (float l = length(way); l > 1) way = way * (1 / l);
    velocity = way * (speed * (desktop.keys & kFast ? 2.0f : 1.0f));
}
}
