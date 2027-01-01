#pragma once
#include <array>
#include <optional>

#include "effects.hpp"
#include "mods.hpp"

Category visualCategory();

struct Visuals {
    enum Kind { Weight, Workout, NoLimbs, Watch, Velocity, Voice, Pointers, kCount };
    static constexpr std::array<char const*, kCount> kNames{"Weight Monkey", "Workout Monkey", "No Limb Mode", "Info Watch", "Velocity Label", "Audio Visualizer", "Show Pointers"};
    static constexpr unsigned kRainbowTrails = 1u << 31;
    unsigned on = 0;
    int theme = 0;
    int reps = 0, held = -1;
    Vec3 bell;
    float shape = 0;
    int fps = 72;
    bool has(int k) const { return on >> k & 1; }
};
void menuWatch(Frame const* f);
std::optional<Pose> watchFace(Pose const& leftHand);

Visuals yourVisuals();
void showVisuals(int who, Visuals const& v, Body const& body, Vec3 yourHead, float dt, double now);
void forgetVisuals(int who);
