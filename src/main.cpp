#include "game.hpp"
#include "input_bindings.hpp"
#include "sound.hpp"
#include "view.hpp"

#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace tideward {
namespace {

template <typename T, void (*Destroy)(T*)>
using Sdl = std::unique_ptr<T, decltype(Destroy)>;

constexpr float tick = 1.f / 120;
enum class Key { Up, Down, Left, Right, Confirm, Back, Heal, Light, Heavy, Dodge, Flare, Prev, Next, Blade, Coat, Fortify, Technique, RetrySave };
enum class Confirmation { None, NewExpedition, Quit };

std::filesystem::path savePath();

bool checkpointPresent(const std::filesystem::path& path) {
    if (path.empty()) return false;
    std::error_code error;
    const auto status=std::filesystem::symlink_status(path,error);
    return status.type()!=std::filesystem::file_type::not_found
        && error!=std::errc::no_such_file_or_directory;
}

bool backupCheckpoint(const std::filesystem::path& path) {
    for (int number=0;;++number) {
        auto backup=path;
        if (number>0) backup += "."+std::to_string(number);
        backup += ".bak";
        std::error_code error;
        const auto status=std::filesystem::symlink_status(backup,error);
        if (std::filesystem::exists(status)) continue;
        if (error && error!=std::errc::no_such_file_or_directory) return false;
        if (std::filesystem::copy_file(path,backup,std::filesystem::copy_options::none,error)) return true;
        if (error!=std::errc::file_exists) return false;
    }
}

class Game {
public:
    Game(View& view, Sound& sound, std::filesystem::path saveFile, SDL_Window* window = nullptr)
        : view(view), sound(sound), saveFile(std::move(saveFile)), window(window) {
        if (!this->saveFile.empty()) optionsFile=this->saveFile.parent_path()/"settings.dat";
        load(optionsFile,options);
        sound.volume(options.music,options.effects);
        if (window && options.fullscreen && SDL_SetWindowFullscreen(window,SDL_WINDOW_FULLSCREEN_DESKTOP)!=0)
            options.fullscreen=false;
        if (window) {
            if (!view.setVSync(options.vsync)) options.vsync=view.vsyncEnabled();
            if (!view.setIntegerScale(options.integerScale)) options.integerScale=false;
            SDL_SetWindowMinimumSize(window,options.integerScale ? width : 640,options.integerScale ? height : 360);
        }
        hasExpedition=load(this->saveFile,expedition);
        if (!hasExpedition && checkpointPresent(this->saveFile)) saveIssue=SaveIssue::Unreadable;
        selectRegion(expedition.activeRegion());
    }

    void key(Key key);
    void click(Vec point);
    void update(Input input);
    void draw();
    void toggleFullscreen();
    void requestQuit();
    bool bindKey(SDL_Scancode scan);
    bool bindButton(SDL_GameControllerButton button);
    const Options& preferences() const { return options; }
    const Battle* encounter() const { return battle.get(); }
    bool running = true;
    Screen screen = Screen::Title;

private:
    View& view;
    Sound& sound;
    std::filesystem::path saveFile;
    std::filesystem::path optionsFile;
    SDL_Window* window;
    Options options;
    Screen settingsReturn = Screen::Title;
    Expedition expedition;
    std::unique_ptr<Battle> battle;
    bool hasExpedition = false, choosingTraining = false, replay = false, awaitingBinding = false;
    Confirmation confirmation = Confirmation::None;
    SaveIssue saveIssue = SaveIssue::None;
    int selected = 1, menu = 0, lesson = -1;
    float time = 0, pulse = 0, noticeTime = 0, curtain = 0;
    std::string notice;
    Input actions;

