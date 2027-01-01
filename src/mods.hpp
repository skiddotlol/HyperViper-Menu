#pragma once
#include <string>
#include <vector>

#include "game.hpp"

struct Frame {
    game::Input in, was;
    Pose head, left, right;
    Vec3 vel, pos;
    float dt;
    double time;
    bool pressed(bool game::Input::*button) const { return in.*button && !(was.*button); }
};

struct Mod {
    enum Kind { Toggle, Action, Choice };
    std::string name;
    Kind kind = Toggle;
    game::Need need = game::Need::None;
    void (*tick)(Frame&) = nullptr;
    void (*on)() = nullptr;
    void (*off)() = nullptr;
    int group = 0;
    int* value = nullptr;
    std::vector<char const*> options;
    bool enabled = false;
    bool running = false;
    char const* (*note)() = nullptr;

    std::string label() const;
};

struct Category {
    std::string name;
    std::vector<Mod> mods;
    bool alwaysAllowed = false;
};

std::vector<Category>& categories();
void press(Mod& m, Frame& f);
void turnAllOff();
void saveMods();
void pauseMods();
void resumeMods();
void loadMods(std::string const& path, std::string const& oldPath = "");
void tickMods(Frame& f);

void changeMovement(bool rightGrab);
void restoreMovement();
extern bool menuOpen;

bool predictionsOn();
void predictHands(double now, game::Input const& in);
void restoreHands();

double frameWait(double now);

struct MenuSettings {
    int theme = 0, size = 1, sound = 0, volume = 2, haptics = 1;
    bool imgui = false, watch = false;
    bool rainbow = false, showFps = true, showList = true;
    bool rightHand = false, flip = false, outline = false, checkboxes = false, hidePointer = false, hidePages = false,
         hideTitle = false, hideLeave = false, hideSearch = false, hideReturn = false;
    bool alphabetical = false, slowFade = false, flipFade = false, swapColors = false, slowFps = false;
    bool gripless = false, triggerless = false, gunLeft = false, smoothDot = false;
    bool rainbowText = false, lower = false, upper = false, underline = false, strike = false, smallCaps = false;
};
extern MenuSettings menuSettings;

struct GunHand { Pose hand; bool grip, trigger, other; };
GunHand gunHand(Frame const& f);
inline Vec3 pointing(Pose const& hand) { return rotate(hand.rot, {0, -1, 0}); }
