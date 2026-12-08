#include "app.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

static int runApp(int argc, char** argv) {
    using namespace tideward;
    using std::strcmp;
    if (argc>1 && strcmp(argv[1],"--self-test")==0) {
        const bool ok=runSelfTest();
        std::puts(ok ? "Expedition and save checks passed." : "Expedition check failed.");
        return ok ? 0 : 1;
    }
    const bool deck=argc>1 && strcmp(argv[1],"--smoke-deck")==0;
    const bool promo=argc>2 && strcmp(argv[1],"--promo")==0;
    const bool testing=deck || promo || (argc>1 && strcmp(argv[1],"--smoke")==0);
    const auto captures=testing && !deck && argc>2 ? std::filesystem::u8path(argv[2]) : std::filesystem::path{};
    SDL_SetMainReady();
#ifdef __linux__
    // A failed GLX context can terminate the process before SDL can fall back.
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_X11_FORCE_EGL,"1",SDL_HINT_DEFAULT);
#endif
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)!=0) {
        std::fprintf(stderr,"%s\n",SDL_GetError());
        if (!testing) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Tideward",SDL_GetError(),nullptr);
        return 1;
    }
    struct Shutdown { ~Shutdown() { SDL_Quit(); } } shutdown;
    Sdl<SDL_Window, SDL_DestroyWindow> window(
        SDL_CreateWindow("Tideward",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                         deck ? 1280 : testing ? width : 1152,deck ? 800 : testing ? height : 648,
                         testing ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI),
        SDL_DestroyWindow);
    if (!window) {
        std::fprintf(stderr,"%s\n",SDL_GetError());
        return 1;
    }
    SDL_SetWindowMinimumSize(window.get(),640,360);
    Sdl<SDL_Renderer, SDL_DestroyRenderer> renderer(
        testing ? nullptr : SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC),
        SDL_DestroyRenderer);
    if (!renderer) renderer.reset(SDL_CreateRenderer(window.get(),-1,SDL_RENDERER_SOFTWARE));
    if (!renderer || SDL_RenderSetLogicalSize(renderer.get(),width,height)!=0) {
        std::fprintf(stderr,"%s\n",SDL_GetError());
        return 1;
    }
    if (deck) {
        int x=0, y=0;
        SDL_RenderLogicalToWindow(renderer.get(),width*.5f,height*.5f,&x,&y);
        if (x!=640 || y!=400) {
            std::fputs("1280 x 800 logical viewport is not centered.\n",stderr);
            return 1;
        }
    }
    View view(renderer.get());
    if (!view.ready()) {
        std::fprintf(stderr,"%s\n",SDL_GetError());
        return 1;
    }
    if (promo) return capturePromo(renderer.get(),view,captures) ? 0 : 1;
    Sound sound;
    if (testing) return smoke(renderer.get(),view,sound,captures) ? 0 : 1;
    Game game(view,sound,savePath(),window.get());
    Sdl<SDL_GameController, SDL_GameControllerClose> pad(nullptr,SDL_GameControllerClose);
    const auto openPad=[&]() {
        for (int i=0;!pad && i<SDL_NumJoysticks();i++) {
            if (SDL_IsGameController(i)) pad.reset(SDL_GameControllerOpen(i));
        }
    };
    openPad();
    const double frequency=static_cast<double>(SDL_GetPerformanceFrequency());
    auto last=SDL_GetPerformanceCounter();
    float accumulated=0.f;
    bool triggerHeld=false;
    while (game.running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_QUIT: game.requestQuit(); break;
            case SDL_WINDOWEVENT:
                if (event.window.event==SDL_WINDOWEVENT_FOCUS_LOST && game.screen==Screen::Field) game.key(Key::Back);
                break;
            case SDL_KEYDOWN:
                if (event.key.repeat) break;
                if (event.key.keysym.sym==SDLK_F11 || (event.key.keysym.sym==SDLK_RETURN && (event.key.keysym.mod & KMOD_ALT))) {
                    game.toggleFullscreen();
                } else keyboard(game,event.key.keysym.sym,event.key.keysym.scancode);
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (event.button.button==SDL_BUTTON_LEFT) {
                    game.click({static_cast<float>(event.button.x),static_cast<float>(event.button.y)});
                } else if (game.screen==Screen::Field) {
                    if (event.button.button==SDL_BUTTON_RIGHT) game.key(Key::Heavy);
                    if (event.button.button==SDL_BUTTON_MIDDLE) game.key(Key::Flare);
                }
                break;
            case SDL_CONTROLLERDEVICEADDED: openPad(); break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad && event.cdevice.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad.get()))) {
                    pad.reset();
                    triggerHeld=false;
                    openPad();
                }
                break;
            case SDL_CONTROLLERAXISMOTION:
                if (pad && event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT
                    && event.caxis.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad.get()))) {
                    if (!triggerHeld && event.caxis.value>16000) {
                        triggerHeld=true;
                        game.key(Key::Technique);
                    } else if (event.caxis.value<8000) triggerHeld=false;
                }
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                if (pad && event.cbutton.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad.get())))
                    controller(game,event.cbutton.button);
                break;
            default: break;
            }
        }
        const auto now=SDL_GetPerformanceCounter();
        accumulated+=std::min(.15f,static_cast<float>((now-last)/frequency));
        last=now;
        const Input input=pollInput(game.preferences(),pad.get());
        while (accumulated>=tick) {
            game.update(input);
            accumulated-=tick;
        }
        game.draw();
        SDL_RenderPresent(renderer.get());
        SDL_Delay(1);
    }
    return 0;
}

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return runApp(__argc,__argv);
}
#else
int main(int argc, char** argv) { return runApp(argc,argv); }
#endif