    void start();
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

void Game::setScreen(Screen next) {
    clearConfirmation();
    if ((screen==Screen::Chart && next==Screen::Field) || (next==Screen::Chart && screen!=Screen::Chart)
        || next==Screen::Victory || next==Screen::Defeat) curtain=.24f;
    screen=next;
    menu=0;
    awaitingBinding=false;
    actions={};
    sound.intensity(next==Screen::Field,battle ? sites[battle->node].region : 0,
                    battle && battle->medusaPhase==3);
}

void Game::persistOptions() {
    if (!optionsFile.empty() && !save(optionsFile,options)) say("OPTIONS COULD NOT BE SAVED");
}

void Game::toggleFullscreen() {
    const bool full=!options.fullscreen;
    if (window && SDL_SetWindowFullscreen(window,full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0)!=0) {
        say("FULLSCREEN COULD NOT BE CHANGED");
        return;
    }
    options.fullscreen=full;
    persistOptions();
}

void Game::openSettings() {
    settingsReturn=screen;
    setScreen(Screen::Settings);
}

void Game::changeSetting(Setting setting, int amount) {
    switch (setting) {
    case Setting::Fullscreen:
        if (options.fullscreen!=(amount>0)) toggleFullscreen();
        return;
    case Setting::Music:
        options.music=std::clamp(options.music+amount,0,10);
        break;
    case Setting::Effects:
        options.effects=std::clamp(options.effects+amount,0,10);
        break;
    case Setting::Shake:
        options.shake=amount>0;
        break;
    case Setting::Gore:
        options.gore=amount>0;
        break;
    case Setting::Difficulty: {
        const int count=static_cast<int>(difficultyNames.size());
        options.difficulty=static_cast<Difficulty>((static_cast<int>(options.difficulty)+amount+count)%count);
        if (settingsReturn==Screen::Paused) say("DIFFICULTY APPLIES TO THE NEXT BATTLE");
        break;
    }
    case Setting::IntegerScale:
        if (window && !view.setIntegerScale(amount>0)) {
            say("INTEGER SCALING COULD NOT BE CHANGED");
            return;
        }
        options.integerScale=amount>0;
        if (window) SDL_SetWindowMinimumSize(window,options.integerScale ? width : 640,options.integerScale ? height : 360);
        break;
    case Setting::VSync:
        if (window && !view.setVSync(amount>0)) {
            say("VSYNC IS UNAVAILABLE WITH THIS RENDERER");
            return;
        }
        options.vsync=amount>0;
        break;
    case Setting::AccessibleColors:
        options.accessibleColors=amount>0;
        break;
    case Setting::Bindings:
        setScreen(Screen::Bindings);
        return;
    case Setting::Back:
        setScreen(settingsReturn);
        return;
    case Setting::Count:
        return;
    }
    sound.volume(options.music,options.effects);
    sound.play(Event::Select);
    persistOptions();
}

void Game::practice(int step, Character character) {
    lesson=step;
    replay=false;
    Expedition supplies;
    supplies.character=character;
    battle=std::make_unique<Battle>(1,supplies,options.difficulty);
    battle->flares=0;
    if (step>=3) {
        auto& sentry=battle->enemies.front().body;
        sentry.health=sentry.maxHealth=100;
        sentry.position={434,348};
    }
    pulse=0;
    setScreen(Screen::Field);
}

void Game::say(std::string text, Confirmation next) {
    confirmation=next;
    notice=std::move(text);
    noticeTime=2.7f;
}

void Game::clearConfirmation() {
    if (confirmation!=Confirmation::None) noticeTime=0;
    confirmation=Confirmation::None;
}

void Game::checkpoint() {
    hasExpedition=true;
    clearConfirmation();
    if (saveFile.empty() && window) {
        saveFile=savePath();
        if (checkpointPresent(saveFile)) saveIssue=SaveIssue::BackupFailed;
    }
    if ((saveIssue==SaveIssue::Unreadable || saveIssue==SaveIssue::BackupFailed)
        && checkpointPresent(saveFile) && !backupCheckpoint(saveFile)) {
        saveIssue=SaveIssue::BackupFailed;
        return;
    }
    saveIssue=!saveFile.empty() && save(saveFile,expedition) ? SaveIssue::None : SaveIssue::WriteFailed;
}

void Game::requestQuit() {
    if (canRetry(saveIssue) && confirmation!=Confirmation::Quit) {
        say("QUIT AGAIN TO DISCARD UNSAVED PROGRESS",Confirmation::Quit);
    } else {
        running=false;
    }
}

void Game::start() {
    if (selected==lanternNode) {
        if (expedition.deliverWarpstone()) {
            checkpoint();
            sound.play(Event::Win);
            setScreen(Screen::Ending);
        } else {
            say(expedition.warpstoneDelivered ? "THE BEACON IS LIT" : "RECOVER THE WARPSTONE FROM MEDUSA FIRST");
        }
        return;
    }
    const bool practiceCrossing=selected>0 && expedition.done(selected);
    if (!practiceCrossing && !expedition.reachable(selected)) {
        const auto& site=sites[selected];
        if (expedition.done(selected)) say("THIS AREA IS SECURED");
        else if (selected==finalNode) say(expedition.regionalBossesDefeated()
            ? "RECOVER ALL FOUR COURT KEYS" : "DEFEAT ALL FOUR REGION BOSSES FIRST");
        else if (site.region>expedition.activeRegion()) say("DEFEAT THE PREVIOUS CHAPTER BOSS FIRST");
        else if ((selected==floodgate || site.kind==Kind::Gauntlet) && expedition.tokens(site.region)<2)
            say(std::string("RECOVER TWO ")+regions[site.region].tokens+" FIRST");
        else say("SECURE A CONNECTED SITE FIRST");
        return;
    }
    lesson=-1;
    replay=practiceCrossing;
    Expedition supplies=expedition;
    if (replay) {
        supplies.health=supplies.maxHealth();
        supplies.flares=2;
    }
    battle=std::make_unique<Battle>(selected,supplies,options.difficulty);
    pulse=0;
    setScreen(Screen::Field);
}

void Game::selectRegion(int region) {
    const auto& chapter=regions[std::clamp(region,0,regionCount-1)];
    if (chapter.first==0 && expedition.carryingWarpstone()) {
        selected=lanternNode;
        return;
    }
    selected=chapter.first;
    const int last=chapter.mapEnd();
    for (int i=last;i>=chapter.first;i--) {
        if (expedition.reachable(i)) selected=i;
    }
    if (expedition.reachable(last)) selected=last;
    else if (expedition.reachable(chapter.last)) selected=chapter.last;
}

void Game::navigate(Vec direction) {
    const Vec origin=sites[selected].chart;
    int choice=selected;
    float closest=std::numeric_limits<float>::max();
    const auto& chapter=regions[sites[selected].region];
    for (int offsetIndex=0;offsetIndex<chapter.mapSiteCount();++offsetIndex) {
        const int i=chapter.mapSite(offsetIndex);
        if (i==selected) continue;
        const Vec offset=sites[i].chart-origin;
        const float forward=offset.x*direction.x+offset.y*direction.y;
        const float across=std::abs(offset.x*direction.y-offset.y*direction.x);
        if (forward<18) continue;
        const float score=length(offset)+across*2+across*across/forward;
        if (score<closest) {
            closest=score;
            choice=i;
        }
    }
    if (choice!=selected) sound.play(Event::Select);
    selected=choice;
}

void Game::changeMenu(int offset) {
    const int size=screen==Screen::Title ? (hasExpedition ? 5 : 4)
        : screen==Screen::CharacterSelect ? static_cast<int>(playableCharacters.size())
        : screen==Screen::Settings ? static_cast<int>(Setting::Count)
        : screen==Screen::Bindings ? static_cast<int>(bindingCount)+2
        : screen==Screen::Paused ? 3 : screen==Screen::Victory ? 1 : 2;
    if (size>1) {
        menu=(menu+offset+size)%size;
        clearConfirmation();
        sound.play(Event::Select);
    }
}

void Game::advance() {
    sound.play(Event::Select);
    switch (screen) {
    case Screen::Title:
        lesson=-1;
        if (menu==(hasExpedition ? 4 : 3)) {
            requestQuit();
        } else if (menu==(hasExpedition ? 3 : 2)) {
            openSettings();
        } else if (hasExpedition && menu==0) {
            selectRegion(expedition.carryingWarpstone() ? sites[lanternNode].region : expedition.activeRegion());
            setScreen(expedition.warpstoneDelivered ? Screen::Ending : Screen::Chart);
        } else {
            choosingTraining=menu==(hasExpedition ? 2 : 1);
            noticeTime=0;
            setScreen(Screen::CharacterSelect);
            if (choosingTraining) {
                const auto choice=std::find(playableCharacters.begin(),playableCharacters.end(),expedition.character);
                menu=static_cast<int>(choice-playableCharacters.begin());
            }
        }
        break;
    case Screen::CharacterSelect:
        if (choosingTraining) {
            practice(0,playableCharacters[menu]);
            break;
        }
        if (!hasExpedition && saveIssue==SaveIssue::None && checkpointPresent(saveFile))
            saveIssue=SaveIssue::Unreadable;
        if ((!hasExpedition && saveIssue!=SaveIssue::Unreadable) || confirmation==Confirmation::NewExpedition) {
            expedition={};
            expedition.character=playableCharacters[menu];
            selected=1;
            setScreen(Screen::Chart);
            checkpoint();
        } else {
            say(saveIssue==SaveIssue::Unreadable || saveIssue==SaveIssue::BackupFailed
                ? "CONFIRM AGAIN TO BACK UP THE OLD CHECKPOINT AND START OVER"
                : "CONFIRM AGAIN TO REPLACE YOUR EXPEDITION",Confirmation::NewExpedition);
        }
        break;
    case Screen::Chart:
        start();
        break;
    case Screen::Paused:
        if (menu==0) setScreen(Screen::Field);
        else if (menu==2) openSettings();
        else setScreen(lesson>=0 ? Screen::Title : Screen::Chart);
        break;
    case Screen::Defeat:
        if (menu==0) start();
        else setScreen(Screen::Chart);
        break;
    case Screen::Victory:
        if (lesson>=0) {
            lesson=-1;
            setScreen(Screen::Title);
            break;
        }
        if (replay) {
            replay=false;
            setScreen(Screen::Chart);
            break;
        }
        if (selected==finalNode) {
            selectRegion(sites[lanternNode].region);
            setScreen(Screen::Chart);
            break;
        }
        if (sites[selected].kind==Kind::Boss && sites[selected].region<regionCount-1) {
            selectRegion(sites[selected].region+1);
            setScreen(Screen::Chapter);
            break;
        }
        setScreen(Screen::Chart);
        if (battle->courtKey && expedition.reachable(finalNode)) {
            selectRegion(sites[finalNode].region);
            say("MEDUSA'S COURT IS OPEN");
            break;
        }
        for (const auto& pair : routes) {
            if (pair[0]==selected && expedition.reachable(pair[1])) {
                selected=pair[1];
                return;
            }
        }
        selectRegion(sites[selected].region);
        break;
    case Screen::Chapter:
        setScreen(Screen::Chart);
        break;
    case Screen::Ending:
        setScreen(Screen::Title);
        break;
    case Screen::Settings:
        if (menu==static_cast<int>(Setting::Fullscreen)) toggleFullscreen();
        else if (menu==static_cast<int>(Setting::Shake)) changeSetting(Setting::Shake,options.shake ? -1 : 1);
        else if (menu==static_cast<int>(Setting::Gore)) changeSetting(Setting::Gore,options.gore ? -1 : 1);
        else if (menu==static_cast<int>(Setting::IntegerScale)) changeSetting(Setting::IntegerScale,options.integerScale ? -1 : 1);
        else if (menu==static_cast<int>(Setting::VSync)) changeSetting(Setting::VSync,options.vsync ? -1 : 1);
        else if (menu==static_cast<int>(Setting::AccessibleColors)) changeSetting(Setting::AccessibleColors,options.accessibleColors ? -1 : 1);
        else changeSetting(static_cast<Setting>(menu),1);
        break;
    case Screen::Bindings:
        if (menu==static_cast<int>(bindingCount)+1) {
            setScreen(Screen::Settings);
            menu=static_cast<int>(Setting::Bindings);
        } else if (menu==static_cast<int>(bindingCount)) {
            options.keys={};
            options.buttons={};
            persistOptions();
        } else awaitingBinding=true;
        break;
    case Screen::Field:
        break;
    }
}

void Game::key(Key key) {
    if (key==Key::RetrySave) {
        if (canRetry(saveIssue)) {
            checkpoint();
            if (saveIssue==SaveIssue::None) say("CHECKPOINT SAVED");
        }
        return;
    }
    if (screen==Screen::Ending && key==Key::Next) {
        selectRegion(expedition.activeRegion());
        setScreen(Screen::Chart);
        sound.play(Event::Select);
        return;
    }
    if (key==Key::Back) {
        if (screen==Screen::Bindings) {
            if (awaitingBinding) awaitingBinding=false;
            else {
                setScreen(Screen::Settings);
                menu=static_cast<int>(Setting::Bindings);
            }
        } else if (screen==Screen::Settings) setScreen(settingsReturn);
        else if (screen==Screen::Field) setScreen(Screen::Paused);
        else if (screen==Screen::Paused) setScreen(Screen::Field);
        else if (screen==Screen::Chart || screen==Screen::Ending || screen==Screen::CharacterSelect) setScreen(Screen::Title);
        else if (screen==Screen::Victory || screen==Screen::Chapter) advance();
        else if (screen==Screen::Defeat) setScreen(Screen::Chart);
        return;
    }
    if (screen==Screen::Field) {
        if (key==Key::Light) actions.light=true;
        if (key==Key::Heavy) actions.heavy=true;
        if (key==Key::Dodge) actions.dodge=true;
        if (key==Key::Flare) actions.flare=true;
        return;
    }
    if (key==Key::Confirm) {
        advance();
        return;
    }
    if (screen==Screen::Settings && (key==Key::Left || key==Key::Right)) {
        if (menu<static_cast<int>(Setting::Bindings))
            changeSetting(static_cast<Setting>(menu),key==Key::Left ? -1 : 1);
        return;
    }
    if (screen==Screen::CharacterSelect && (key==Key::Left || key==Key::Right)) {
        changeMenu(key==Key::Left ? -1 : 1);
        return;
    }
    if (screen==Screen::Chart) {
        if (key==Key::Prev || key==Key::Next) {
            selectRegion(sites[selected].region+(key==Key::Next ? 1 : -1));
            sound.play(Event::Select);
        }
        if (key==Key::Up) navigate({0,-1});
        if (key==Key::Down) navigate({0,1});
        if (key==Key::Left) navigate({-1,0});
        if (key==Key::Right) navigate({1,0});
        if (key==Key::Heal) {
            if (expedition.recover()) {
                say("FIELD KIT USED");
                sound.play(Event::Flare);
                checkpoint();
            } else {
                say(expedition.health==expedition.maxHealth() ? "VITALITY IS FULL" : "FIELD KIT COSTS 2 SALVAGE");
            }
        }
        if (key==Key::Technique) {
            expedition.cycleTechnique();
            sound.play(Event::Select);
            checkpoint();
        }
        if (key==Key::Blade || key==Key::Coat || key==Key::Fortify) {
            const auto gear=key==Key::Blade ? Gear::Blade : key==Key::Coat ? Gear::Coat : Gear::Vitality;
            if (expedition.upgrade(gear)) {
                say(gear==Gear::Blade ? (castsSpells(expedition.character) ? "FOCUS ATTUNED" : "BLADE TEMPERED")
                    : gear==Gear::Coat ? "COAT REINFORCED" : "VITALITY FORTIFIED");
                sound.play(Event::Block);
                checkpoint();
            } else {
                const bool maxed=expedition.rank(gear)==maxUpgradeRank;
                say(!maxed ? "MORE SALVAGE NEEDED" : gear==Gear::Vitality ? "VITALITY FULLY FORTIFIED" : "GEAR FULLY UPGRADED");
            }
        }
    } else if (screen!=Screen::Chapter && screen!=Screen::Ending && (key==Key::Up || key==Key::Down))
        changeMenu(key==Key::Up ? -1 : 1);
}

void Game::click(Vec p) {
    const auto hit=[&](float x,float y,float w,float h) {
        return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h;
    };
    if (canRetry(saveIssue) && hit(layout::saveStatus.retryX,layout::saveStatus.y,layout::saveStatus.x+layout::saveStatus.width-layout::saveStatus.retryX,layout::saveStatus.height)) {
        key(Key::RetrySave);
    } else if (screen==Screen::Field) {
        key(Key::Light);
    } else if (screen==Screen::Title) {
        const int count=hasExpedition ? 5 : 4;
        for (int i=0;i<count;i++) if (hit(53,layout::title.menuY+i*layout::title.menuPitch,267,35)) {
            if (menu!=i) clearConfirmation();
            menu=i;
            advance();
            return;
        }
    } else if (screen==Screen::CharacterSelect) {
        for (int i=0;i<static_cast<int>(playableCharacters.size());i++) {
            if (!hit(layout::characters.x+i*layout::characters.pitch,layout::characters.y,layout::characters.width,layout::characters.height)) continue;
            if (menu!=i) changeMenu(i-menu);
            advance();
            return;
        }
        if (hit(layout::characters.x,layout::characters.backY,layout::characters.backWidth,35)) key(Key::Back);
    } else if (screen==Screen::Settings) {
        for (int i=0;i<static_cast<int>(Setting::Count);i++) {
            if (!hit(235,layout::settings.rowY+i*layout::settings.rowPitch,490,layout::settings.rowHeight)) continue;
            menu=i;
            if (i==static_cast<int>(Setting::Music) || i==static_cast<int>(Setting::Effects))
                changeSetting(static_cast<Setting>(i),p.x<627 ? -1 : 1);
            else advance();
            return;
        }
    } else if (screen==Screen::Bindings && !awaitingBinding) {
        for (int i=0;i<static_cast<int>(bindingCount)+2;i++) {
            if (!hit(235,layout::settings.rowY+i*layout::settings.rowPitch,490,layout::settings.rowHeight)) continue;
            menu=i;
            advance();
            return;
        }
    } else if (screen==Screen::Chart) {
        for (int i=0;i<regionCount;i++) {
            if (hit(layout::chart.tabX+i*layout::chart.tabWidth,93,layout::chart.tabWidth-6,29)) {
                selectRegion(i);
                sound.play(Event::Select);
                return;
            }
        }
        const auto& chapter=regions[sites[selected].region];
        for (int offset=0;offset<chapter.mapSiteCount();++offset) {
            const int i=chapter.mapSite(offset);
            const auto point=sites[i].chart;
            const float nameWidth=std::strlen(sites[i].name)*6.f+12.f;
            if (length(point-p)<22 || hit(point.x-nameWidth/2,point.y+23,nameWidth,14)) {
                if (selected!=i) sound.play(Event::Select);
                selected=i;
                return;
            }
        }
        if (hit(layout::chart.buttonX,layout::chart.crossY,layout::chart.buttonWidth,35)) advance();
        else if (hit(layout::chart.buttonX,layout::chart.bladeY,layout::chart.buttonWidth,layout::chart.gearHeight)) key(Key::Blade);
        else if (hit(layout::chart.buttonX,layout::chart.coatY,layout::chart.buttonWidth,layout::chart.gearHeight)) key(Key::Coat);
        else if (hit(layout::chart.buttonX,layout::chart.fortifyY,layout::chart.buttonWidth,layout::chart.fortifyHeight)) key(Key::Fortify);
        else if (hit(285,484,174,35)) key(Key::Heal);
        else if (hit(25,layout::chart.techniqueY-3,550,16)) key(Key::Technique);
    } else if (screen==Screen::Paused || screen==Screen::Victory || screen==Screen::Defeat) {
        if (hit(320,256,320,35)) {
            menu=0;
            advance();
        } else if (screen!=Screen::Victory && hit(320,301,320,35)) {
            menu=1;
            advance();
        } else if (screen==Screen::Paused && hit(320,346,320,35)) {
            menu=2;
            advance();
        }
    } else if (screen==Screen::Ending) {
        if (hit(61,332,200,35)) advance();
        else if (hit(276,332,250,35)) key(Key::Next);
    } else if (screen==Screen::Chapter && hit(61,332,260,35)) {
        advance();
    }
}

void Game::update(Input input) {
    time+=tick;
    curtain=std::max(0.f,curtain-tick);
    noticeTime=std::max(0.f,noticeTime-tick);
    if (noticeTime==0) confirmation=Confirmation::None;
    if (screen!=Screen::Field || !battle) return;
    input.light=actions.light;
    input.heavy=actions.heavy;
    input.dodge=actions.dodge;
    input.flare=actions.flare;
    actions={};
    pulse=std::max(0.f,pulse-tick*1.15f);
    battle->update(tick,input);
    if (lesson==0 && length(battle->player.position-Vec{275,348})>=34) lesson=1;
    for (Event event : battle->events) {
        sound.play(!options.gore && event==Event::Finish ? Event::HeavyHit : event);
        if (event==Event::BossPhase && battle->medusaPhase==3)
            sound.intensity(true,sites[battle->node].region,true);
        if (event==Event::Flare) pulse=.92f;
        if (lesson==1 && event==Event::Parry) lesson=2;
        if (lesson==2 && event==Event::Riposte) {
            practice(3,battle->character);
            return;
        }
    }
    if (lesson>=0) {
        if (lesson==2 && battle->riposte==0 && !battle->player.charged) lesson=1;
        if (lesson==3 && battle->bestChain>=3) lesson=4;
        if (battle->aftermath>=.80f) {
            if (battle->won && lesson==4) setScreen(Screen::Victory);
            else practice(lesson==2 ? 1 : lesson,battle->character);
        }
        return;
    }
    if (!replay && std::find(battle->events.begin(), battle->events.end(), Event::Win)!=battle->events.end()) {
        expedition.complete(battle->node,static_cast<int>(std::ceil(battle->player.health)),battle->flares,battle->drakeIntercepted);
        checkpoint();
    }
    if (battle->aftermath>=.80f) setScreen(battle->won ? Screen::Victory : Screen::Defeat);
}

void Game::draw() {
    view.draw(screen,expedition,selected,menu,hasExpedition,battle.get(),options,lesson,replay,time,pulse,
              noticeTime>0 ? notice : "",saveIssue,window ? curtain/.24f : 0,awaitingBinding);
}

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

void keyboard(Game& game, SDL_Keycode key, SDL_Scancode scan=SDL_SCANCODE_UNKNOWN) {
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
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: game.key(Key::RetrySave); break;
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

bool screenshot(SDL_Renderer* renderer, const std::filesystem::path& path) {
    Sdl<SDL_Surface, SDL_FreeSurface> surface(
        SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
    return surface && SDL_RenderReadPixels(renderer,nullptr,surface->format->format,surface->pixels,surface->pitch)==0
        && SDL_SaveBMP(surface.get(),path.string().c_str())==0;
}

struct TestFolder {
    std::filesystem::path path;
    TestFolder() {
        std::error_code error;
        const auto base=std::filesystem::temp_directory_path(error);
        if (error) return;
        const auto now=std::chrono::steady_clock::now().time_since_epoch().count();
        const auto candidate=base/("tideward-test-"+std::to_string(now));
        if (std::filesystem::create_directory(candidate,error)) path=candidate;
    }
    ~TestFolder() {
        if (path.empty()) return;
        std::error_code ignored;
        std::filesystem::remove_all(path,ignored);
    }
};

bool smokeCheckpointRecovery(SDL_Renderer* renderer, View& view, Sound& sound,
                             const std::filesystem::path& directory, const std::filesystem::path& captures) {
    const auto write=[](const std::filesystem::path& path, const char* data) {
        std::ofstream file(path,std::ios::binary);
        file << data;
        file.close();
        return static_cast<bool>(file);
    };
    const auto read=[](const std::filesystem::path& path) {
        std::ifstream file(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>());
    };
    const auto unreadable=directory/"unreadable.dat";
    const auto backup=directory/"unreadable.dat.1.bak";
    const auto olderBackup=directory/"unreadable.dat.bak";
    const char* unknown="TIDEWARD-99\nfuture checkpoint\n";
    if (!write(unreadable,unknown) || !write(olderBackup,"older checkpoint")) return false;
    Game recovery(view,sound,unreadable);
    recovery.draw();
    if (!captures.empty() && !screenshot(renderer,captures/"checkpoint-unreadable.bmp")) return false;
    recovery.key(Key::Confirm);
    recovery.key(Key::Confirm);
    if (recovery.screen!=Screen::CharacterSelect || read(unreadable)!=unknown || std::filesystem::exists(backup))
        return false;
    recovery.key(Key::Back);
    recovery.key(Key::Confirm);
    recovery.key(Key::Confirm);
    recovery.key(Key::Confirm);
    Expedition saved;
    if (recovery.screen!=Screen::Chart || !load(unreadable,saved) || saved.crossings!=0
        || read(backup)!=unknown || read(olderBackup)!="older checkpoint") return false;

    const auto blocked=directory/"blocked.dat";
    if (!std::filesystem::create_directory(blocked)) return false;
    Game backupFailure(view,sound,blocked);
    backupFailure.key(Key::Confirm);
    backupFailure.key(Key::Confirm);
    if (backupFailure.screen!=Screen::CharacterSelect) return false;
    backupFailure.key(Key::Confirm);
    if (backupFailure.screen!=Screen::Chart || !std::filesystem::is_directory(blocked)
        || std::filesystem::exists(directory/"blocked.dat.bak")) return false;
    if (!std::filesystem::remove(blocked)) return false;
    controller(backupFailure,SDL_CONTROLLER_BUTTON_LEFTSTICK);
    if (!load(blocked,saved) || saved.crossings!=0) return false;

    const auto storage=directory/"storage";
    const auto offline=directory/"offline";
    if (!std::filesystem::create_directory(storage)) return false;
    const auto checkpoint=storage/"expedition.dat";
    Expedition progress;
    for (const int node : {1,4,2}) progress.complete(node,100,2);
    if (!save(checkpoint,progress)) return false;
    Game retry(view,sound,checkpoint);
    retry.key(Key::Confirm);
    std::filesystem::rename(storage,offline);
    retry.key(Key::Blade);
    if (!load(offline/"expedition.dat",saved) || saved.blade!=0) return false;
    for (int i=0;i<120*4;++i) retry.update({});
    retry.draw();
    if (!captures.empty() && !screenshot(renderer,captures/"checkpoint-retry.bmp")) return false;
    retry.requestQuit();
    if (!retry.running) return false;
    std::filesystem::rename(offline,storage);
    retry.click({layout::saveStatus.retryX+10,layout::saveStatus.y+10});
    if (!load(checkpoint,saved) || saved.blade!=1 || saved.crossings!=progress.crossings
        || saved.salvage!=progress.salvage-5) return false;
    retry.requestQuit();
    return !retry.running;
}

Input spar(Game& game) {
    const auto& battle=*game.encounter();
    const auto& player=battle.player;
    Input input;
    if (battle.collecting()) {
        const auto target=battle.warpstonePickup ? *battle.warpstonePickup
            : battle.keyPickup ? *battle.keyPickup : battle.pickups.front().position;
        input.move=unit(target-player.position);
        return input;
    }
    for (const auto& surge : battle.surges) {
        const Vec offset=player.position-surge.position;
        const float until=surge.warning()-surge.age;
        if (until<.71f && until>0 && surge.gap(player.position)<surge.radius+5) {
            if (surge.beam()) {
                const Vec side{-surge.aim.y,surge.aim.x};
                input.move=side*((offset.x*side.x+offset.y*side.y)<0 ? -1.f : 1.f);
            } else if (surge.kind==TerrainHazard::Current) {
                if (surge.vertical) input.move={offset.x<0 ? -1.f : 1.f,0};
                else input.move={0,offset.y<0 ? -1.f : 1.f};
            } else input.move=length(offset)>3 ? unit(offset) : Vec{-1,0};
            if ((player.position.x<170 && input.move.x<0) || (player.position.x>790 && input.move.x>0))
                input.move.x=-input.move.x;
            if ((player.position.y<300 && input.move.y<0) || (player.position.y>398 && input.move.y>0))
                input.move.y=-input.move.y;
            if (until<.25f) game.key(Key::Dodge);
            return input;
        }
    }
    if (battle.node==finalNode && player.action==Action::Idle) {
        for (const auto& pickup : battle.pickups) {
            const auto need=pickup.kind==Power::Vitality ? player.health<66
                : pickup.kind==Power::Stamina ? battle.stamina<35 : true;
            if (need && length(pickup.position-player.position)<205) {
                input.move=unit(pickup.position-player.position);
                return input;
            }
        }
    }
    const Enemy* closest=nullptr;
    float distance=std::numeric_limits<float>::max();
    for (const auto& enemy : battle.enemies) {
        const float gap=length(enemy.body.position-player.position);
        if (enemy.body.health>0 && gap<distance) {
            distance=gap;
            closest=&enemy;
        }
    }
    if (!closest || player.action!=Action::Idle) return input;
    if (airborne(closest->body.action)) {
        if (closest->body.action==Action::Dive && distance<DrakeDive::radius+10)
            input.move={closest->body.position.x<480 ? 1.f : -1.f,0};
        return input;
    }
    if (closest->body.action==Action::Windup || closest->body.action==Action::Strike) {
        if (battle.character==Character::Wizard && distance>closest->body.warningReach+12 && distance<230
            && battle.stamina>=28) {
            game.key(Key::Heavy);
            return input;
        }
        const bool timeParry=closest->type==EnemyType::Medusa || closest->type==EnemyType::Drake;
        input.guard=!timeParry || closest->body.windup>.77f;
        return input;
    }
    const bool wizard=battle.character==Character::Wizard;
    if (distance>(wizard ? 181.f : 89.f)) input.move=unit(closest->body.position-player.position);
    else if (battle.stamina>=31) game.key(Key::Heavy);
    else if (battle.stamina>=18 && distance<(wizard ? 179.f : 72.f)
        && closest->type!=EnemyType::Bulwark && closest->type!=EnemyType::Charger) game.key(Key::Light);
    if (battle.flares>0 && distance<105 && (sites[battle.node].kind==Kind::Boss || player.health<28))
        game.key(Key::Flare);
    return input;
}

bool sampleReplays(View& view, Sound& sound, const std::filesystem::path& directory,
                   const std::filesystem::path& captures) {
    const auto path=directory/"balance.dat";
    Expedition supplies;
    for (int pass=0;pass<regionCount;++pass) {
        for (int node=1;node<nodeCount;++node) {
            if (!supplies.done(node) && supplies.reachable(node)) supplies.complete(node,100,2);
        }
    }
    if (supplies.crossings!=nodeCount-1 || !supplies.upgrade(Gear::Blade) || !supplies.upgrade(Gear::Coat)) return false;
    supplies.drakeDrivenOff=true;
    std::ofstream report(captures/"replay-results.tsv");
    if (!report) return false;
    report << "site\tcharacter\tresult\tseconds\tdamage\tparries\tbest_chain\tflares_left\n"
           << std::fixed << std::setprecision(2);
    constexpr std::array names{"KNIGHT","WAR PRINCESS","WIZARD","SORCERESS"};
    for (const auto character : playableCharacters) {
        supplies.character=character;
        if (!save(path,supplies)) return false;
        for (int node=1;node<nodeCount;++node) {
            Game match(view,sound,path);
            match.key(Key::Confirm);
            match.click({static_cast<float>(layout::chart.tabX+sites[node].region*layout::chart.tabWidth+20),107});
            match.click(sites[node].chart);
            match.key(Key::Confirm);
            if (match.screen!=Screen::Field || match.encounter()->node!=node) return false;
            for (int i=0;i<120*90 && match.screen==Screen::Field;++i) match.update(spar(match));
            const auto& battle=*match.encounter();
            report << sites[node].name << '\t' << names[static_cast<std::size_t>(character)] << '\t'
                   << (battle.won ? "CLEARED" : battle.lost ? "DEFEATED" : "TIMEOUT") << '\t'
                   << battle.time << '\t' << battle.damageTaken << '\t' << battle.parries << '\t'
                   << battle.bestChain << '\t' << battle.flares << '\n';
        }
    }
    report.close();
    return static_cast<bool>(report);
}

bool smoke(SDL_Renderer* renderer, View& view, Sound& sound, const std::filesystem::path& captures) {
    const TestFolder folder;
    if (folder.path.empty()) return false;
    if (!smokeCheckpointRecovery(renderer,view,sound,folder.path,captures)) {
        std::fputs("Checkpoint recovery smoke check failed.\n",stderr);
        return false;
    }
    const auto checkpoint=folder.path/"expedition.dat";
    const auto frame=[&](const char* name) { return captures.empty() || screenshot(renderer,captures/name); };
    for (const auto character : {Character::Wizard,Character::Sorceress}) {
        const bool wizard=character==Character::Wizard;
        const auto casterPath=folder.path/(wizard ? "wizard.dat" : "sorceress.dat");
        Game caster(view,sound,casterPath);
        keyboard(caster,SDLK_RETURN);
        if (caster.screen!=Screen::CharacterSelect) return false;
        if (wizard) {
            keyboard(caster,SDLK_RIGHT);
            controller(caster,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
            controller(caster,SDL_CONTROLLER_BUTTON_A);
        } else {
            caster.click({layout::characters.x+3*layout::characters.pitch+20,layout::characters.y+20});
        }
        Expedition saved;
        if (caster.screen!=Screen::Chart || !load(casterPath,saved) || saved.character!=character) return false;
        Game continued(view,sound,casterPath);
        continued.key(Key::Confirm);
        continued.key(Key::Confirm);
        if (continued.screen!=Screen::Field || continued.encounter()->character!=character) return false;
        for (const auto action : {Action::Light,Action::Heavy}) {
            const auto* profile=attackProfile(action,character);
            continued.key(profile->heavy ? Key::Heavy : Key::Light);
            for (int i=0;i<120 && continued.encounter()->player.timer<profile->impact;i++) continued.update({});
            if (continued.encounter()->player.action!=action) return false;
            continued.draw();
            if (!frame(wizard ? (profile->heavy ? "wizard-lightning.bmp" : "wizard-frost.bmp")
                             : (profile->heavy ? "sorceress-ring.bmp" : "sorceress-flame.bmp"))) return false;
            for (int i=0;i<120 && continued.encounter()->player.action!=Action::Idle;i++) continued.update({});
        }
        if (wizard) {
            continued.key(Key::Dodge);
            Input retreat;
            retreat.move={-1,0};
            for (int i=0;i<18;i++) continued.update(retreat);
            const auto& battle=*continued.encounter();
            if (battle.player.action!=Action::Dodge
                || std::none_of(battle.particles.begin(),battle.particles.end(),[](const Particle& particle) {
                    return particle.kind==Debris::Dust;
                })) return false;
            continued.draw();
            if (!frame("dodge-dust.bmp")) return false;
            if (!captures.empty()) {
                for (int i=0;i<360 && continued.encounter()->time<2.72f;++i) continued.update({});
                continued.draw();
                if (!frame("coastal-storm.bmp")) return false;
            }
        }

        caster.key(Key::Back);
        caster.click({65,layout::title.menuY+2*layout::title.menuPitch+16});
        if (caster.screen!=Screen::CharacterSelect) return false;
        caster.key(Key::Confirm);
        if (caster.screen!=Screen::Field || caster.encounter()->character!=character) return false;
        for (int i=0;i<120*15 && caster.screen==Screen::Field;i++) {
            const auto& battle=*caster.encounter();
            const auto& enemy=battle.enemies.front().body;
            const float gap=length(enemy.position-battle.player.position);
            Input input;
            if (enemy.maxHealth==100) {
                if (battle.canLink()) caster.key(battle.chainHits==1 ? Key::Light : Key::Heavy);
                else if (battle.player.action==Action::Idle && gap<72)
                    caster.key(battle.bestChain>=3 ? Key::Heavy : Key::Light);
                else if (gap>=72) input.move=unit(enemy.position-battle.player.position);
            } else if (battle.riposte>0) caster.key(Key::Heavy);
            else if (enemy.action==Action::Windup) input.guard=enemy.windup>=.77f;
            else if (gap>55) input.move=unit(enemy.position-battle.player.position);
            caster.update(input);
        }
        if (caster.screen!=Screen::Victory || caster.encounter()->bestChain!=3
            || !load(casterPath,saved) || saved.crossings!=0) return false;
    }
    Game game(view,sound,checkpoint);
    game.draw();
    if (!frame("title.bmp")) return false;
    game.click({65,layout::title.menuY+2*layout::title.menuPitch+16});
    if (game.screen!=Screen::Settings) return false;
    game.key(Key::Left);
    game.click({270,layout::settings.rowY+static_cast<int>(Setting::Gore)*layout::settings.rowPitch+15});
    Options persisted;
    if (!load(folder.path/"settings.dat",persisted) || persisted.music!=7 || persisted.gore) return false;
    game.draw();
    if (!frame("options.bmp")) return false;
    game.key(Key::Confirm);
    game.click({270,layout::settings.rowY+static_cast<int>(Setting::Bindings)*layout::settings.rowPitch+13});
    if (game.screen!=Screen::Bindings) return false;
    game.key(Key::Confirm);
    keyboard(game,SDLK_z,SDL_SCANCODE_Z);
    game.key(Key::Confirm);
    controller(game,SDL_CONTROLLER_BUTTON_Y);
    if (!load(folder.path/"settings.dat",persisted) || boundKey(persisted,Binding::Light)!=SDL_SCANCODE_Z
        || boundButton(persisted,Binding::Light)!=SDL_CONTROLLER_BUTTON_Y
        || boundButton(persisted,Binding::Heavy)!=SDL_CONTROLLER_BUTTON_X) return false;
    game.draw();
    if (!frame("control-remap.bmp")) return false;
    game.key(Key::Back);
    game.key(Key::Back);
    game.click({65,layout::title.menuY+layout::title.menuPitch+16});
    if (game.screen!=Screen::CharacterSelect) return false;
    keyboard(game,SDLK_RETURN);
    if (game.screen!=Screen::Field || game.encounter()->character!=Character::Knight) return false;
    keyboard(game,SDLK_j,SDL_SCANCODE_J);
    game.update({});
    if (game.encounter()->player.action!=Action::Idle) return false;
    keyboard(game,SDLK_z,SDL_SCANCODE_Z);
    game.update({});
    if (game.encounter()->player.action!=Action::Light) return false;
    for (int i=0;i<60 && game.encounter()->player.action!=Action::Idle;++i) game.update({});
    controller(game,SDL_CONTROLLER_BUTTON_Y);
    game.update({});
    if (game.encounter()->player.action!=Action::Light) return false;
    for (int i=0;i<60 && game.encounter()->player.action!=Action::Idle;++i) game.update({});
    game.draw();
    if (!frame("training.bmp")) return false;
    Input guard;
    guard.guard=true;
    for (int i=0;i<10;i++) game.update(guard);
    if (game.encounter()->player.shieldRaise!=1) return false;
    game.draw();
    if (!frame("raised-shield.bmp")) return false;
    bool showedRiposte=false, showedCrosscut=false, showedFinisher=false;
    for (int i=0;i<120*15 && game.screen==Screen::Field;i++) {
        const auto& battle=*game.encounter();
        const auto& enemy=battle.enemies.front().body;
        Input input;
        if (enemy.maxHealth==100) {
            const auto pose=battle.player.action;
            bool* shown=pose==Action::Crosscut ? &showedCrosscut : pose==Action::Finisher ? &showedFinisher : nullptr;
            if (shown && !*shown && battle.player.timer>=attackProfile(pose)->impact) {
                if (!captures.empty()) {
                    game.draw();
                    if (!frame(pose==Action::Crosscut ? "crosscut.bmp" : "chain-finisher.bmp")) return false;
                    if (pose==Action::Finisher) {
                        Options clean;
                        clean.gore=false;
                        view.draw(Screen::Field,{},1,0,false,&battle,clean,3,false,0,0,"",SaveIssue::None);
                        if (!frame("clean-hit-flash.bmp")) return false;
                    }
                }
                *shown=true;
            }
            const float gap=length(enemy.position-battle.player.position);
            if (battle.canLink()) game.key(battle.chainHits==1 ? Key::Light : Key::Heavy);
            else if (battle.player.action==Action::Idle && gap<68) game.key(battle.bestChain>=3 ? Key::Heavy : Key::Light);
            else if (gap>=68) input.move=unit(enemy.position-battle.player.position);
        } else if (battle.riposte>0) {
            if (!showedRiposte) {
                game.draw();
                if (!frame("riposte.bmp")) return false;
                showedRiposte=true;
            }
            game.key(Key::Heavy);
        } else if (enemy.action==Action::Windup) input.guard=enemy.windup>=.77f;
        else if (length(enemy.position-battle.player.position)>55) input.move=unit(enemy.position-battle.player.position);
        game.update(input);
    }
    if (game.screen!=Screen::Victory || !showedRiposte || !showedCrosscut || !showedFinisher
        || std::filesystem::exists(checkpoint)
        || game.encounter()->bestChain!=3) return false;
    game.draw();
    if (!frame("chain.bmp")) return false;
    game.key(Key::Confirm);
    game.key(Key::Confirm);
    if (game.screen!=Screen::CharacterSelect || std::filesystem::exists(checkpoint)) return false;
    controller(game,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    game.draw();
    if (!frame("character-select.bmp")) return false;
    const Vec princessCard{layout::characters.x+layout::characters.pitch+20,layout::characters.y+20};
    game.click(princessCard);
    if (game.screen!=Screen::Chart) return false;
    Expedition starting;
    if (!load(checkpoint,starting) || starting.character!=Character::WarPrincess) return false;
    game.draw();
    if (!frame("chart.bmp")) return false;
    game.click(sites[lanternNode].chart);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Chart || !load(checkpoint,starting) || starting.crossings!=0
        || starting.warpstoneDelivered) return false;
    game.draw();
    if (!frame("lantern-locked.bmp")) return false;
    game.click(sites[1].chart);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Field || game.encounter()->character!=Character::WarPrincess) return false;
    game.draw();
    if (!frame("war-princess.bmp")) return false;
    for (int i=0;i<88;i++) {
        Input input;
        input.move={1,0};
        game.update(input);
    }
    game.key(Key::Heavy);
    for (int i=0;i<42;i++) game.update({});
    game.draw();
    if (!frame("field.bmp")) return false;
    game.key(Key::Back);
    if (game.screen!=Screen::Paused) return false;
    game.draw();
    if (!frame("paused.bmp")) return false;
    game.key(Key::Back);
    bool capturedFinish=false;
    bool capturedMedusaPhase=false;
    bool capturedKey=false;
    bool capturedWarpstone=false;
    bool capturedCinderImpact=false;
    bool capturedWindup=false, capturedDive=false, capturedLanding=false, capturedRetreat=false;
    std::array<bool,static_cast<std::size_t>(TerrainHazard::Fire)+1> capturedHazard{};
    bool capturedOverlappingHazards=false;
    std::array<bool,3> capturedVariants{};
    const auto finish=[&](Game& crossing) {
        for (int i=0;i<120*100 && crossing.screen==Screen::Field;i++) {
            crossing.update(spar(crossing));
            const auto& battle=*crossing.encounter();
            if (!captures.empty()) {
                constexpr std::array variants{EnemyType::Charger,EnemyType::Stalker,EnemyType::Caller};
                constexpr std::array variantFrames{"shell-charger.bmp","reef-stalker.bmp","brine-caller.bmp"};
                for (std::size_t i=0;i<variants.size();++i) {
                    if (capturedVariants[i]) continue;
                    const auto ready=std::any_of(battle.enemies.begin(),battle.enemies.end(),[&](const Enemy& enemy) {
                        return enemy.type==variants[i] && enemy.body.health>0
                            && (enemy.type==EnemyType::Stalker
                                || enemy.body.action==Action::Breathe || enemy.body.windup>.4f);
                    });
                    if (ready) {
                        crossing.draw();
                        if (!frame(variantFrames[i])) return false;
                        capturedVariants[i]=true;
                    }
                }
                if (battle.node==finalNode && !capturedOverlappingHazards) {
                    const auto incoming=[&](TerrainHazard kind) {
                        return std::any_of(battle.surges.begin(),battle.surges.end(),[&](const Surge& surge) {
                            return surge.kind==kind && surge.age>=.15f && surge.age<surge.warning();
                        });
                    };
                    if (incoming(TerrainHazard::Gaze) && incoming(TerrainHazard::Cinders)) {
                        crossing.draw();
                        if (!frame("medusa-overlap.bmp")) return false;
                        Options accessible;
                        accessible.accessibleColors=true;
                        Expedition progress;
                        progress.crossings=nodeCount-2;
                        view.draw(Screen::Field,progress,battle.node,0,true,&battle,accessible,-1,false,0,0,"",SaveIssue::None);
                        if (!frame("accessible-hazards.bmp")) return false;
                        capturedOverlappingHazards=true;
                    }
                }
                if (!capturedDive && battle.drakeIntercepted && battle.enemies.front().body.action==Action::Dive
                    && battle.enemies.front().body.timer>.27f) {
                    crossing.draw();
                    if (!frame("drake-dive.bmp")) return false;
                    capturedDive=true;
                }
                if (!capturedRetreat && battle.drakeIntercepted && battle.enemies.front().body.action==Action::Landed
                    && battle.enemies.front().body.timer>DrakeDive::recovery-DrakeDive::leapBack*.5f) {
                    crossing.draw();
                    if (!frame("drake-retreat.bmp")) return false;
                    capturedRetreat=true;
                }
                if (!capturedLanding && battle.drakeIntercepted && battle.enemies.front().body.action==Action::Landed
                    && battle.enemies.front().body.timer>.10f) {
                    crossing.draw();
                    if (!frame("drake-landing-dust.bmp")) return false;
                    capturedLanding=true;
                }
                if (!capturedWindup && std::any_of(battle.enemies.begin(),battle.enemies.end(),[](const Enemy& enemy) {
                    return enemy.body.action==Action::Windup && enemy.body.windup>.72f && enemy.body.health>0;
                })) {
                    crossing.draw();
                    if (!frame("melee-warning.bmp")) return false;
                    capturedWindup=true;
                }
                constexpr std::array hazardFrames{"","flood-warning.bmp","cinder-warning.bmp",
                                                  "current-warning.bmp","gaze-warning.bmp","fire-warning.bmp"};
                for (const auto& surge : battle.surges) {
                    const auto kind=static_cast<std::size_t>(surge.kind);
                    if (!capturedCinderImpact && surge.kind==TerrainHazard::Cinders
                        && surge.age>=surge.warning()+.05f) {
                        crossing.draw();
                        if (!frame("cinder-impact.bmp")) return false;
                        capturedCinderImpact=true;
                    }
                    if (!capturedHazard[kind] && surge.age>=.65f*surge.warning() && surge.age<surge.warning()) {
                        crossing.draw();
                        if (!frame(hazardFrames[kind])) return false;
                        capturedHazard[kind]=true;
                    }
                }
            }
            if (battle.keyPickup && !capturedKey) {
                Expedition progress;
                if (!battle.collecting() || !load(checkpoint,progress) || progress.done(battle.node)) return false;
                crossing.draw();
                if (!frame("court-key.bmp")) return false;
                capturedKey=true;
            }
            if (battle.node==finalNode && battle.medusaPhase==3 && !capturedMedusaPhase) {
                crossing.draw();
                if (!frame("medusa-phase-three.bmp")) return false;
                capturedMedusaPhase=true;
            }
            if (battle.warpstonePickup && !capturedWarpstone) {
                Expedition progress;
                if (!load(checkpoint,progress) || progress.done(finalNode) || !battle.collecting()) return false;
                crossing.draw();
                if (!frame("warpstone-pickup.bmp")) return false;
                capturedWarpstone=true;
            }
            if (battle.node==1 && !capturedFinish && battle.aftermath>=.27f) {
                if (battle.enemies.front().body.death!=Death::Cleave) return false;
                crossing.draw();
                if (!frame("finisher.bmp")) return false;
                if (!captures.empty()) {
                    Options clean;
                    clean.gore=false;
                    view.draw(Screen::Field,{},1,0,true,&battle,clean,-1,false,0,0,"",SaveIssue::None);
                    if (!frame("clean-finisher.bmp")) return false;
                }
                capturedFinish=true;
            }
        }
        if (crossing.screen==Screen::Victory) return crossing.encounter()->collectiblesRemaining()==0;
        const auto& battle=*crossing.encounter();
        std::fprintf(stderr,"Crossing %d failed on wave %d at %.1f seconds (%.0f vitality).\n",
                     battle.node,battle.wave,battle.time,battle.player.health);
        return false;
    };
    if (!finish(game) || !capturedFinish) return false;
    game.draw();
    if (!frame("result.bmp")) return false;
    game.key(Key::Confirm);
    Game continued(view,sound,checkpoint);
    continued.key(Key::Confirm);
    if (continued.screen!=Screen::Chart) return false;
    continued.key(Key::Confirm);
    if (continued.screen!=Screen::Field || continued.encounter()->character!=Character::WarPrincess) return false;
    const auto cross=[&](int node) {
        if (game.screen!=Screen::Chart) return false;
        Expedition state;
        if (!load(checkpoint,state)) return false;
        if (state.blade==0 && state.salvage>=5) game.key(Key::Blade);
        else if (state.coat==0 && state.salvage>=7) game.key(Key::Coat);
        else if (state.blade==1 && state.salvage>=10) game.key(Key::Blade);
        if (state.health<76 && state.salvage>=2) game.key(Key::Heal);
        game.click(sites[node].chart);
        game.key(Key::Confirm);
        if (game.screen!=Screen::Field || game.encounter()->node!=node) return false;
        if (sites[node].kind==Kind::Boss) {
            for (int i=0;i<558 && game.screen==Screen::Field;i++) {
                game.update(spar(game));
                if (i==29 && !captures.empty()) {
                    game.draw();
                    const auto filename="boss-"+std::to_string(node)+"-opening.bmp";
                    if (!frame(filename.c_str())) return false;
                }
            }
            game.draw();
            const char* name=node==floodgate ? "floodgate.bmp" : node==tideheart ? "tideheart.bmp"
                : node==mirrorWarden ? "warden.bmp" : node==finalNode ? "medusa.bmp" : "regent.bmp";
            if (!frame(name)) return false;
        }
        if (!finish(game)) return false;
        if (node==finalNode) {
            game.draw();
            if (!frame("warpstone-recovered.bmp")) return false;
        }
        game.key(Key::Confirm);
        return true;
    };
    for (const int node : {4,2,5,floodgate,9,12,10,13,16,17,18,21,19,22,25,tideheart,27,30,28,31,34,mirrorWarden}) {
        if (node==9 || node==18 || node==27) {
            if (game.screen!=Screen::Chapter) return false;
            game.draw();
            if (!frame(node==9 ? "ashen-chapter.bmp" : node==18 ? "deep-chapter.bmp" : "ivory-chapter.bmp")) return false;
            game.key(Key::Confirm);
            game.draw();
            if (!frame(node==9 ? "ashen-chart.bmp" : node==18 ? "deep-chart.bmp" : "ivory-chart.bmp")) return false;
        }
        if (!cross(node)) return false;
    }
    if (game.screen!=Screen::Chart) return false;
    game.click(sites[finalNode].chart);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Chart) return false;
    game.draw();
    if (!frame("medusa-locked.bmp")) return false;

    const auto selectNodeRegion=[&](int node) {
        game.click({static_cast<float>(layout::chart.tabX+sites[node].region*layout::chart.tabWidth+20),107});
    };
    selectNodeRegion(courtKeys.front().site);
    if (!cross(3) || !cross(6)) return false;
    int collected=0;
    for (const auto& key : courtKeys) {
        selectNodeRegion(key.site);
        if (!cross(key.site)) return false;
        ++collected;
        Expedition progress;
        if (!load(checkpoint,progress) || progress.courtKeyCount()!=collected
            || progress.reachable(finalNode)!=(collected==regionCount)) return false;
    }
    if (!capturedKey || !cross(finalNode)) return false;
    if (game.screen!=Screen::Chart || !capturedMedusaPhase || !capturedWarpstone) return false;
    game.draw();
    if (!frame("lantern-open.bmp")) return false;
    Expedition complete;
    if (!load(checkpoint,complete) || !complete.carryingWarpstone() || complete.crossings!=30 || complete.blade==0)
        return false;
    const auto pending=folder.path/"warpstone-expedition.dat";
    if (!save(pending,complete)) return false;
    Game carrying(view,sound,pending);
    carrying.click({764,374});
    if (carrying.screen!=Screen::Title || !load(pending,complete) || !complete.carryingWarpstone()) return false;
    controller(carrying,SDL_CONTROLLER_BUTTON_A);
    if (carrying.screen!=Screen::Chart) return false;
    carrying.click(sites[floodgate].chart);
    controller(carrying,SDL_CONTROLLER_BUTTON_DPAD_UP);
    controller(carrying,SDL_CONTROLLER_BUTTON_A);
    if (carrying.screen!=Screen::Ending || !load(pending,complete) || !complete.warpstoneDelivered) return false;
    const int salvage=complete.salvage;
    game.click({760,447});
    if (game.screen!=Screen::Ending || !load(checkpoint,complete) || !complete.warpstoneDelivered
        || complete.crossings!=30 || complete.salvage!=salvage) return false;
    Game resumed(view,sound,checkpoint);
    resumed.key(Key::Confirm);
    if (resumed.screen!=Screen::Ending) return false;
    game.draw();
    if (!frame("ending.bmp")) return false;
    game.key(Key::Next);
    selectNodeRegion(lanternNode);
    game.click(sites[lanternNode].chart);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Chart) return false;
    game.draw();
    if (!frame("lantern-lit.bmp")) return false;
    for (const int node : {11,14,20,23,29,32}) {
        selectNodeRegion(node);
        if (!cross(node)) return false;
    }
    if (!load(checkpoint,complete) || !complete.warpstoneDelivered || complete.crossings!=nodeCount-1) return false;
    game.click({static_cast<float>(layout::chart.tabX+15),107});
    game.click(sites[1].chart);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Field || game.encounter()->node!=1
        || game.encounter()->player.health!=100 || game.encounter()->flares!=2
        || game.encounter()->character!=Character::WarPrincess) return false;
    if (!finish(game)) return false;
    game.draw();
    if (!frame("replay.bmp")) return false;
    game.key(Key::Confirm);
    Expedition afterReplay;
    if (game.screen!=Screen::Chart || !load(checkpoint,afterReplay) || afterReplay.cleared!=complete.cleared
        || afterReplay.crossings!=complete.crossings || afterReplay.health!=complete.health
        || afterReplay.salvage!=complete.salvage || afterReplay.flares!=complete.flares
        || afterReplay.character!=Character::WarPrincess) return false;

