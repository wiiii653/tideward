#pragma once

#include "game.hpp"
#include "options.hpp"
#include "view_layout.hpp"
#include <SDL.h>
#include <array>
#include <memory>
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
enum class Setting { Music, Effects, Warnings, Fullscreen, Shake, Gore, Difficulty, IntegerScale, VSync, AccessibleColors,
                     ReduceFlashes, PixelArt, CharacterPixels, HudTextSize, CRT, Bindings, Back, Count };

namespace drawing {
class Scenery;
struct Canvas;
struct Light;
}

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
    std::unique_ptr<drawing::Scenery> scenery;
    // Painted when a region is first looked at, with the places where its water can catch the light.
    struct ChartSheet {
        SDL_Texture* map = nullptr;
        std::vector<Vec> water;
    };
    std::array<ChartSheet, regionCount> charts{};
    SDL_Texture* chartSheet(int region);
    // The arena is drawn into one of these and then scaled onto the screen. Each carries the
    // working surfaces its figures need.
    struct Surface {
        SDL_Texture *canvas=nullptr, *scratch=nullptr, *shape=nullptr, *edge=nullptr;
    };
    Surface pixel, sharp, coarse;
    SDL_Texture* badge = nullptr;
    SDL_Texture* crtShade = nullptr;
    bool pixelArt = true, crt = false;
    // A window that is not a whole multiple of the canvas would show art pixels of uneven widths.
    // The picture is then gathered at the next whole multiple and filtered down to the window.
    SDL_Texture* frame = nullptr;
    int frameScale = 0;
    bool software = false, framed = false, scanlines = true;
    void openFrame();
    void closeFrame();
    void toFrame();
    void project(SDL_Texture* stage, SDL_Rect from, SDL_Rect to);
    void scan(SDL_Rect area);
    SDL_Texture* beginStage();
    void setCharacterPixels(CharacterPixels pixels);
    void endStage(SDL_Texture* stage, float zoom=1, Vec focus={width*.5f,height*.5f});
    // Puts one part of the stage on the screen and leaves the rest of the screen alone.
    void insetStage(SDL_Texture* stage, SDL_Rect area);
    void place(const drawing::Canvas& cv, int theme, float time);
    void coast(const drawing::Canvas& cv, float time, bool dawn);
    void vista(int theme, float time, Uint8 shade);
    int drakeMarkerSite = -1;
    Vec drakeMarkerFrom{};
    float drakeMarkerSince = 0, lastChartDraw = 0;
    int shownCharacter = -1;
    float shownSince = 0;
    void title(int menu, bool hasExpedition, Character character, float time);
    void characterSelect(int menu, float time);
    void chart(const Expedition& expedition, int selected, float time, Challenge challenge, bool told);
    void field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse, bool showControls, bool covered);
    void paintBadge(const Battle& battle);
    void hud(const Battle& battle, const Options& options, int lesson, bool replay, bool showControls, bool covered);
    void banner(Screen overlay, const Battle& battle, const Options& options, int menu, bool practice, bool replay);
    void settings(const Options& options, int menu, float time);
    void bindings(const Options& options, Character character, int menu, bool awaitingBinding, float time);
    void chartPause(const Expedition& expedition, int menu);
    void boonChoice(const Expedition& expedition, int menu, float time);
    void chapter(int region, Character character, float time);
    void ending(const Expedition& expedition, float time);
};

}
