#include "app.hpp"
#include "input_bindings.hpp"
#include "replay.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

namespace tideward {
namespace {

bool screenshot(SDL_Renderer* renderer, const std::filesystem::path& path) {
    int outputWidth=0, outputHeight=0;
    if (SDL_GetRendererOutputSize(renderer,&outputWidth,&outputHeight)!=0) return false;
    Sdl<SDL_Surface, SDL_FreeSurface> surface(
        SDL_CreateRGBSurfaceWithFormat(0,outputWidth,outputHeight,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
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

bool verifyController(View& view, Sound& sound) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    const int device=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
        SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
    if (device<0) return false;
    bool ok=false;
    {
        Sdl<SDL_GameController,SDL_GameControllerClose> pad(SDL_GameControllerOpen(device),SDL_GameControllerClose);
        if (pad) {
            auto* stick=SDL_GameControllerGetJoystick(pad.get());
            Game game(view,sound,{});
            const auto press=[&](SDL_GameControllerButton button) {
                if (SDL_JoystickSetVirtualButton(stick,button,1)!=0) return false;
                SDL_GameControllerUpdate();
                if (!SDL_GameControllerGetButton(pad.get(),button)) return false;
                controller(game,button);
                const bool released=SDL_JoystickSetVirtualButton(stick,button,0)==0;
                SDL_GameControllerUpdate();
                return released;
            };
            ok=press(SDL_CONTROLLER_BUTTON_A) && game.screen==Screen::CharacterSelect
                && press(SDL_CONTROLLER_BUTTON_A) && game.screen==Screen::Chart
                && press(SDL_CONTROLLER_BUTTON_A) && game.screen==Screen::Field;
            if (ok) {
                const auto before=game.encounter()->player.position;
                ok=SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTX,22000)==0;
                SDL_GameControllerUpdate();
                game.update(pollInput(game.preferences(),pad.get()));
                ok=ok && game.encounter()->player.position.x>before.x
                    && press(SDL_CONTROLLER_BUTTON_START) && game.screen==Screen::Paused;
            }
        }
    }
    const bool detached=SDL_JoystickDetachVirtual(device)==0;
    return ok && detached;
}

// A student who does what each step of the training fight asks for.
Input practise(Game& game) {
    const auto& battle=*game.encounter();
    const auto& sentry=battle.enemies.front().body;
    const Vec gap=sentry.position-battle.player.position;
    const auto lean=[&](Toward way) {
        const std::array<Vec,directions.size()> held{Vec{},Vec{battle.front(),0},Vec{0,-1},Vec{0,1},Vec{-battle.front(),0}};
        return held[static_cast<std::size_t>(way)];
    };
    Input input;
    if (const auto* strike=attackProfile(battle.player.action,battle.character)) {
        // The hand stays on its direction until the blow has landed, and then goes on with the chain.
        if (battle.player.timer<strike->impact) input.move=lean(directionOf(battle.player.action));
        else if (sentry.maxHealth==100 && battle.bestChain<3 && battle.canLink())
            game.key(battle.chainHits==1 ? Key::Light : Key::Heavy);
        return input;
    }
    if (sentry.maxHealth!=100 && battle.riposte>0) game.key(Key::Heavy);
    else if (sentry.action==Action::Windup) input.guard=sentry.windup>=.77f;
    else if (sentry.maxHealth!=100) input.move=length(gap)>55 ? unit(gap) : Vec{};
    else if (length(gap)>=68) input.move=unit(gap);
    else if (battle.stamina<35) return input;
    else if (battle.bestChain<3) game.key(Key::Light);
    else {
        const auto missing=std::find(battle.landed.begin()+1,battle.landed.end(),false);
        if (missing!=battle.landed.end()) input.move=lean(static_cast<Toward>(missing-battle.landed.begin()));
        game.key(missing!=battle.landed.end() ? Key::Light : Key::Heavy);
    }
    return input;
}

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
    auto input=replayInput(*game.encounter());
    if (input.light) game.key(Key::Light);
    if (input.heavy) game.key(Key::Heavy);
    if (input.dodge) game.key(Key::Dodge);
    if (input.flare) game.key(Key::Flare);
    return input;
}

} // namespace

bool smoke(SDL_Renderer* renderer, View& view, Sound& sound, const std::filesystem::path& captures) {
    const TestFolder folder;
    if (folder.path.empty()) return false;
    if (!verifyController(view,sound)) {
        std::fputs("Virtual controller smoke check failed.\n",stderr);
        return false;
    }
    if (!smokeStrikes(renderer,view,sound,captures)) {
        std::fputs("Directional strike smoke check failed.\n",stderr);
        return false;
    }
    if (!smokeCheckpointRecovery(renderer,view,sound,folder.path,captures)) {
        std::fputs("Checkpoint recovery smoke check failed.\n",stderr);
        return false;
    }
    const auto checkpoint=folder.path/"expedition.dat";
    const auto frame=[&](const char* name) { return captures.empty() || screenshot(renderer,captures/name); };
    {
        const auto retryPath=folder.path/"defeat-expedition.dat";
        Expedition before;
        before.health=70;
        before.flares=1;
        if (!save(retryPath,before)) return false;
        Game defeat(view,sound,retryPath);
        defeat.key(Key::Confirm);
        defeat.key(Key::Confirm);
        if (defeat.screen!=Screen::Field) return false;
        const auto lose=[&] {
            for (int i=0;i<120*40 && defeat.screen==Screen::Field;++i) defeat.update({});
            return defeat.screen==Screen::Defeat && defeat.encounter()->lastDamage
                && defeat.encounter()->lastDamage->enemy==EnemyType::Raker;
        };
        defeat.key(Key::Flare);
        defeat.update({});
        if (defeat.encounter()->flares!=0 || !lose()) return false;
        defeat.draw();
        if (!frame("defeat-melee.bmp")) return false;
        keyboard(defeat,SDLK_RETURN);
        const auto restarted=[&] {
            return defeat.screen==Screen::Field && defeat.encounter()->node==1
                && defeat.encounter()->time==0 && defeat.encounter()->player.health==before.health
                && defeat.encounter()->flares==before.flares && !defeat.encounter()->lastDamage;
        };
        if (!restarted() || !lose()) return false;
        controller(defeat,SDL_CONTROLLER_BUTTON_A);
        if (!restarted() || !lose()) return false;
        defeat.click({layout::result.x+8,layout::result.firstY+8});
        Expedition after;
        if (!restarted() || !load(retryPath,after) || after.cleared!=before.cleared
            || after.salvage!=before.salvage || after.health!=before.health || after.flares!=before.flares
            || after.stats.defeats!=3 || after.stats.flaresUsed!=1 || after.stats.playTicks<120) return false;

        Battle hazard(finalNode,before);
        hazard.player.health=1;
        hazard.surges.push_back({hazard.player.position-Vec{80,0},.958f,38,TerrainHazard::Gaze,false,{1,0}});
        hazard.update(tick,{});
        if (!hazard.lost || !hazard.lastDamage || hazard.lastDamage->hazard!=TerrainHazard::Gaze) return false;
        view.draw(Screen::Defeat,before,finalNode,0,true,&hazard,{},-1,false,0,0,"",SaveIssue::None);
        if (!frame("defeat-hazard.bmp")) return false;
    }
    {
        Expedition expedition;
        Battle crowded(finalNode,expedition);
        crowded.time=4;
        crowded.medusaPhase=3;
        crowded.enemies.front().body.position={670,360};
        crowded.surges.push_back({{670,360},.82f,38,TerrainHazard::Gaze,false,{-1,0}});
        crowded.surges.push_back({{330,350},.88f,52,TerrainHazard::Cinders});
        crowded.pickups={{ {439,389}, Power::Stamina },{ {445,389}, Power::Vitality }};
        view.draw(Screen::Field,expedition,finalNode,0,true,&crowded,{},-1,true,4,0,"",SaveIssue::None);
        if (!frame("pickup-collision.bmp")) return false;
        const auto drawCrowded=[&](View& target, const Options& look) {
            target.draw(Screen::Field,expedition,finalNode,0,true,&crowded,look,-1,true,4,0,"",SaveIssue::None);
        };
        Options large;
        large.hudText=HudText::Large;
        drawCrowded(view,large);
        if (!frame("medusa-large-text.bmp")) return false;
        Options crt;
        crt.crt=true;
        drawCrowded(view,crt);
        if (!frame("crt-filter.bmp")) return false;
        if (!captures.empty()) {
            const auto deckCaptures=captures/"1280x800";
            std::error_code error;
            std::filesystem::create_directories(deckCaptures,error);
            Sdl<SDL_Surface,SDL_FreeSurface> surface(
                SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
            Sdl<SDL_Renderer,SDL_DestroyRenderer> deck(surface ? SDL_CreateSoftwareRenderer(surface.get()) : nullptr,SDL_DestroyRenderer);
            if (error || !deck || SDL_RenderSetLogicalSize(deck.get(),width,height)!=0) return false;
            View deckView(deck.get());
            if (!deckView.ready()) return false;
            drawCrowded(deckView,large);
            SDL_RenderPresent(deck.get());
            if (SDL_SaveBMP(surface.get(),(deckCaptures/"medusa-large-text.bmp").string().c_str())!=0) return false;
            drawCrowded(deckView,crt);
            SDL_RenderPresent(deck.get());
            if (SDL_SaveBMP(surface.get(),(deckCaptures/"crt-filter.bmp").string().c_str())!=0) return false;
        }
    }
    if (!captures.empty()) {
        Expedition expedition;
        constexpr int cathedral=20;
        Battle caller(cathedral,expedition);
        for (int i=0;i<5*simulationHz && caller.surges.empty();++i) {
            Input input;
            const auto offset=caller.enemies.front().body.position-caller.player.position;
            if (length(offset)>170) input.move=unit(offset);
            caller.update(tick,input);
        }
        if (caller.surges.empty() || caller.enemies.front().body.action!=Action::Breathe) return false;
        for (int i=0;i<57;++i) caller.update(tick,{});
        view.draw(Screen::Field,expedition,cathedral,0,true,&caller,{},-1,false,0,0,"",SaveIssue::None);
        if (!frame("brine-caller.bmp")) return false;

        // At high tide a relay floods after five seconds. The scripted player has often won by then.
        Expedition coast;
        for (const int node : {1,2}) coast.complete(node,100,2);
        Battle flooded(5,coast);
        flooded.time=5.2f;
        for (int i=0;i<72;++i) flooded.update(tick,{});
        if (flooded.surges.empty() || flooded.surges.front().kind!=TerrainHazard::Flood) return false;
        view.draw(Screen::Field,coast,5,0,true,&flooded,{},-1,false,0,0,"",SaveIssue::None);
        if (!frame("flood-warning.bmp")) return false;

        Battle storm(1,expedition);
        storm.time=2.72f;
        storm.player.impactFlash=Fighter::impactFlashDuration;
        Options reduced;
        reduced.reduceFlashes=true;
        view.draw(Screen::Field,expedition,1,0,true,&storm,reduced,-1,true,storm.time,.75f,"",SaveIssue::None);
        if (!frame("reduced-flashes.bmp")) return false;

        // Each hero's two executions at three points on the death clock, plus bloodless and boss variants.
        const auto execute=[&](int site, int move, float fall, bool gore, const std::string& name) {
            Expedition hero;
            hero.character=playableCharacters[static_cast<std::size_t>((move-1)/2)];
            Battle staged(site,hero);
            staged.time=3.2f;
            staged.player.position={420,350};
            auto& victim=staged.enemies.front().body;
            victim.position={540,352};
            victim.health=0;
            victim.fall=fall;
            victim.recoil={1,0};
            victim.wounds=2;
            victim.execution=static_cast<std::uint8_t>(move);
            victim.death=castsSpells(hero.character) ? Death::Burn : Death::Cleave;
            if (staged.enemies.size()<2) staged.enemies.push_back(staged.enemies.front());
            auto& bystander=staged.enemies.back().body;
            bystander=Fighter{};
            bystander.position={820,430};
            bystander.facing={-1,0};
            Options look;
            look.gore=gore;
            view.draw(Screen::Field,hero,site,0,true,&staged,look,-1,false,staged.time,0,"",SaveIssue::None);
            return frame(name.c_str());
        };
        for (int move=1;move<=8;++move) {
            const auto id=std::to_string(move);
            if (!execute(1,move,.3f,true,"execution-"+id+".bmp")) return false;
            if (move%2==0 && !execute(1,move,.7f,true,"execution-"+id+"-rest.bmp")) return false;
            if ((move==1 || move==4) && !execute(1,move,.3f,false,"execution-"+id+"-clean.bmp")) return false;
        }
        if (!execute(finalNode,7,.2f,true,"execution-medusa.bmp")) return false;

        // The Drake's burst and a body cut apart on the scratch target both follow Character Pixels.
        Expedition hunted;
        for (const int node : {1,4,2}) hunted.complete(node,100,0);
        Battle slain(hunted.drake().site,hunted);
        slain.time=3.2f;
        slain.player.position={250,350};
        slain.enemies.push_back({});
        for (auto& enemy : slain.enemies) {
            auto& body=enemy.body;
            body.health=0;
            body.fall=.3f;
            body.recoil={1,0};
            body.death=Death::Cleave;
            body.execution=2;
        }
        slain.enemies.front().body.position={470,352};
        slain.enemies.back().body.position={730,380};
        Options coarse;
        coarse.characterPixels=CharacterPixels::Four;
        view.draw(Screen::Field,hunted,slain.node,0,true,&slain,coarse,-1,false,slain.time,0,"",SaveIssue::None);
        if (!frame("execution-drake-coarse.bmp")) return false;
    }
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
        if (caster.screen!=Screen::ChartPaused) return false;
        caster.key(Key::Down);
        caster.key(Key::Confirm);
        caster.click({65,layout::title.menuY+2*layout::title.menuPitch+16});
        if (caster.screen!=Screen::CharacterSelect) return false;
        caster.key(Key::Confirm);
        if (caster.screen!=Screen::Field || caster.encounter()->character!=character) return false;
        for (int i=0;i<120*20 && caster.screen==Screen::Field;i++) caster.update(practise(caster));
        if (caster.screen!=Screen::Victory || caster.encounter()->bestChain<3
            || !load(casterPath,saved) || saved.crossings!=0) return false;
    }
    // With this seed's boons the scripted player wins every crossing with vitality to spare, even when its timing shifts.
    Game game(view,sound,checkpoint,nullptr,1715u);
    game.draw();
    if (!frame("title.bmp")) return false;
    game.click({65,layout::title.menuY+2*layout::title.menuPitch+16});
    if (game.screen!=Screen::Settings) return false;
    game.key(Key::Left);
    game.click({270,layout::settings.rowY+static_cast<int>(Setting::Gore)*layout::settings.rowPitch+11});
    Options persisted;
    if (!load(folder.path/"settings.dat",persisted) || persisted.music!=7 || persisted.gore) return false;
    game.draw();
    if (!frame("options.bmp")) return false;
    game.key(Key::Confirm);
    game.click({270,layout::settings.rowY+static_cast<int>(Setting::HudTextSize)*layout::settings.rowPitch+11});
    controller(game,SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    controller(game,SDL_CONTROLLER_BUTTON_A);
    if (!load(folder.path/"settings.dat",persisted) || persisted.hudText!=HudText::Large || !persisted.crt)
        return false;
    keyboard(game,SDLK_LEFT);
    controller(game,SDL_CONTROLLER_BUTTON_DPAD_UP);
    keyboard(game,SDLK_LEFT);
    if (game.preferences().hudText!=HudText::Normal || game.preferences().crt) return false;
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
    const auto pauseOptions=[&] {
        game.key(Key::Back);
        game.key(Key::Down);
        game.key(Key::Down);
        game.key(Key::Confirm);
        return game.screen==Screen::Settings;
    };
    const auto resume=[&] {
        game.key(Key::Back);
        game.key(Key::Back);
        return game.screen==Screen::Field;
    };
    const Vec pixelRow{270,layout::settings.rowY+static_cast<int>(Setting::CharacterPixels)*layout::settings.rowPitch+11};
    const Vec arenaRow{270,layout::settings.rowY+static_cast<int>(Setting::PixelArt)*layout::settings.rowPitch+11};
    if (!pauseOptions()) return false;
    game.click(pixelRow);
    if (!load(folder.path/"settings.dat",persisted) || !persisted.pixelArt || persisted.characterPixels!=CharacterPixels::Off
        || !resume()) return false;
    game.draw();
    if (!frame("character-pixels-off.bmp") || !pauseOptions()) return false;
    game.click(pixelRow);
    game.click(arenaRow);
    if (game.preferences().pixelArt || game.preferences().characterPixels!=CharacterPixels::Two || !resume()) return false;
    game.draw();
    if (!frame("character-pixels-2px-sharp-arena.bmp") || !pauseOptions()) return false;
    game.click(arenaRow);
    game.key(Key::Down);
    controller(game,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    if (game.preferences().characterPixels!=CharacterPixels::Four || !resume()) return false;
    game.draw();
    if (!frame("character-pixels-coarse.bmp") || !pauseOptions()) return false;
    game.click(pixelRow);
    if (game.preferences().characterPixels!=CharacterPixels::MatchArena || !resume()) return false;
    Input guard;
    guard.guard=true;
    for (int i=0;i<10;i++) game.update(guard);
    if (game.encounter()->player.shieldRaise!=1) return false;
    game.draw();
    if (!frame("raised-shield.bmp")) return false;
    bool showedRiposte=false, showedCrosscut=false, showedFinisher=false, showedSweep=false;
    for (int i=0;i<120*20 && game.screen==Screen::Field;i++) {
        const auto& battle=*game.encounter();
        const auto pose=battle.player.action;
        if (battle.enemies.front().body.maxHealth==100) {
            bool* shown=pose==Action::Crosscut ? &showedCrosscut : pose==Action::Finisher ? &showedFinisher
                : pose==Action::Sweep ? &showedSweep : nullptr;
            if (shown && !*shown && battle.player.timer>=attackProfile(pose)->impact) {
                if (!captures.empty()) {
                    game.draw();
                    if (!frame(pose==Action::Crosscut ? "crosscut.bmp" : pose==Action::Finisher ? "chain-finisher.bmp"
                               : "training-directions.bmp")) return false;
                    if (pose==Action::Finisher) {
                        Options clean;
                        clean.gore=false;
                        view.draw(Screen::Field,{},1,0,false,&battle,clean,3,false,0,0,"",SaveIssue::None);
                        if (!frame("clean-hit-flash.bmp")) return false;
                    }
                }
                *shown=true;
            }
        } else if (battle.riposte>0 && !showedRiposte) {
            game.draw();
            if (!frame("riposte.bmp")) return false;
            showedRiposte=true;
        }
        game.update(practise(game));
    }
    if (game.screen!=Screen::Victory || !showedRiposte || !showedCrosscut || !showedFinisher || !showedSweep
        || std::filesystem::exists(checkpoint)
        || game.encounter()->bestChain<3) return false;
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
    capturedHazard[static_cast<std::size_t>(TerrainHazard::Flood)]=true; // Staged above.
    bool capturedOverlappingHazards=false;
    std::array<bool,2> capturedVariants{};
    const auto finish=[&](Game& crossing) {
        const int node=crossing.encounter()->node;
        const bool boss=sites[node].kind==Kind::Boss;
        bool bossFrame=false;
        for (int i=0;i<120*100 && crossing.screen==Screen::Field;i++) {
            crossing.update(spar(crossing));
            const auto& battle=*crossing.encounter();
            if (!captures.empty()) {
                if (boss && i==29) {
                    crossing.draw();
                    const auto filename="boss-"+std::to_string(node)+"-opening.bmp";
                    if (!frame(filename.c_str())) return false;
                }
                if (boss && !bossFrame && (node==finalNode ? battle.medusaPhase==2 : i==557 || battle.won)) {
                    crossing.draw();
                    const char* name=node==floodgate ? "floodgate.bmp" : node==tideheart ? "tideheart.bmp"
                        : node==mirrorWarden ? "warden.bmp" : node==finalNode ? "medusa.bmp" : "regent.bmp";
                    if (!frame(name)) return false;
                    bossFrame=true;
                }
                constexpr std::array variants{EnemyType::Charger,EnemyType::Stalker};
                constexpr std::array variantFrames{"shell-charger.bmp","reef-stalker.bmp"};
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
            // By now the reward has sprung clear of the last blow, and nobody has reached it yet.
            const bool sprung=battle.enemies.back().body.fall>=.2f;
            if (battle.keyPickup && sprung && !capturedKey) {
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
            if (battle.warpstonePickup && sprung && !capturedWarpstone) {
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
        if (node==9) {
            game.key(Key::Back);
            game.draw();
            if (game.screen!=Screen::Paused || !frame("boon-moves.bmp")) return false;
            game.key(Key::Back);
        }
        if (!finish(game)) return false;
        if (node==finalNode) {
            game.draw();
            if (!frame("warpstone-recovered.bmp")) return false;
        }
        game.key(Key::Confirm);
        if (game.screen==Screen::Boons) {
            Expedition earned;
            if (!load(checkpoint,earned) || earned.pendingBoonRegion()!=sites[node].region) return false;
            const auto offers=earned.boonOffers();
            const int choice=sites[node].region%boonOfferCount;
            if (choice==0) {
                game.draw();
                if (node==floodgate && !frame("boon-choice.bmp")) return false;
                keyboard(game,SDLK_RETURN);
            } else if (choice==1) {
                controller(game,SDL_CONTROLLER_BUTTON_DPAD_DOWN);
                controller(game,SDL_CONTROLLER_BUTTON_A);
            } else {
                game.click({layout::boonChoice.x+20,layout::boonChoice.y+choice*layout::boonChoice.pitch+20.f});
            }
            if (!load(checkpoint,earned) || !earned.hasBoon(offers[choice])
                || earned.ownedBoons()!=sites[node].region+1 || earned.pendingBoonRegion()!=-1) return false;
        }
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
    {
        const auto ticks=complete.stats.playTicks;
        Game pausedClock(view,sound,pending);
        pausedClock.key(Key::Confirm);
        pausedClock.key(Key::Next);
        if (pausedClock.screen!=Screen::Chart) return false;
        pausedClock.update({});
        pausedClock.key(Key::Back);
        for (int i=0;i<simulationHz;++i) pausedClock.update({});
        pausedClock.requestQuit();
        if (pausedClock.running || !load(pending,complete) || complete.stats.playTicks!=ticks+1) return false;
    }
    const int salvage=complete.salvage;
    game.click({760,447});
    if (game.screen!=Screen::Ending || !load(checkpoint,complete) || !complete.warpstoneDelivered
        || complete.crossings!=30 || complete.salvage!=salvage) return false;
    Game resumed(view,sound,checkpoint);
    resumed.key(Key::Confirm);
    if (resumed.screen!=Screen::Ending) return false;
    game.draw();
    if (!frame("ending.bmp") || complete.stats.defeats!=0 || complete.stats.playTicks<120
        || complete.stats.parries==0 || complete.stats.ripostes==0 || complete.stats.flaresUsed==0) return false;
    game.key(Key::Next);
    controller(game,SDL_CONTROLLER_BUTTON_START);
    if (game.screen!=Screen::ChartPaused) return false;
    for (int i=0;i<120;++i) game.update({});
    game.draw();
    if (!frame("chart-paused-stats.bmp")) return false;
    controller(game,SDL_CONTROLLER_BUTTON_START);
    if (game.screen!=Screen::Chart || !load(checkpoint,complete)) return false;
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
        || afterReplay.character!=Character::WarPrincess || afterReplay.stats.playTicks!=complete.stats.playTicks
        || afterReplay.stats.parries!=complete.stats.parries || afterReplay.stats.ripostes!=complete.stats.ripostes
        || afterReplay.stats.executions!=complete.stats.executions || afterReplay.stats.flaresUsed!=complete.stats.flaresUsed)
        return false;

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
    if (game.screen!=Screen::ChartPaused) return false;
    game.key(Key::Down);
    game.key(Key::Confirm);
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

    Game challenge(view,sound,checkpoint);
    challenge.key(Key::Confirm);
    if (challenge.screen!=Screen::Ending) return false;
    challenge.key(Key::Next);
    challenge.click({static_cast<float>(layout::chart.tabX+15),107});
    challenge.click(sites[1].chart);
    keyboard(challenge,SDLK_c);
    controller(challenge,SDL_CONTROLLER_BUTTON_LEFTSTICK);
    challenge.key(Key::Confirm);
    if (challenge.screen!=Screen::Field || challenge.encounter()->node!=1
        || challenge.encounter()->challenge!=Challenge::NoFlares || challenge.encounter()->flares!=0) return false;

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
    return captures.empty() || sampleReplays(captures);
}

bool capturePromo(SDL_Renderer* renderer, View& view, const std::filesystem::path& captures) {
    Sound sound(true);
    std::ofstream audio(captures/"audio.f32",std::ios::binary);
    if (!audio) return false;
    constexpr int fps=24, updates=120/fps, audioFrames=48000/fps;
    std::array<float,audioFrames*2> samples{};
    int index=0;
    const auto frame=[&] {
        auto number=std::to_string(++index);
        const auto name=std::string(5-number.size(),'0')+number+".bmp";
        sound.capture(samples.data(),audioFrames);
        audio.write(reinterpret_cast<const char*>(samples.data()),sizeof(samples));
        return audio && screenshot(renderer,captures/name);
    };
    Expedition run;
    Options options;
    sound.intensity(false,0);
    for (int i=0;i<fps*3;++i) {
        view.draw(Screen::Title,run,1,-1,false,nullptr,options,-1,false,i/static_cast<float>(fps),0,"",SaveIssue::None);
        if (!frame()) return false;
    }
    for (int i=0;i<fps*2;++i) {
        view.draw(Screen::CharacterSelect,run,1,2+(i>=fps),false,nullptr,options,-1,false,i/static_cast<float>(fps),0,"",SaveIssue::None);
        if (!frame()) return false;
    }
    struct Shot { int node; Character character; int seconds; };
    constexpr std::array shots{Shot{1,Character::Wizard,4},Shot{16,Character::Sorceress,4},
        Shot{tideheart,Character::WarPrincess,5},Shot{finalNode,Character::Knight,5}};
    for (const auto& shot : shots) {
        run.character=shot.character;
        Battle battle(shot.node,run);
        sound.intensity(true,sites[shot.node].region);
        for (int i=0;i<shot.seconds*fps;++i) {
            for (int update=0;update<updates;++update) {
                auto input=replayInput(battle);
                if (shot.node==1 && i<fps/2) {
                    input={};
                    input.heavy=i==0 && update==0;
                }
                battle.update(tick,input);
                for (const auto event : battle.events) sound.play(event);
            }
            view.draw(Screen::Field,run,shot.node,0,true,&battle,options,-1,true,battle.time,0,"",SaveIssue::None);
            if (!frame()) return false;
        }
    }
    sound.intensity(false,0);
    for (int i=0;i<fps*2;++i) {
        view.draw(Screen::Title,run,1,-1,false,nullptr,options,-1,false,i/static_cast<float>(fps),0,"",SaveIssue::None);
        if (!frame()) return false;
    }
    audio.close();
    return static_cast<bool>(audio);
}

bool runSelfTest() {
    const TestFolder folder;
    return !folder.path.empty() && selfTest(folder.path);
}

} // namespace tideward