    game.click(sites[1].chart);
    keyboard(game,SDLK_v);
    Expedition fortified;
    if (!load(checkpoint,fortified) || fortified.vitalityRank!=1 || fortified.health!=complete.health+20
        || fortified.salvage!=complete.salvage-5) return false;
    game.draw();
    if (!frame("fortify-chart.bmp")) return false;
    game.click({layout::chart.buttonX+12,layout::chart.fortifyY+12});
    controller(game,SDL_CONTROLLER_BUTTON_BACK);
    if (!load(checkpoint,fortified) || fortified.vitalityRank!=2 || fortified.health!=complete.health+40
        || fortified.salvage!=complete.salvage-13) return false;
    Game fortifiedReplay(view,sound,checkpoint);
    fortifiedReplay.key(Key::Confirm);
    fortifiedReplay.key(Key::Next);
    fortifiedReplay.click({static_cast<float>(layout::chart.tabX+15),107});
    fortifiedReplay.click(sites[1].chart);
    fortifiedReplay.click({layout::chart.buttonX+18,layout::chart.crossY+15});
    if (fortifiedReplay.screen!=Screen::Field || fortifiedReplay.encounter()->node!=1
        || fortifiedReplay.encounter()->player.health!=140 || fortifiedReplay.encounter()->player.maxHealth!=140
        || fortifiedReplay.encounter()->enemies.size()!=2 || fortifiedReplay.encounter()->totalWaves!=3) return false;
    fortifiedReplay.draw();
    if (!frame("fortify-field.bmp") || !finish(fortifiedReplay) || fortifiedReplay.encounter()->enemies.size()!=5
        || !load(checkpoint,afterReplay) || afterReplay.vitalityRank!=fortified.vitalityRank
        || afterReplay.health!=fortified.health || afterReplay.salvage!=fortified.salvage) return false;

