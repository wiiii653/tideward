#pragma once

#include "game.hpp"

namespace tideward {

struct Options {
    int music = 8;
    int effects = 10;
    bool fullscreen = false;
    bool shake = true;
    bool gore = true;
    Difficulty difficulty = Difficulty::Standard;
    bool integerScale = false;
    bool vsync = true;
    bool accessibleColors = false;
};

bool load(const std::filesystem::path& path, Options& options);
bool save(const std::filesystem::path& path, const Options& options);

}
