#pragma once
#include <cstdint>

#include "game.hpp"
#include "imgui_menu.hpp"

namespace steam {

enum Key : uint32_t { kLeftGrab = 1, kRightGrab = 2, kX = 4, kA = 8, kB = 16, kLeftTrigger = 32, kRightTrigger = 64, kUpKey = 128, kDownKey = 256, kFast = 512 };

struct Desktop {
    uint32_t keys = 0;
    int32_t flat = 0;
    float moveX = 0, moveY = 0, turn = 0;
    Vec3 eye, look;
    int32_t toggle = 0;
    float mouseX = 0, mouseY = 0;
    int32_t mouseOn = 0, mouseDown = 0;
    float scroll = 0;
    int32_t typed = 0;
};
struct Screen {
    int32_t open, points, corners;
    Vec3 const* at;
    Vec2 const* uv;
    Color const* color;
    int32_t const* triangles;
};
extern Desktop desktop;
extern bool typing, overMenu;

bool load(char const* assembly);
void addKeys(game::Input& in);
void aim(Pose& hand);
void keyboardFly(Vec3& velocity, Pose const& head, float speed);

}

void setSaveFolder(char const* folder);
std::string configFolder();
imgui_menu::Picture const& menuLetters();
game::PanelMesh const* screenMenu();
