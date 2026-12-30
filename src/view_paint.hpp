#pragma once

#include "view_draw.hpp"

// Shared by everything painted pixel by pixel: short color ramps, an ordered dither and noise.
namespace tideward::drawing {

constexpr Color rgb(std::uint32_t value) {
    return {static_cast<Uint8>(value>>16),static_cast<Uint8>(value>>8),static_cast<Uint8>(value),255};
}

inline float threshold(int x, int y) {
    constexpr std::array<int,16> order{0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5};
    return (order[(y&3)*4+(x&3)]+.5f)/16;
}

struct Ramp {
    std::array<Color,8> tones;

    Color pick(float tone, int x, int y, float spread=.7f) const {
        const float level=std::clamp(tone,0.f,1.f)*7+(threshold(x,y)-.5f)*spread;
        return tones[static_cast<std::size_t>(std::clamp(static_cast<int>(std::floor(level+.5f)),0,7))];
    }
    Color flat(float tone) const { return pick(tone,0,0,0); }
};

constexpr Ramp ramp(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d,
                    std::uint32_t e, std::uint32_t f, std::uint32_t g, std::uint32_t h) {
    return {{rgb(a),rgb(b),rgb(c),rgb(d),rgb(e),rgb(f),rgb(g),rgb(h)}};
}

// How far a point lies along an axis, and to the side of it.
inline float along(Vec d, Vec axis) { return d.x*axis.x+d.y*axis.y; }
inline float across(Vec d, Vec axis) { return d.y*axis.x-d.x*axis.y; }
inline bool stripe(int value, int period, int width) { return ((value%period)+period)%period<width; }

inline float smooth(float t) { t=std::clamp(t,0.f,1.f); return t*t*(3-2*t); }

inline float noise(float x, float y, int seed=0) {
    const int ix=static_cast<int>(std::floor(x)), iy=static_cast<int>(std::floor(y));
    const float a=smooth(x-ix), b=smooth(y-iy);
    const auto at=[&](int i,int j) { return random(ix+i+seed*131,iy+j-seed*57); };
    const float top=at(0,0)*(1-a)+at(1,0)*a, bottom=at(0,1)*(1-a)+at(1,1)*a;
    return top*(1-b)+bottom*b;
}

inline float fractal(float x, float y, int seed=0) {
    return .56f*noise(x,y,seed)+.29f*noise(x*2.1f+17,y*2.1f+9,seed)+.15f*noise(x*4.3f+31,y*4.3f+5,seed);
}

} // namespace tideward::drawing
