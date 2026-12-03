#pragma once

#include "options.hpp"
#include <SDL.h>
#include <cctype>
#include <string>

namespace tideward {

inline SDL_Scancode boundKey(const Options& options, Binding binding) {
    constexpr std::array defaults{SDL_SCANCODE_J,SDL_SCANCODE_K,SDL_SCANCODE_L,SDL_SCANCODE_SPACE,SDL_SCANCODE_F,
                                  SDL_SCANCODE_W,SDL_SCANCODE_S,SDL_SCANCODE_A,SDL_SCANCODE_D};
    const auto index=static_cast<std::size_t>(binding);
    return options.keys[index] ? static_cast<SDL_Scancode>(options.keys[index]) : defaults[index];
}

inline SDL_GameControllerButton boundButton(const Options& options, Binding binding) {
    constexpr std::array defaults{SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_Y,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
                                  SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B};
    const auto index=static_cast<std::size_t>(binding);
    return options.buttons[index] ? static_cast<SDL_GameControllerButton>(options.buttons[index]-1) : defaults[index];
}

inline std::string keyName(const Options& options, Binding binding) {
    const auto code=boundKey(options,binding);
    if (code==SDL_SCANCODE_LSHIFT) return "L SHIFT";
    if (code==SDL_SCANCODE_RSHIFT) return "R SHIFT";
    std::string name=SDL_GetScancodeName(code);
    for (char& ch : name) ch=static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return name;
}

inline const char* padName(const Options& options, Binding binding) {
    switch (boundButton(options,binding)) {
    case SDL_CONTROLLER_BUTTON_A: return "A";
    case SDL_CONTROLLER_BUTTON_B: return "B";
    case SDL_CONTROLLER_BUTTON_X: return "X";
    case SDL_CONTROLLER_BUTTON_Y: return "Y";
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "LB";
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "RB";
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "LS";
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "RS";
    case SDL_CONTROLLER_BUTTON_BACK: return "VIEW";
    default: return "?";
    }
}

inline std::string controlName(const Options& options, Binding binding) {
    return keyName(options,binding)+" / "+padName(options,binding);
}

} // namespace tideward
