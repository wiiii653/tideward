#include "app.hpp"
#include "input_bindings.hpp"

#include <utility>

namespace tideward {

bool Game::bindKey(SDL_Scancode scan) {
    if (!awaitingBinding) return false;
    if (scan==SDL_SCANCODE_ESCAPE) {
        awaitingBinding=false;
        return true;
    }
    const bool usable=(scan>=SDL_SCANCODE_A && scan<=SDL_SCANCODE_0)
        || (scan>=SDL_SCANCODE_F1 && scan<=SDL_SCANCODE_F12 && scan!=SDL_SCANCODE_F5 && scan!=SDL_SCANCODE_F11)
        || scan==SDL_SCANCODE_SPACE || scan==SDL_SCANCODE_LSHIFT || scan==SDL_SCANCODE_RSHIFT;
    if (!usable) {
        say("CHOOSE A LETTER, NUMBER, SHIFT, SPACE OR FUNCTION KEY");
        return true;
    }
    const auto selected=static_cast<std::size_t>(menu);
    const auto old=boundKey(options,static_cast<Binding>(menu));
    for (std::size_t i=0;i<bindingCount;i++)
        if (i!=selected && boundKey(options,static_cast<Binding>(i))==scan) options.keys[i]=old;
    options.keys[selected]=scan;
    awaitingBinding=false;
    sound.play(Event::Select);
    persistOptions();
    return true;
}

bool Game::bindButton(SDL_GameControllerButton button) {
    if (!awaitingBinding) return false;
    if (button==SDL_CONTROLLER_BUTTON_START) {
        awaitingBinding=false;
        return true;
    }
    const bool actionButton=button==SDL_CONTROLLER_BUTTON_A || button==SDL_CONTROLLER_BUTTON_B
        || button==SDL_CONTROLLER_BUTTON_X || button==SDL_CONTROLLER_BUTTON_Y
        || button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER || button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
        || button==SDL_CONTROLLER_BUTTON_LEFTSTICK || button==SDL_CONTROLLER_BUTTON_RIGHTSTICK
        || button==SDL_CONTROLLER_BUTTON_BACK;
    const auto selected=static_cast<std::size_t>(menu);
    if (!actionButton || selected>=padBindingCount) {
        say(selected>=padBindingCount ? "MOVEMENT USES THE STICK AND D-PAD" : "CHOOSE A FACE, SHOULDER OR STICK BUTTON");
        return true;
    }
    const auto old=boundButton(options,static_cast<Binding>(menu));
    for (std::size_t i=0;i<padBindingCount;i++)
        if (i!=selected && boundButton(options,static_cast<Binding>(i))==button) options.buttons[i]=old+1;
    options.buttons[selected]=button+1;
    awaitingBinding=false;
    sound.play(Event::Select);
    persistOptions();
    return true;
}

constexpr std::array combatKeys{
    std::pair{Binding::Light,Key::Light},std::pair{Binding::Heavy,Key::Heavy},
    std::pair{Binding::Dodge,Key::Dodge},std::pair{Binding::Flare,Key::Flare}
};

void keyboard(Game& game, SDL_Keycode key, SDL_Scancode scan) {
    if (scan==SDL_SCANCODE_UNKNOWN) scan=SDL_GetScancodeFromKey(key);
    if (game.bindKey(scan)) return;
    if (game.screen==Screen::Field && key!=SDLK_ESCAPE && key!=SDLK_F5) {
        for (const auto& [binding,action] : combatKeys)
            if (scan==boundKey(game.preferences(),binding)) game.key(action);
        return;
    }
    switch (key) {
    case SDLK_UP: case SDLK_w: game.key(Key::Up); break;
    case SDLK_DOWN: case SDLK_s: game.key(Key::Down); break;
    case SDLK_LEFT: case SDLK_a: game.key(Key::Left); break;
    case SDLK_RIGHT: case SDLK_d: game.key(Key::Right); break;
    case SDLK_RETURN: case SDLK_KP_ENTER: game.key(Key::Confirm); break;
    case SDLK_ESCAPE: game.key(Key::Back); break;
    case SDLK_r: game.key(Key::Heal); break;
    case SDLK_q: game.key(Key::Prev); break;
    case SDLK_e: game.key(Key::Next); break;
    case SDLK_u: game.key(Key::Blade); break;
    case SDLK_i: game.key(Key::Coat); break;
    case SDLK_v: game.key(Key::Fortify); break;
    case SDLK_t: game.key(Key::Technique); break;
    case SDLK_c: game.key(Key::Challenge); break;
    case SDLK_F5: game.key(Key::RetrySave); break;
    default: break;
    }
}

void controller(Game& game, Uint8 button) {
    const auto pressed=static_cast<SDL_GameControllerButton>(button);
    if (game.bindButton(pressed)) return;
    if (game.screen==Screen::Field && pressed!=SDL_CONTROLLER_BUTTON_START) {
        for (const auto& [binding,action] : combatKeys) {
            if (pressed!=boundButton(game.preferences(),binding)) continue;
            game.key(action);
            return;
        }
        if (pressed==SDL_CONTROLLER_BUTTON_LEFTSTICK && pressed!=boundButton(game.preferences(),Binding::Guard))
            game.key(Key::RetrySave);
        return;
    }
    switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: game.key(Key::Up); break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: game.key(Key::Down); break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: game.key(Key::Left); break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: game.key(Key::Right); break;
    case SDL_CONTROLLER_BUTTON_A: game.key(game.screen==Screen::Field ? Key::Dodge : Key::Confirm); break;
    case SDL_CONTROLLER_BUTTON_B: game.key(game.screen==Screen::Field ? Key::Flare : Key::Back); break;
    case SDL_CONTROLLER_BUTTON_X: game.key(game.screen==Screen::Chart ? Key::Heal : Key::Light); break;
    case SDL_CONTROLLER_BUTTON_Y:
        game.key(game.screen==Screen::Ending ? Key::Next : game.screen==Screen::Chart ? Key::Blade : Key::Heavy);
        break;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: game.key(Key::Coat); break;
    case SDL_CONTROLLER_BUTTON_BACK: game.key(Key::Fortify); break;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK:
        game.key(game.screen==Screen::Chart && !game.needsSaveRetry() ? Key::Challenge : Key::RetrySave);
        break;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: game.key(Key::Prev); break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: game.key(Key::Next); break;
    case SDL_CONTROLLER_BUTTON_START: game.key(Key::Back); break;
    default: break;
    }
}