    game.key(Key::Back);
    game.click({65,layout::title.menuY+2*layout::title.menuPitch+16});
    if (game.screen!=Screen::CharacterSelect) return false;
    controller(game,SDL_CONTROLLER_BUTTON_A);
    if (game.screen!=Screen::Field || game.encounter()->character!=Character::WarPrincess) return false;
    for (int i=0;i<10;i++) game.update(guard);
    game.draw();
    if (!frame("war-princess-shield.bmp")) return false;
    game.key(Key::Back);
    game.key(Key::Down);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Title) return false;

    const Vec newExpedition{65,layout::title.menuY+layout::title.menuPitch+16};
    game.click(newExpedition);
    game.key(Key::Confirm);
    if (game.screen!=Screen::CharacterSelect) return false;
    game.click(princessCard);
    if (game.screen!=Screen::CharacterSelect) return false;
    game.click({layout::characters.x+10,layout::characters.backY+10});
    if (game.screen!=Screen::Title || !load(checkpoint,afterReplay) || afterReplay.cleared!=complete.cleared
        || afterReplay.character!=Character::WarPrincess) return false;
    game.click(newExpedition);
    game.key(Key::Confirm);
    game.key(Key::Confirm);
    if (game.screen!=Screen::Chart || !load(checkpoint,starting) || starting.crossings!=0
        || starting.character!=Character::Knight) return false;

