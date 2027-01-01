#include "effects.hpp"

using namespace props;

namespace {
constexpr Vec3 kUp{0, 1, 0};
float seconds() { return static_cast<float>(clock_); }
Vec3 around(float angle, float radius, float y) { return {std::cos(angle) * radius, y, std::sin(angle) * radius}; }
Vec3 torso(Body const& b) { return b.head.pos - kUp * 0.35f; }
}

void Effects::trail(bool left, Body const& b, bool rainbows) {
    if (!ready_[left ? LeftTrail : RightTrail](0.04)) return;
    auto o = ball(0.035f, rainbows ? rainbow(seconds() * 0.4f) : kColors[left ? 1 : 0]);
    o.setPose({left ? b.left.pos : b.right.pos, kNoTurn});
    trails_.add(std::move(o));
}

void Effects::tick(Kind k, Body const& f, bool rainbowTrails) {
    switch (k) {
        case LeftTrail: return trail(true, f, rainbowTrails);
        case RightTrail: return trail(false, f, rainbowTrails);
        case Breadcrumbs: {
            if (!ready_[k](0.5)) return;
            auto o = ball(0.08f, rainbow(seconds() * 0.1f));
            o.setPose({f.head.pos - kUp * 0.8f, kNoTurn});
            crumbs_.add(std::move(o));
            return;
        }
        case Halo:
            halo_.ensure([](size_t) { return ball(0.04f, {1, 0.85f, 0.3f}); });
            for (size_t i = 0; i < 12; i++) halo_.items[i].setPose({f.head.pos + around(seconds() + static_cast<float>(i) * kPi / 6, 0.18f, 0.28f), kNoTurn});
            return;
        case Crown:
            crown_.ensure([](size_t) { return cube({0.03f, 0.1f, 0.03f}, {1, 0.8f, 0.1f}); });
            for (size_t i = 0; i < 5; i++) crown_.items[i].setPose(f.head * Pose{around(static_cast<float>(i) * 2 * kPi / 5, 0.11f, 0.2f), kNoTurn});
            return;
        case OrbitingBalls:
            orbit_.ensure([](size_t i) { return ball(0.1f, kColors[i]); });
            for (size_t i = 0; i < 4; i++) orbit_.items[i].setPose({torso(f) + around(seconds() * 2 + static_cast<float>(i) * kPi / 2, 0.7f, std::sin(seconds() * 3 + static_cast<float>(i)) * 0.2f), kNoTurn});
            return;
        case BodyRing:
            ring_.ensure([](size_t) { return cube({0.05f, 0.05f, 0.05f}, {1, 1, 1}); });
            for (size_t i = 0; i < 12; i++) {
                float n = static_cast<float>(i);
                ring_.items[i].setPose({torso(f) + around(n * kPi / 6 - seconds(), 0.5f, std::sin(seconds() * 1.5f) * 0.4f), yaw(seconds() * 3)});
                ring_.items[i].setColor(rainbow(n / 12 + seconds() * 0.3f));
            }
            return;
        case HandCubes:
            cubes_.ensure([](size_t i) { return cube({0.07f, 0.07f, 0.07f}, kColors[i]); });
            for (size_t i = 0; i < 2; i++) cubes_.items[i].setPose({(i ? f.left : f.right).pos + kUp * 0.15f, yaw(seconds() * 3)});
            return;
        case Wings: {
            wings_.ensure([](size_t) { return cube({0.28f, 0.03f, 0.1f}, {1, 1, 1}); });
            Pose back{torso(f), yaw(yawOf(f.head.rot))};
            for (size_t i = 0; i < 8; i++) {
                float side = i < 4 ? 1.0f : -1.0f, n = static_cast<float>(i % 4), a = side * (0.5f + 0.35f * std::sin(seconds() * 4));
                Quat r{0, 0, std::sin(a / 2), std::cos(a / 2)};
                wings_.items[i].setPose(back * Pose{Vec3{0, 0, -0.18f - n * 0.05f} + rotate(r, {side * (0.2f + n * 0.17f), 0, 0}), r});
            }
            return;
        }
        case Tail: {
            tail_.ensure([](size_t i) { return ball(0.09f - static_cast<float>(i) * 0.01f, {0.45f, 0.3f, 0.2f}); });
            Pose back{f.head.pos - kUp * 0.6f, yaw(yawOf(f.head.rot))};
            for (size_t i = 0; i < 6; i++) { float n = static_cast<float>(i); tail_.items[i].setPose(back * Pose{{std::sin(seconds() * 3 - n * 0.5f) * 0.03f * n, n * n * 0.01f, -0.2f - n * 0.08f}, kNoTurn}); }
            return;
        }
        case Fireflies:
            flies_.ensure([](size_t) { return ball(0.025f, {1, 1, 0.4f}); });
            for (size_t i = 0; i < 8; i++) {
                float n = static_cast<float>(i) * 1.7f, t = seconds();
                flies_.items[i].setPose({f.head.pos + Vec3{std::sin(t * 0.7f + n) * 1.3f, std::sin(t * 1.1f + n * 2) * 0.6f, std::cos(t * 0.9f + n * 3) * 1.3f}, kNoTurn});
            }
            return;
        case SparkleHands: {
            if (!ready_[k](0.03)) return;
            float a = static_cast<float>(spark_++) * 2.4f;
            auto o = ball(0.015f, rainbow(a));
            o.setPose({(spark_ & 1 ? f.left : f.right).pos + around(a, 0.09f, std::sin(a * 1.7f) * 0.09f), kNoTurn});
            sparks_.add(std::move(o));
            return;
        }
        case LaserPointers:
            lasers_.ensure([](size_t) { return cube({0.006f, 20, 0.006f}, {1, 0.1f, 0.1f}); });
            for (size_t i = 0; i < 2; i++) lasers_.items[i].setPose((i ? f.left : f.right) * Pose{{0, -10, 0}, kNoTurn});
            return;
        case DiscoFloor: {
            if (!ready_[k](0.15)) return;
            Vec3 at = f.head.pos - kUp * 1.05f;
            auto o = cube({0.45f, 0.02f, 0.45f}, rainbow(seconds()));
            o.setPose({{std::round(at.x * 2) / 2, at.y, std::round(at.z * 2) / 2}, kNoTurn});
            floors_.add(std::move(o));
            return;
        }
        case kCount: return;
    }
}

void Effects::stop(Kind k) {
    switch (k) {
        case Breadcrumbs: return crumbs_.clear();
        case Halo: return halo_.clear();
        case Crown: return crown_.clear();
        case OrbitingBalls: return orbit_.clear();
        case BodyRing: return ring_.clear();
        case HandCubes: return cubes_.clear();
        case Wings: return wings_.clear();
        case Tail: return tail_.clear();
        case Fireflies: return flies_.clear();
        case SparkleHands: return sparks_.clear();
        case LaserPointers: return lasers_.clear();
        case DiscoFloor: return floors_.clear();
        case LeftTrail: case RightTrail: case kCount: return;
    }
}
void Effects::expire() { for (auto* p : {&trails_, &crumbs_, &sparks_, &floors_}) p->expire(); }
void Effects::clear() {
    for (int k = 0; k < kCount; k++) stop(static_cast<Kind>(k));
    trails_.clear();
}
