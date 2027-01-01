#pragma once
#include <string>
#include <vector>

#include "game.hpp"

namespace imgui_menu {

inline constexpr int kWidth = 1200, kHeight = 860;

struct Pointer { bool on = false; float x = 0, y = 0; bool down = false; float scroll = 0; };
struct Row {
    enum Kind { Toggle, Action, Choice } kind = Toggle;
    std::string name, note;
    std::string value;
    bool on = false, usable = true;
    void const* id = nullptr;
};
struct View {
    std::vector<std::string> tabs;
    int tab = 0;
    std::vector<Row> rows;
    std::string status, empty;
    bool locked = false, canLeave = true;
    bool searching = false;
    bool asking = false;
    bool hologram = false, rings = false;
    int page = 0, pages = 1;
    std::string hint;
    std::string title, what, how;
    std::string query, prompt = "Search";
    Color top, bottom, off, on, text;
};
struct Clicked { int tab = -1, row = -1; char key = 0; bool leave = false, back = false; int turn = 0; };

struct Picture { unsigned char* pixels; int width, height; };
inline constexpr int kWatchPage = 16, kWatchFound = 6;

Picture start();
Clicked draw(Pointer const& p, View const& view, float dt);
void mesh(game::PanelMesh& out);

}