    const auto drakeCheckpoint=folder.path/"drake-expedition.dat";
    Expedition scout;
    scout.flares=0;
    for (const int node : {1,4,2}) scout.complete(node,100,0);
    const auto trail=scout.drake();
    if (!trail.hunting || trail.site!=3 || !scout.upgrade(Gear::Blade) || !save(drakeCheckpoint,scout)) return false;
    Game hunt(view,sound,drakeCheckpoint);
    hunt.key(Key::Confirm);
    if (hunt.screen!=Screen::Chart) return false;
    hunt.click(sites[trail.site].chart);
    hunt.draw();
    if (!frame("drake-chart.bmp")) return false;
    hunt.key(Key::Confirm);
    if (hunt.screen!=Screen::Field || !hunt.encounter()->drakeIntercepted) return false;
    const auto& hazards=hunt.encounter()->surges;
    for (int i=0;i<480 && hazards.empty();i++) hunt.update(guard);
    if (hazards.size()!=1 || hazards.front().kind!=TerrainHazard::Fire) return false;
    constexpr float telegraphFrame=Surge::fireWarning*.65f;
    for (int i=0;i<120 && !hazards.empty() && hazards.front().age<telegraphFrame;i++) hunt.update(guard);
    if (hazards.empty() || hazards.front().age<telegraphFrame) return false;
    hunt.draw();
    if (!frame("drake.bmp")) return false;
    const auto aim=hazards.front().aim;
    Input escapeFire;
    escapeFire.move={aim.y,-aim.x};
    for (int i=0;i<49;i++) hunt.update(escapeFire);
    if (hazards.empty() || hazards.front().age<Surge::fireWarning) return false;
    hunt.draw();
    if (!frame("drake-fire.bmp") || !finish(hunt)) return false;
    Expedition afterHunt;
    if (!load(drakeCheckpoint,afterHunt) || !afterHunt.done(trail.site) || !afterHunt.drakeDrivenOff
        || afterHunt.drake().site!=-1 || afterHunt.salvage!=scout.salvage+5) return false;
    return captures.empty() || sampleReplays(view,sound,folder.path,captures);
}

