#pragma once
#include <cmath>

struct Vec2 { float x = 0, y = 0; };
struct Vec3 { float x = 0, y = 0, z = 0; };
struct Quat { float x = 0, y = 0, z = 0, w = 1; };
struct Color { float r = 1, g = 1, b = 1, a = 1; };

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 rotate(Quat q, Vec3 v) {
    Vec3 u{q.x, q.y, q.z};
    Vec3 t = cross(u, v) * 2.0f;
    return v + t * q.w + cross(u, t);
}
inline Quat inverse(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Quat operator*(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

struct Pose { Vec3 pos; Quat rot; };
inline Pose operator*(Pose parent, Pose local) {
    return {parent.pos + rotate(parent.rot, local.pos), parent.rot * local.rot};
}

inline constexpr float kPi = 3.14159265f;
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalized(Vec3 a) { float n = length(a); return n > 1e-5f ? a * (1 / n) : Vec3{}; }
inline Vec3 flat(Vec3 a) { return normalized({a.x, 0, a.z}); }
inline Vec3 forward(Quat q) { return rotate(q, {0, 0, 1}); }
inline Vec3 right(Quat q) { return rotate(q, {1, 0, 0}); }
inline Quat yaw(float radians) { return {0, std::sin(radians / 2), 0, std::cos(radians / 2)}; }
inline float yawOf(Quat q) { Vec3 f = forward(q); return std::atan2(f.x, f.z); }
inline float twistOf(Quat q) { return std::remainder(2 * std::atan2(q.y, q.w), 2 * kPi); }
inline Quat lookAlong(Vec3 d) {
    d = normalized(d);
    float pitch = -std::asin(std::fmin(1.0f, std::fmax(-1.0f, d.y)));
    return yaw(std::atan2(d.x, d.z)) * Quat{std::sin(pitch / 2), 0, 0, std::cos(pitch / 2)};
}
inline Quat euler(float x, float y, float z) {
    float h = kPi / 360;
    return yaw(y * 2 * h) * Quat{std::sin(x * h), 0, 0, std::cos(x * h)} * Quat{0, 0, std::sin(z * h), std::cos(z * h)};
}
inline float dot(Quat a, Quat b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline float angleBetween(Quat a, Quat b) { return std::acos(std::fmin(1.0f, std::fabs(dot(a, b)))) * 360 / kPi; }
inline Quat mix(Quat a, Quat b, float t) {
    float s = dot(a, b) < 0 ? -t : t, k = 1 - t;
    Quat q{a.x * k + b.x * s, a.y * k + b.y * s, a.z * k + b.z * s, a.w * k + b.w * s};
    float n = 1 / std::sqrt(dot(q, q));
    return {q.x * n, q.y * n, q.z * n, q.w * n};
}
inline Color lerp(Color a, Color b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1};
}
inline Color rainbow(float t) {
    auto c = [t](float shift) { return 0.5f + 0.5f * std::cos(2 * kPi * (t + shift)); };
    return {c(0), c(-1 / 3.0f), c(-2 / 3.0f), 1};
}
