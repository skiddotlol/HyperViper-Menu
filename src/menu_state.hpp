#pragma once
#include <algorithm>
#include <array>

#include "math.hpp"

namespace menu {

struct Box { Vec3 pos, size; };
struct Label { Vec3 pos; Vec2 size; };

inline constexpr int kRows = 8;
enum Button { kFirstRow = 0, kPrevious = kRows, kNext, kLeave, kBack, kSearch, kButtonCount };

inline constexpr Box kPanel{{0.05f, 0, 0}, {0.01f, 0.30f, 0.3825f}};
inline constexpr Label kTitle{{0.06f, 0, 0.1675f}, {0.27f, 0.034f}};
inline constexpr Label kStatus{{0.06f, 0, 0.137f}, {0.27f, 0.018f}};
inline constexpr Label kFooter{{0.06f, 0, -0.1838f}, {0.28f, 0.011f}};

inline constexpr Box box(int b) {
    if (b == kPrevious) return {{0.056f, 0.195f, 0}, {0.009f, 0.06f, 0.344f}};
    if (b == kNext) return {{0.056f, -0.195f, 0}, {0.009f, 0.06f, 0.344f}};
    if (b == kLeave) return {{0.056f, 0, 0.2218f}, {0.009f, 0.27f, 0.0306f}};
    if (b == kSearch) return {{0.056f, -0.195f, -0.2218f}, {0.009f, 0.0306f, 0.0306f}};
    if (b == kBack) return {{0.056f, 0, -0.2218f}, {0.009f, 0.27f, 0.0306f}};
    return {{0.056f, 0, 0.1071f - 0.03825f * static_cast<float>(b)}, {0.009f, 0.27f, 0.0306f}};
}
inline constexpr Label label(int b) {
    Box at = box(b);
    bool arrow = b == kPrevious || b == kNext;
    return {{0.064f, at.pos.y, at.pos.z}, arrow ? Vec2{0.05f, 0.05f} : Vec2{b < kRows ? 0.215f : 0.235f, 0.021f}};
}

inline constexpr float kPanelRadius = 0.026f;
inline constexpr Box kOutline{{0.0485f, 0, 0}, {0.01f, 0.312f, 0.3945f}};
inline constexpr Box kLine{{0.0555f, 0, 0.1262f}, {0.002f, 0.2f, 0.0016f}};
inline constexpr Box kAbout{{0.056f, 0, -0.00765f}, {0.009f, 0.27f, 0.2601f}};
inline constexpr float kAboutLine = 0.0172f, kAboutWidth = 0.25f;
inline constexpr int kAboutLines = 14;
inline constexpr float kDotSize = 0.011f;
inline constexpr Vec3 lamp(int row) { return {0.0606f, -0.1195f, box(row).pos.z}; }

inline constexpr float kHalf = 0.70710678f;
inline const Quat kTextRot = Quat{0, kHalf, 0, kHalf} * Quat{1, 0, 0, 0} * Quat{0, 0, kHalf, kHalf};
inline constexpr Vec3 kFingertip{0, -0.1f, 0};
inline constexpr float kTouchDepth = 0.015f;
inline constexpr double kCooldown = 0.2;
inline constexpr std::array<float, 3> kScales{0.8f, 1.0f, 1.3f};

struct Key { char id; float y, z, width; };
inline constexpr char kErase = '\b', kEnter = '\n', kClear = '\x7f', kClose = '\x1b';
inline constexpr float kKeyHeight = 0.033f, kKeyStep = 0.037f;
inline constexpr Box kKeyPanel{{0.05f, 0, 0}, {0.01f, 0.4f, 0.208f}};
inline constexpr std::array<Key, 41> kKeys = [] {
    std::array<Key, 41> keys{};
    size_t n = 0;
    float z = 2 * kKeyStep;
    for (char const* row : {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"}) {
        int count = 0;
        while (row[count]) count++;
        for (int i = 0; i < count; i++)
            keys[n++] = {row[i], (static_cast<float>(count - 1) / 2 - static_cast<float>(i)) * kKeyStep, z, kKeyHeight};
        z -= kKeyStep;
    }
    keys[n++] = {kClear, 0.1575f, -kKeyStep, 0.052f};
    keys[n++] = {kErase, -0.1575f, -kKeyStep, 0.052f};
    keys[n++] = {kClose, 0.1435f, -2 * kKeyStep, 0.08f};
    keys[n++] = {' ', 0, -2 * kKeyStep, 0.195f};
    keys[n++] = {kEnter, -0.1435f, -2 * kKeyStep, 0.08f};
    return keys;
}();
inline constexpr Box box(Key k) { return {{0.056f, k.y, k.z}, {0.009f, k.width, kKeyHeight}}; }
inline constexpr Label label(Key k) { return {{0.064f, k.y, k.z}, {k.width * 0.72f, 0.021f}}; }
inline constexpr size_t kMaxQuery = 24;
inline constexpr double kKeyCooldown = 0.1;

struct Spot { Vec3 head; float yaw = 0; };
inline constexpr float kFollow = 0.8f;
inline constexpr Quat kFacing{-0.5f, 0.5f, 0.5f, 0.5f};
inline Pose floating(Spot s, float ahead, float down, float tilt) {
    Quat turn = yaw(s.yaw);
    return {s.head + rotate(turn, {0, -down, ahead}), turn * euler(tilt, 0, 0) * kFacing};
}
inline Pose floatingMenu(Spot s) { return floating(s, 0.55f, 0.04f, 0); }
inline Pose floatingKeys(Spot s, float scale) { return floating(s, 0.46f, 0.04f + 0.375f * scale, 40); }

inline bool inside(Box b, Vec3 p) {
    Vec3 d = p - b.pos;
    return std::fabs(d.x) <= kTouchDepth && std::fabs(d.y) <= b.size.y / 2 && std::fabs(d.z) <= b.size.z / 2;
}
inline int touchedButton(Pose menu, float scale, Vec3 fingertip) {
    Vec3 p = rotate(inverse(menu.rot), fingertip - menu.pos) * (1 / scale);
    for (int i = 0; i < kButtonCount; i++)
        if (inside(box(i), p)) return i;
    return -1;
}
inline int touchedKey(Pose keys, float scale, Vec3 fingertip) {
    Vec3 p = rotate(inverse(keys.rot), fingertip - keys.pos) * (1 / scale);
    for (size_t i = 0; i < kKeys.size(); i++)
        if (inside(box(kKeys[i]), p)) return static_cast<int>(i);
    return -1;
}

class Finger {
public:
    bool press(int button, double now, double cooldown = kCooldown) {
        bool fresh = button >= 0 && !touching_ && now - last_ >= cooldown;
        touching_ = button >= 0;
        if (fresh) last_ = now;
        return fresh;
    }

private:
    bool touching_ = false;
    double last_ = -1;
};

struct Theme { Color panelA, panelB, off, on, text; };
inline constexpr Color rgb(int r, int g, int b) {
    return {static_cast<float>(r) / 255, static_cast<float>(g) / 255, static_cast<float>(b) / 255, 1};
}
inline constexpr std::array<Theme, 10> kThemes{{
    {rgb(140, 40, 230), rgb(0, 0, 0), rgb(72, 58, 104), rgb(176, 70, 255), rgb(245, 235, 255)},
    {rgb(255, 128, 0), rgb(255, 102, 0), rgb(170, 85, 0), rgb(85, 42, 0), rgb(255, 190, 125)},
    {rgb(24, 24, 30), rgb(34, 34, 44), rgb(50, 50, 64), rgb(110, 90, 220), rgb(235, 235, 245)},
    {rgb(0, 110, 190), rgb(0, 80, 160), rgb(0, 65, 120), rgb(0, 190, 210), rgb(215, 240, 255)},
    {rgb(40, 110, 55), rgb(28, 85, 45), rgb(20, 60, 32), rgb(130, 190, 60), rgb(225, 250, 215)},
    {rgb(255, 130, 195), rgb(245, 100, 175), rgb(205, 70, 140), rgb(120, 30, 90), rgb(255, 235, 245)},
    {rgb(140, 10, 15), rgb(100, 5, 10), rgb(65, 5, 8), rgb(225, 45, 40), rgb(255, 215, 210)},
    {rgb(105, 45, 165), rgb(80, 30, 135), rgb(55, 20, 95), rgb(185, 100, 245), rgb(240, 225, 255)},
    {rgb(5, 12, 5), rgb(8, 22, 8), rgb(10, 35, 12), rgb(0, 130, 35), rgb(70, 255, 100)},
    {rgb(4, 40, 62), rgb(2, 16, 30), rgb(10, 72, 104), rgb(20, 165, 225), rgb(214, 246, 255)},
}};

struct Navigator {
    int category = -1, page = 0;

    static int pages(int items, int rows = kRows) { return std::max(1, (items + rows - 1) / rows); }
    int item(int row) const { return page * kRows + row; }
    void turn(int by, int items, int rows = kRows) { page = (page + by + pages(items, rows)) % pages(items, rows); }
    void open(int c) { mainPage_ = page; category = c; page = 0; }
    void back() { if (category >= 0) { category = -1; page = mainPage_; } }

private:
    int mainPage_ = 0;
};

}
