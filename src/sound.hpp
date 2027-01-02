#pragma once
#include "mods.hpp"

Category soundCategory();
Category micCategory();
Category soundboardCategory();
void stopSoundboard();
void searchSoundboard(std::string const& query);
bool takeSoundboardQuery();
void micFrame(Frame& f);