std::filesystem::path savePath() {
    std::unique_ptr<char, decltype(&SDL_free)> preference(SDL_GetPrefPath("Tideward","Tideward"),SDL_free);
    return preference ? std::filesystem::u8path(preference.get()) / "expedition.dat" : std::filesystem::path{};
}

} // namespace
} // namespace tideward

static int runApp(int argc, char** argv) {
    using namespace tideward;
    using std::strcmp;
    if (argc>1 && strcmp(argv[1],"--self-test")==0) {
    const TestFolder folder;
        const bool ok=!folder.path.empty() && selfTest(folder.path);
        std::puts(ok ? "Expedition and save checks passed." : "Expedition check failed.");
        return ok ? 0 : 1;
    }
    const bool testing=argc>1 && strcmp(argv[1],"--smoke")==0;
    const auto captures=testing && argc>2 ? std::filesystem::u8path(argv[2]) : std::filesystem::path{};
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)!=0) {
        std::fprintf(stderr,"%s\n",SDL_GetError());
        if (!testing) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Tideward",SDL_GetError(),nullptr);
        return 1;
    }
    struct Shutdown { ~Shutdown() { SDL_Quit(); } } shutdown;
    Sdl<SDL_Window, SDL_DestroyWindow> window(
        SDL_CreateWindow("Tideward",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                         testing ? width : 1152,testing ? height : 648,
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
    View view(renderer.get());
    if (!view.ready()) {
        std::fprintf(stderr,"%s\n",SDL_GetError());
        return 1;
    }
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