Input pollInput(const Options& options, SDL_GameController* pad) {
    const auto* keys=SDL_GetKeyboardState(nullptr);
    Input input;
    input.move={static_cast<float>((keys[boundKey(options,Binding::Right)] || keys[SDL_SCANCODE_RIGHT])
                                  -(keys[boundKey(options,Binding::Left)] || keys[SDL_SCANCODE_LEFT])),
                static_cast<float>((keys[boundKey(options,Binding::Down)] || keys[SDL_SCANCODE_DOWN])
                                  -(keys[boundKey(options,Binding::Up)] || keys[SDL_SCANCODE_UP]))};
    input.guard=keys[boundKey(options,Binding::Guard)];
    if (!pad) return input;
    Vec stick{SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTX)/32768.f,
              SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTY)/32768.f};
    if (length(stick)>.23f) input.move+=stick;
    const auto held=[pad](SDL_GameControllerButton button) { return SDL_GameControllerGetButton(pad,button)!=0; };
    input.move+={static_cast<float>(held(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)-held(SDL_CONTROLLER_BUTTON_DPAD_LEFT)),
                 static_cast<float>(held(SDL_CONTROLLER_BUTTON_DPAD_DOWN)-held(SDL_CONTROLLER_BUTTON_DPAD_UP))};
    input.guard=input.guard || held(boundButton(options,Binding::Guard));
    return input;
}

} // namespace tideward
