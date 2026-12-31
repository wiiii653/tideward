#include "app.hpp"
#include "input_bindings.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace tideward {
namespace {
void addStat(std::uint64_t& total, std::uint64_t count=1) {
    total+=std::min(count,std::numeric_limits<std::uint64_t>::max()-total);
}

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

} // namespace

Game::Game(View& view, Sound& sound, std::filesystem::path saveFile, SDL_Window* window,
           std::optional<std::uint32_t> fixedBoonSeed)
        : view(view), sound(sound), saveFile(std::move(saveFile)), window(window), fixedBoonSeed(fixedBoonSeed) {
        if (!this->saveFile.empty()) optionsFile=this->saveFile.parent_path()/"settings.dat";
        load(optionsFile,options);
        sound.volume(options.music,options.effects,options.warnings);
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

void Game::setScreen(Screen next) {
    if (statsDirty && ((next==Screen::Title && screen==Screen::ChartPaused)
        || (next==Screen::Chart && screen==Screen::Paused))) checkpoint();
    clearConfirmation();
    if ((next==Screen::Chart || next==Screen::Chapter || next==Screen::Ending)
        && expedition.pendingBoonRegion()>=0) {
        boonReturn=next;
        next=Screen::Boons;
    }
    if ((screen==Screen::Chart && next==Screen::Field) || (next==Screen::Chart && screen!=Screen::Chart)
        || next==Screen::Victory || next==Screen::Defeat) curtain=.24f;
    screen=next;
    menu=0;
    awaitingBinding=false;
    actions={};
    sound.intensity(next==Screen::Field,next==Screen::Field && battle ? sites[battle->node].region : sites[selected].region,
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
    case Setting::Warnings:
        options.warnings=std::clamp(options.warnings+amount,0,10);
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
    case Setting::ReduceFlashes:
        options.reduceFlashes=amount>0;
        break;
    case Setting::PixelArt:
        options.pixelArt=amount>0;
        break;
    case Setting::CharacterPixels: {
        const int count=static_cast<int>(characterPixelNames.size());
        options.characterPixels=static_cast<CharacterPixels>((static_cast<int>(options.characterPixels)+amount+count)%count);
        break;
    }
    case Setting::HudTextSize:
        options.hudText=amount>0 ? HudText::Large : HudText::Normal;
        break;
    case Setting::CRT:
        options.crt=amount>0;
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
    sound.volume(options.music,options.effects,options.warnings);
    sound.play(Event::Select);
    persistOptions();
}

void Game::practice(int step, Character character) {
    lesson=step;
    replay=false;
    Expedition supplies;
    supplies.character=character;
    // Whoever has to start over keeps the directions already shown.
    const auto shown=battle && step>3 ? battle->landed : decltype(Battle::landed){};
    battle=std::make_unique<Battle>(1,supplies,options.difficulty);
    battle->landed=shown;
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
    if (saveIssue==SaveIssue::None) statsDirty=false;
}

void Game::requestQuit() {
    if (statsDirty && !canRetry(saveIssue)) checkpoint();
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
    enterSite(selected,options.difficulty,replay && expedition.warpstoneDelivered ? challenge : Challenge::None);
}

void Game::enterSite(int site, Difficulty difficulty, Challenge replayChallenge) {
    Expedition supplies=expedition;
    if (replay) {
        supplies.health=supplies.maxHealth();
        supplies.flares=2;
    }
    battleDifficulty=difficulty;
    battle=std::make_unique<Battle>(site,supplies,difficulty,replayChallenge);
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
    if (screen==Screen::Chart) sound.intensity(false,sites[selected].region);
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
        : screen==Screen::Boons ? boonOfferCount
        : (screen==Screen::Paused || screen==Screen::ChartPaused) ? 3 : screen==Screen::Victory ? 1 : 2;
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
            const auto now=static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
            expedition.boonSeed=fixedBoonSeed.value_or(static_cast<std::uint32_t>(now^(now>>32)));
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
    case Screen::ChartPaused:
        if (menu==0) setScreen(Screen::Chart);
        else if (menu==1) setScreen(Screen::Title);
        else openSettings();
        break;
    case Screen::Paused:
        if (menu==0) setScreen(Screen::Field);
        else if (menu==2) openSettings();
        else setScreen(lesson>=0 ? Screen::Title : Screen::Chart);
        break;
    case Screen::Defeat:
        if (menu==0) enterSite(battle->node,battleDifficulty,battle->challenge);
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
    case Screen::Boons:
        if (expedition.chooseBoon(expedition.boonOffers()[menu])) {
            checkpoint();
            setScreen(boonReturn);
        }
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
        else if (menu==static_cast<int>(Setting::ReduceFlashes)) changeSetting(Setting::ReduceFlashes,options.reduceFlashes ? -1 : 1);
        else if (menu==static_cast<int>(Setting::PixelArt)) changeSetting(Setting::PixelArt,options.pixelArt ? -1 : 1);
        else if (menu==static_cast<int>(Setting::HudTextSize)) changeSetting(Setting::HudTextSize,options.hudText==HudText::Large ? -1 : 1);
        else if (menu==static_cast<int>(Setting::CRT)) changeSetting(Setting::CRT,options.crt ? -1 : 1);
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
        else if (screen==Screen::Chart) setScreen(Screen::ChartPaused);
        else if (screen==Screen::ChartPaused) setScreen(Screen::Chart);
        else if (screen==Screen::Ending || screen==Screen::CharacterSelect
                 || screen==Screen::Boons) setScreen(Screen::Title);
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
        if (key==Key::Challenge && expedition.warpstoneDelivered && selected>0 && selected<nodeCount && expedition.done(selected)) {
            challenge=static_cast<Challenge>((static_cast<std::size_t>(challenge)+1)%challengeNames.size());
            sound.play(Event::Select);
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
    const float saveStatus=screen==Screen::Paused ? layout::saveStatus.pausedY : layout::saveStatus.y;
    if (canRetry(saveIssue) && hit(layout::saveStatus.retryX,saveStatus,layout::saveStatus.x+layout::saveStatus.width-layout::saveStatus.retryX,layout::saveStatus.height)) {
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
            if (i<=static_cast<int>(Setting::Warnings))
                changeSetting(static_cast<Setting>(i),p.x<627 ? -1 : 1);
            else advance();
            return;
        }
    } else if (screen==Screen::Bindings && !awaitingBinding) {
        for (int i=0;i<static_cast<int>(bindingCount)+2;i++) {
            if (!hit(235,layout::bindings.rowY+i*layout::bindings.rowPitch,490,layout::bindings.rowHeight)) continue;
            menu=i;
            advance();
            return;
        }
    } else if (screen==Screen::Chart) {
        for (int i=0;i<regionCount;i++) {
            if (hit(layout::chart.tabX+i*layout::chart.tabWidth,layout::chart.tabY,layout::chart.tabWidth-6,layout::chart.tabHeight)) {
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
        else if (hit(layout::chart.hintX,layout::chart.hintY,layout::chart.hintWidth,18)) {
            if (expedition.warpstoneDelivered && selected>0 && selected<nodeCount && expedition.done(selected)) key(Key::Challenge);
            else if (expedition.salvage>=2 && expedition.health<expedition.maxHealth()) key(Key::Heal);
        }
        else if (hit(25,layout::chart.techniqueY-3,550,16)) key(Key::Technique);
    } else if (screen==Screen::Paused || screen==Screen::ChartPaused || screen==Screen::Victory || screen==Screen::Defeat) {
        if (hit(layout::result.x,layout::result.firstY,layout::result.width,layout::result.height)) {
            menu=0;
            advance();
        } else if (screen!=Screen::Victory && hit(layout::result.x,layout::result.secondY,layout::result.width,layout::result.height)) {
            menu=1;
            advance();
        } else if ((screen==Screen::Paused || screen==Screen::ChartPaused) && hit(layout::result.x,layout::result.thirdY,layout::result.width,layout::result.height)) {
            menu=2;
            advance();
        }
    } else if (screen==Screen::Boons) {
        for (int i=0;i<boonOfferCount;++i) {
            if (hit(layout::boonChoice.x,layout::boonChoice.y+i*layout::boonChoice.pitch,
                    layout::boonChoice.width,layout::boonChoice.height)) {
                menu=i;
                advance();
                return;
            }
        }
    } else if (screen==Screen::Ending) {
        if (hit(layout::ending.titleX,layout::ending.y,layout::ending.titleWidth,35)) advance();
        else if (hit(layout::ending.chartX,layout::ending.y,layout::ending.chartWidth,35)) key(Key::Next);
    } else if (screen==Screen::Chapter && hit(61,332,260,35)) {
        advance();
    }
}

void Game::update(Input input) {
    time+=tick;
    curtain=std::max(0.f,curtain-tick);
    noticeTime=std::max(0.f,noticeTime-tick);
    if (noticeTime==0) confirmation=Confirmation::None;
    const bool campaignField=screen==Screen::Field && battle && !battle->won && !battle->lost && lesson<0 && !replay;
    if (screen==Screen::Chart || campaignField) {
        addStat(expedition.stats.playTicks);
        statsDirty=true;
    }
    if (screen!=Screen::Field || !battle) return;
    input.light=actions.light;
    input.heavy=actions.heavy;
    input.dodge=actions.dodge;
    input.flare=actions.flare;
    actions={};
    pulse=std::max(0.f,pulse-tick*1.15f);
    const int priorExecutions=battle->executions;
    battle->update(tick,input);
    if (campaignField) addStat(expedition.stats.executions,battle->executions-priorExecutions);
    if (lesson==0 && length(battle->player.position-Vec{275,348})>=34) lesson=1;
    for (Event event : battle->events) {
        if (campaignField) {
            switch (event) {
            case Event::Parry: addStat(expedition.stats.parries); break;
            case Event::Riposte: addStat(expedition.stats.ripostes); break;
            case Event::Flare: addStat(expedition.stats.flaresUsed); break;
            case Event::Loss:
                addStat(expedition.stats.defeats);
                checkpoint();
                break;
            default: break;
            }
        }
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
        if (lesson==4) {
            // The sentry stands up to anything until it has met every direction.
            auto& sentry=battle->enemies.front().body;
            if (std::all_of(battle->landed.begin()+1,battle->landed.end(),[](bool done) { return done; })) lesson=5;
            else if (sentry.health>0) sentry.health=sentry.maxHealth;
        }
        if (battle->aftermath>=.80f) {
            if (battle->won && lesson==5) setScreen(Screen::Victory);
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
              noticeTime>0 ? notice : "",saveIssue,window ? curtain/.24f : 0,awaitingBinding,challenge);
}

std::filesystem::path savePath() {
    std::unique_ptr<char, decltype(&SDL_free)> preference(SDL_GetPrefPath("Tideward","Tideward"),SDL_free);
    return preference ? std::filesystem::u8path(preference.get()) / "expedition.dat" : std::filesystem::path{};
}

} // namespace tideward
