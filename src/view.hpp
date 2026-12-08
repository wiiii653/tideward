#pragma once

#include "game.hpp"
#include "options.hpp"
#include "view_layout.hpp"
#include <SDL.h>
#include <array>
#include <string>
#include <vector>
#include <string_view>

namespace tideward {

constexpr int width = 960;
constexpr int height = 540;

enum class Screen { Title, CharacterSelect, Chart, ChartPaused, Field, Paused, Victory, Defeat, Boons, Chapter, Ending, Settings, Bindings };
enum class SaveIssue { None, Unreadable, BackupFailed, WriteFailed };
constexpr bool canRetry(SaveIssue issue) {
    return issue == SaveIssue::BackupFailed || issue == SaveIssue::WriteFailed;
}
constexpr int firstChartTexture = 11;
enum class Setting { Music, Effects, Warnings, Fullscreen, Shake, Gore, Difficulty, IntegerScale, VSync, AccessibleColors, ReduceFlashes, PixelArt, HudTextSize, CRT, Bindings, Back, Count };

class View {
public:
    explicit View(SDL_Renderer* renderer);
    ~View();
    View(const View&) = delete;
    View& operator=(const View&) = delete;
    bool ready() const;
    bool setIntegerScale(bool enabled);
    bool setVSync(bool enabled);
    bool vsyncEnabled() const;
    void draw(Screen screen, const Expedition& expedition, int selected, int menu,
              bool hasExpedition, const Battle* battle, const Options& options, int lesson, bool replay,
              float time, float pulse, std::string_view message, SaveIssue saveIssue, float curtain=0, bool awaitingBinding=false,
              Challenge challenge=Challenge::None);

private:
    SDL_Renderer* renderer;
    std::array<SDL_Texture*, firstChartTexture + regionCount> backdrops{};
    // The arena is drawn into one of these and then scaled onto the screen.
    SDL_Texture* pixelCanvas = nullptr;
    SDL_Texture* sharpCanvas = nullptr;
    SDL_Texture* pixelScratch = nullptr;
    SDL_Texture* sharpScratch = nullptr;
    SDL_Texture* crtShade = nullptr;
    bool pixelArt = true, crt = false;
    SDL_Texture* beginStage();
    void endStage(SDL_Texture* stage, float zoom=1, Vec focus={width*.5f,height*.5f});
    int drakeMarkerSite = -1;
    Vec drakeMarkerFrom{};
    float drakeMarkerSince = 0, lastChartDraw = 0;
    void title(int menu, bool hasExpedition, Character character, float time);
    void characterSelect(int menu, float time);
    void chart(const Expedition& expedition, int selected, float time, Challenge challenge);
    void field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse, bool showControls);
    void banner(Screen overlay, const Battle& battle, const Options& options, int menu, bool practice, bool replay);
    void settings(const Options& options, int menu);
    void bindings(const Options& options, int menu, bool awaitingBinding);
    void chartPause(const Expedition& expedition, int menu);
    void boonChoice(const Expedition& expedition, int menu);
    void chapter(int region);
    void ending(const Expedition& expedition);
};

}
