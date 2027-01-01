#pragma once
#include <string>

#include "mods.hpp"

Category projectileCategory();
std::string projectileName(std::string name);
std::string const& pickedProjectile();
void pickProjectile(std::string const& id);
