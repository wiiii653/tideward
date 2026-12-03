#pragma once

#include "game.hpp"
#include <SDL.h>

namespace tideward::drawing {

using Color = SDL_Color;
inline constexpr Color ink{10, 20, 24, 255};
inline constexpr Color pane{14, 28, 33, 248};
inline constexpr Color cream{233, 226, 198, 255};
inline constexpr Color muted{161, 181, 176, 255};
inline constexpr Color moss{100, 153, 143, 255};
inline constexpr Color teal{128, 226, 194, 255};
inline constexpr Color amber{249, 183, 109, 255};
inline constexpr Color coral{239, 112, 95, 255};
inline constexpr Color rule{56, 83, 87, 255};
inline constexpr std::array<Color,regionCount> courtKeyColors{amber,coral,teal,Color{199,185,249,255}};
inline constexpr Color outline{12,18,26,255};
inline constexpr Color blood{185,26,48,255};
inline constexpr Color bloodDark{82,13,28,255};
inline constexpr Color bone{220,198,153,255};

inline constexpr Color fireRed{240,68,31,255};
inline constexpr Color fireGold{255,161,53,255};
inline constexpr Color fireCore{255,234,159,255};
inline constexpr Color gazeJade{179,232,99,255};
inline constexpr Color currentBlue{114,215,223,255};
inline constexpr Color floodBlue{113,212,225,255};

inline constexpr Color warpstoneColor{192,175,250,255};

inline constexpr Color frostAccent{142,208,255,255}, flameAccent{255,153,103,255};

} // namespace tideward::drawing
