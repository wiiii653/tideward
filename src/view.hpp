#pragma once

#include "game.hpp"
#include "options.hpp"
#include <SDL.h>
#include <array>
#include <string_view>

namespace tideward {

constexpr int width = 960;
constexpr int height = 540;

enum class Screen { Title, Chart, Field, Paused, Victory, Defeat, Chapter, Ending, Settings };
constexpr int firstChartTexture = 11;
constexpr int chartTabWidth = 133;
constexpr int chartTabX = 25;
constexpr int titleMenuY = 280;
constexpr int titleMenuPitch = 40;
constexpr int settingsRowY = 155;
constexpr int settingsRowPitch = 47;
enum class Setting { Music, Effects, Fullscreen, Shake, Gore, Back, Count };

class View {
public:
    explicit View(SDL_Renderer* renderer);
    ~View();
    View(const View&) = delete;
    View& operator=(const View&) = delete;
    bool ready() const;
    void draw(Screen screen, const Expedition& expedition, int selected, int menu,
              bool hasSave, const Battle* battle, const Options& options, int lesson, bool replay,
              float time, float pulse, std::string_view message);

private:
    SDL_Renderer* renderer;
    std::array<SDL_Texture*, firstChartTexture + regionCount> backdrops{};
    void title(int menu, bool hasSave, float time);
    void chart(const Expedition& expedition, int selected, float time);
    void field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse);
    void banner(Screen overlay, const Battle& battle, int menu, bool practice, bool replay);
    void settings(const Options& options, int menu);
    void chapter(int region);
    void ending(const Expedition& expedition);
};

}
