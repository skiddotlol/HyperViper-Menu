#pragma once
#include <string>

#include "mods.hpp"

namespace bot {
Category category();
void tick(Frame& f);
void posed(float dt);
void pause();
bool setCode(std::string const& code);
std::string const& code();
char const* status();
bool wantsCode();
}
