#pragma once

#include <filesystem>

namespace tideward {

struct Options {
    int music = 8;
    int effects = 10;
    bool fullscreen = false;
    bool shake = true;
    bool gore = true;
};

bool load(const std::filesystem::path& path, Options& options);
bool save(const std::filesystem::path& path, const Options& options);

}
