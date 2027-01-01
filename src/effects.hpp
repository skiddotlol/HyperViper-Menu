#pragma once
#include "props.hpp"

using game::Body;

class Effects {
public:
    enum Kind { LeftTrail, RightTrail, Breadcrumbs, Halo, Crown, OrbitingBalls, BodyRing, HandCubes, Wings, Tail, Fireflies, SparkleHands, LaserPointers, DiscoFloor, kCount };
    static constexpr std::array<char const*, kCount> kNames{"Left Hand Trail", "Right Hand Trail", "Breadcrumbs", "Halo", "Crown", "Orbiting Balls", "Body Ring",
        "Hand Cubes", "Wings", "Tail", "Fireflies", "Sparkle Hands", "Laser Pointers", "Disco Floor"};

    void tick(Kind k, Body const& b, bool rainbowTrails);
    void stop(Kind k);
    void expire();
    void clear();

private:
    void trail(bool left, Body const& b, bool rainbows);
    props::Pool trails_{90, 1.5}, crumbs_{60, 30}, sparks_{40, 0.4}, floors_{36, 1.2};
    props::Props<12> halo_, ring_;
    props::Props<4> orbit_;
    props::Props<5> crown_;
    props::Props<2> cubes_, lasers_;
    props::Props<8> wings_, flies_;
    props::Props<6> tail_;
    std::array<props::Every, kCount> ready_;
    int spark_ = 0;
};
