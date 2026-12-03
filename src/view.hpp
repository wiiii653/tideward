#pragma once

#include "game.hpp"
#include "options.hpp"
#include <SDL.h>
#include <array>
#include <string_view>

namespace tideward {

constexpr int width = 960;
constexpr int height = 540;

enum class Screen { Title, CharacterSelect, Chart, Field, Paused, Victory, Defeat, Chapter, Ending, Settings };
enum class SaveIssue { None, Unreadable, BackupFailed, WriteFailed };
constexpr bool canRetry(SaveIssue issue) {
    return issue == SaveIssue::BackupFailed || issue == SaveIssue::WriteFailed;
}
constexpr int saveStatusX = 512;
constexpr int saveStatusY = 472;
constexpr int saveStatusWidth = 424;
constexpr int saveStatusHeight = 20;
constexpr int retrySaveX = 755;
constexpr int firstChartTexture = 11;
constexpr int chartTabWidth = 133;
constexpr int chartTabX = 25;
constexpr int chartButtonX = 730;
constexpr int chartButtonWidth = 210;
constexpr int chartCrossY = 442;
constexpr int chartBladeY = 360;
constexpr int chartCoatY = 384;
constexpr int chartFortifyY = 408;
constexpr int chartGearHeight = 21;
constexpr int chartFortifyHeight = 29;
constexpr int titleMenuY = 280;
constexpr int titleMenuPitch = 40;
constexpr int characterCardX = 192;
constexpr int characterCardY = 114;
constexpr int characterCardWidth = 276;
constexpr int characterCardHeight = 298;
constexpr int characterCardPitch = 300;
constexpr int characterBackY = 480;
constexpr int characterBackWidth = 112;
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
              bool hasExpedition, const Battle* battle, const Options& options, int lesson, bool replay,
              float time, float pulse, std::string_view message, SaveIssue saveIssue);

private:
    SDL_Renderer* renderer;
    std::array<SDL_Texture*, firstChartTexture + regionCount> backdrops{};
    void title(int menu, bool hasExpedition, Character character, float time);
    void characterSelect(int menu, float time);
    void chart(const Expedition& expedition, int selected, float time);
    void field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse);
    void banner(Screen overlay, const Battle& battle, int menu, bool practice, bool replay);
    void settings(const Options& options, int menu);
    void chapter(int region);
    void ending(const Expedition& expedition);
};

}
