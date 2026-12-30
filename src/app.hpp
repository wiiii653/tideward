#pragma once

#include "sound.hpp"
#include "view.hpp"
#include <memory>

namespace tideward {

template <typename T, void (*Destroy)(T*)>
using Sdl = std::unique_ptr<T, decltype(Destroy)>;

constexpr float tick = 1.f / simulationHz;
enum class Key { Up, Down, Left, Right, Confirm, Back, Heal, Light, Heavy, Dodge, Flare, Prev, Next, Blade, Coat, Fortify, Technique, Challenge, RetrySave };
enum class Confirmation { None, NewExpedition, Quit };

std::filesystem::path savePath();

class Game {
public:
    Game(View& view, Sound& sound, std::filesystem::path saveFile, SDL_Window* window = nullptr,
         std::optional<std::uint32_t> fixedBoonSeed = std::nullopt);

    void key(Key key);
    void click(Vec point);
    void update(Input input);
    void draw();
    void toggleFullscreen();
    void requestQuit();
    bool bindKey(SDL_Scancode scan);
    bool bindButton(SDL_GameControllerButton button);
    const Options& preferences() const { return options; }
    bool needsSaveRetry() const { return canRetry(saveIssue); }
    const Battle* encounter() const { return battle.get(); }
    bool running = true;
    Screen screen = Screen::Title;

private:
    View& view;
    Sound& sound;
    std::filesystem::path saveFile;
    std::filesystem::path optionsFile;
    SDL_Window* window;
    std::optional<std::uint32_t> fixedBoonSeed;
    Options options;
    Screen settingsReturn = Screen::Title;
    Screen boonReturn = Screen::Chart;
    Expedition expedition;
    std::unique_ptr<Battle> battle;
    bool hasExpedition = false, choosingTraining = false, replay = false, awaitingBinding = false;
    bool statsDirty = false;
    Confirmation confirmation = Confirmation::None;
    SaveIssue saveIssue = SaveIssue::None;
    int selected = 1, menu = 0, lesson = -1;
    float time = 0, pulse = 0, noticeTime = 0, curtain = 0;
    std::string notice;
    Input actions;
    Difficulty battleDifficulty = Difficulty::Standard;
    Challenge challenge=Challenge::None;

    void start();
    void enterSite(int site, Difficulty difficulty, Challenge replayChallenge);
    void checkpoint();
    void setScreen(Screen next);
    void say(std::string text, Confirmation next = Confirmation::None);
    void clearConfirmation();
    void advance();
    void navigate(Vec direction);
    void changeMenu(int offset);
    void selectRegion(int region);
    void practice(int step, Character character);
    void openSettings();
    void changeSetting(Setting setting, int amount);
    void persistOptions();
};

void keyboard(Game& game, SDL_Keycode key, SDL_Scancode scan=SDL_SCANCODE_UNKNOWN);
void controller(Game& game, Uint8 button);
Input pollInput(const Options& options, SDL_GameController* pad);
bool smoke(SDL_Renderer* renderer, View& view, Sound& sound, const std::filesystem::path& captures);
bool smokeStrikes(SDL_Renderer* renderer, View& view, Sound& sound, const std::filesystem::path& captures);
bool capturePromo(SDL_Renderer* renderer, View& view, const std::filesystem::path& captures);
bool runSelfTest();

} // namespace tideward
