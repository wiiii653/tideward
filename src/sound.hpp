#pragma once

#include "game.hpp"
#include <SDL.h>
#include <array>
#include <cstddef>
#include <vector>

namespace tideward {

class Sound {
public:
    Sound();
    ~Sound();
    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;
    void play(Event event);
    void intensity(bool fighting, int region, bool climax = false);
    void volume(int music, int effects);

private:
    struct Voice {
        Event event{};
        std::size_t sample = 0;
        bool active = false;
    };

    static void callback(void* context, Uint8* stream, int bytes);
    void mix(float* sample, int frames);

    SDL_AudioDeviceID device = 0;
    int rate = 48000;
    std::array<std::vector<float>, static_cast<std::size_t>(Event::Count)> samples;
    std::vector<float> coast;
    std::array<std::vector<float>, regionCount> battle;
    std::vector<float> climaxDrums;
    std::array<Voice, 12> voices{};
    std::size_t position = 0;
    float blend = 0;
    float climaxBlend = 0;
    float musicLevel = .8f, effectLevel = 1.f;
    int region = 0;
    bool fighting = false;
    bool climax = false;
};

}
