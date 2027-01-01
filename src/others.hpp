#pragma once
#include <array>
#include <string>
#include <string_view>

#include "menu_state.hpp"
#include "mods.hpp"
#include "visual.hpp"

struct MenuNote {
    enum Where { Closed, Hand, Floating, Window } where = Closed;
    int size = 1;
    bool rightHand = false, flip = false, rainbow = false, outline = false, reading = false, searching = false;
    Vec3 at;
    float yaw = 0, pitch = 0;
    int page = 0, pages = 1;
    struct Item { unsigned code = 0; int value = 0; };
    Item title, did;
    std::array<Item, menu::kRows> rows;
    int pressed = -1, presses = 0;
};
unsigned codeOf(std::string_view name);
MenuNote::Item itemOf(Mod const& m);
inline constexpr char const *kMainMenu = "@Main", *kEnabledList = "@Enabled", *kSearchPage = "@Search", *kCodePage = "@Code";
std::string tabName(std::string const& category);

std::string writeNote(Visuals const& v, MenuNote const& m);
bool readNote(std::string_view text, Visuals& v, MenuNote& m);

extern bool hideFromOthers;
std::string othersStatus();
void othersFrame(Frame const& f, MenuNote (*yours)(Frame const&));
void leaveOthers(double now, bool inRoom);
