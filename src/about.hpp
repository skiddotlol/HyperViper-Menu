#pragma once
#include <string>
#include <vector>

#include "math.hpp"

struct Mod;

struct About { std::string what, how; };
About aboutMod(Mod const& mod);
size_t aboutCount();

std::vector<std::string> wrapped(std::string const& text, float width, bool capitals);
std::string aboutPage(Mod const& mod, Color heading, bool capitals, int& lines);
