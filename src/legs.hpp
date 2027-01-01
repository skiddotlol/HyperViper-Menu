#pragma once
#include <algorithm>
#include <array>
#include <optional>

#include "math.hpp"

struct BotPose { Pose body, head, left, right; };

class Legs {
public:
    static constexpr float kHeight = 1.36f;
    static constexpr float kHip = 0.425f;
    static constexpr float kReach = 0.787f;
    static constexpr float kWrist = 0.185f;
    static constexpr float kApart = 0.15f, kShoulder = 0.026f;
    static constexpr float kMostTwist = 0.8f, kMostLean = 75;

    void reset() { started_ = false, low_ = 0; }
    Vec3 speed() const { return speed_; }
    float height(float speed) const { return kHeight - std::min(0.08f, speed * 0.03f) - low_; }

    template <class Floor> BotPose update(Pose const& neck, Quat torso, float dt, Floor&& floor) {
        Quat back = neck.rot * torso;
        float twist = twistOf(back);
        Quat lean = back * yaw(-twist);
        if (float a = angleBetween(lean, {}); a > kMostLean) lean = mix({}, lean, kMostLean / a);
        Vec3 waist = neck.pos + rotate(lean, {0, -kHip, 0});
        low_ = std::max(0.0f, kHip - (neck.pos.y - waist.y));

        Vec3 moved = waist - before_;
        bool fresh = !started_ || length(moved) > 1.5f;
        if (fresh) speed_ = {}, front_ = twist, turning_ = false;
        else if (dt > 0) speed_ = speed_ + (moved * (1 / dt) - speed_) * std::min(1.0f, 12 * dt);
        before_ = waist;
        Vec3 along{speed_.x, 0, speed_.z};
        float fast = length(along);

        float off = std::remainder(twist - front_, 2 * kPi);
        if (std::fabs(off) > kMostTwist || (fast > 0.5f && std::fabs(off) > 0.1f)) turning_ = true;
        if (turning_) front_ += off * std::min(1.0f, 7 * dt), turning_ = std::fabs(off) > 0.02f;
        off = std::remainder(twist - front_, 2 * kPi);
        float hips = front_ + off * std::min(1.0f, 0.25f + 0.35f * std::fabs(off) / kMostTwist);
        Quat face = yaw(front_), pelvis = mix({}, lean, 0.8f) * yaw(hips);
        low_ += 0.13f * std::fabs(right(pelvis).y);
        if (fresh) {
            for (int i : {0, 1}) feet_[idx(i)] = {place(waist, face, i, floor), face, {}, face, -1};
            started_ = true, next_ = 0;
        }

        float down = kReach;
        for (int i : {0, 1}) {
            float d = waist.y + kShoulder - place(waist, face, i, floor).y;
            if (d > 0) down = std::min(down, d);
        }
        float room = std::max(0.08f, std::sqrt(kReach * kReach - down * down) - 0.05f);
        float beat = std::clamp(2 * room / std::max(fast, 0.01f) - dt, 0.12f, 0.36f);
        bool swinging = feet_[0].swing >= 0 || feet_[1].swing >= 0;
        for (int i : {0, 1}) {
            auto& f = feet_[idx(i)];
            Vec3 rest = place(waist, face, i, floor);
            bool air = rest.y < waist.y - (kHeight - kHip) - 0.25f;
            if (air) {
                Vec3 hang = rest;
                hang.y = waist.y + kShoulder - kReach + 0.03f;
                float t = std::min(1.0f, 14 * dt);
                f.at = f.at + moved + (hang - f.at - moved) * t, f.turn = mix(f.turn, face, t), f.swing = -1, f.hanging = true;
                continue;
            }
            if (f.hanging) f.hanging = false, f.at = rest, f.turn = face;
            if (f.swing < 0) {
                Vec3 off = rest - f.at;
                off.y = 0;
                bool step = (fast > 0.2f && length(off) > 0.03f) || length(off) > 0.08f || angleBetween(f.turn, face) > 25;
                if (step && !swinging && (i == next_ || (fast <= 0.2f && length(off) > 0.08f))) f.from = f.at, f.fromTurn = f.turn, f.swing = 0, swinging = true, next_ = 1 - i;
                else if (std::fabs(rest.y - f.at.y) < 0.3f && length(off) < 0.05f) f.at.y = rest.y;
            }
            if (f.swing < 0) continue;
            float part = dt / beat;
            if (auto const& other = feet_[idx(1 - i)]; other.swing < 0 && !other.hanging && fast > 0.2f) {
                float behind = dot(place(waist, face, 1 - i, floor) - other.at, along) / fast;
                part = std::max(part, (1 - f.swing) * dt / std::max(dt, (room - behind) / fast));
            }
            f.swing = std::min(1.0f, f.swing + part);
            Vec3 to = place(waist + along * (beat * (1 - f.swing) + beat / 2), face, i, floor);
            if (to.y < rest.y - 0.4f || to.y > rest.y + 0.5f) to.y = rest.y;
            float s = f.swing * f.swing * (3 - 2 * f.swing);
            f.at = f.from + (to - f.from) * s, f.turn = mix(f.fromTurn, face, s);
            if (f.swing >= 1) f.swing = -1, f.at = to;
        }

        BotPose out;
        out.body = {waist + rotate(pelvis, {0, 0, 0.01f}), pelvis * euler(-6, 0, 0) * Quat{0, 0, 1, 0}};
        out.head = {out.body.pos, back * Quat{0, 1, 0, 0}};
        for (int i : {0, 1}) {
            auto const& f = feet_[idx(i)];
            float up = f.swing >= 0 ? std::sin(f.swing * kPi) : 0;
            Pose foot{f.at + Vec3{0, up * std::min(0.13f, 0.05f + fast * 0.04f), 0}, f.turn * euler(45 + up * 20 + (f.hanging ? 20 : 0), 0, 0) * (i ? kRightFoot : kLeftFoot)};
            Vec3 hip = waist + rotate(pelvis, {side(i) * 0.13f, kShoulder, 0}), leg = foot.pos - hip;
            if (float n = length(leg); n > kReach) foot.pos = hip + leg * (kReach / n);
            (i ? out.right : out.left) = foot;
        }
        return out;
    }
    BotPose ahead(BotPose p, float seconds) const {
        Vec3 by = speed_ * seconds;
        if (length(by) > 0.6f) by = by * (0.6f / length(by));
        p.body.pos = p.body.pos + by, p.head.pos = p.head.pos + by;
        if (feet_[0].swing >= 0 || feet_[0].hanging) p.left.pos = p.left.pos + by;
        if (feet_[1].swing >= 0 || feet_[1].hanging) p.right.pos = p.right.pos + by;
        return p;
    }

    static constexpr Quat kLeftFoot{0.5f, 0.5f, 0.5f, 0.5f}, kRightFoot{0.5f, -0.5f, -0.5f, 0.5f};

private:
    struct Foot { Vec3 at; Quat turn; Vec3 from; Quat fromTurn; float swing = -1; bool hanging = false; };
    static size_t idx(int i) { return static_cast<size_t>(i); }
    static float side(int i) { return i ? -1.0f : 1.0f; }
    template <class Floor> static Vec3 place(Vec3 waist, Quat face, int i, Floor&& floor) {
        Vec3 p = waist + rotate(face, {side(i) * kApart, 0, 0});
        std::optional<float> ground = floor(p, 1.8f);
        p.y = ground ? *ground + kWrist : waist.y - 100;
        return p;
    }
    std::array<Foot, 2> feet_;
    Vec3 before_, speed_;
    bool started_ = false;
    int next_ = 0;
    float front_ = 0, low_ = 0;
    bool turning_ = false;
};
