#pragma once

#include "game.hpp"

namespace tideward {

enum class Binding { Light, Heavy, Guard, Dodge, Flare, Up, Down, Left, Right, Count };
constexpr auto bindingCount=static_cast<std::size_t>(Binding::Count);
constexpr auto padBindingCount=static_cast<std::size_t>(Binding::Up);
constexpr std::array bindingNames{"LIGHT ATTACK","HEAVY ATTACK","GUARD","DODGE","FLARE",
                                   "MOVE UP","MOVE DOWN","MOVE LEFT","MOVE RIGHT"};

enum class CharacterPixels { MatchArena, Off, Two, Four };
constexpr std::array characterPixelNames{"MATCH ARENA","OFF","2 PX","4 PX"};

enum class HudText { Normal, Large };

struct Options {
    int music = 8;
    int effects = 10;
    int warnings = 10;
    bool fullscreen = false;
    bool shake = true;
    bool gore = true;
    Difficulty difficulty = Difficulty::Standard;
    bool integerScale = false;
    bool vsync = true;
    bool accessibleColors = false;
    bool reduceFlashes = false;
    bool pixelArt = true;
    CharacterPixels characterPixels = CharacterPixels::MatchArena;
    HudText hudText = HudText::Normal;
    bool crt = false;
    std::array<int,bindingCount> keys{};
    std::array<int,padBindingCount> buttons{};
};

bool load(const std::filesystem::path& path, Options& options);
bool save(const std::filesystem::path& path, const Options& options);

}
