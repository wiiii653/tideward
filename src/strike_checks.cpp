#include "app.hpp"
#include "input_bindings.hpp"
#include "view_layout.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

// The directional strikes from a player's side: whether every device calls for the one that is meant, and
// whether each can be told from the others on the screen.
namespace tideward {
namespace {

constexpr std::array slugs{"knight","war-princess","wizard","sorceress"};
constexpr std::array ways{"no direction","forward","up","down","back"};

enum class Device { Keys, Arrows, Mouse, Stick, Cross };
constexpr std::array devices{Device::Keys,Device::Arrows,Device::Mouse,Device::Stick,Device::Cross};
constexpr std::array deviceNames{"letter keys","arrow keys","mouse","stick","directional pad"};

// Someone holding a device. Their hands move SDL's own state, so the game reads it as it would read anybody's.
struct Player {
    Device device;
    SDL_GameController* pad;

    void lean(Vec way) const {
        const Options defaults;
        auto* keys=const_cast<Uint8*>(SDL_GetKeyboardState(nullptr));
        auto* stick=SDL_GameControllerGetJoystick(pad);
        struct Side { Binding binding; SDL_Scancode arrow; SDL_GameControllerButton button; bool held; };
        for (const Side& side : {Side{Binding::Up,SDL_SCANCODE_UP,SDL_CONTROLLER_BUTTON_DPAD_UP,way.y<0},
                Side{Binding::Down,SDL_SCANCODE_DOWN,SDL_CONTROLLER_BUTTON_DPAD_DOWN,way.y>0},
                Side{Binding::Left,SDL_SCANCODE_LEFT,SDL_CONTROLLER_BUTTON_DPAD_LEFT,way.x<0},
                Side{Binding::Right,SDL_SCANCODE_RIGHT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,way.x>0}}) {
            if (device==Device::Cross) SDL_JoystickSetVirtualButton(stick,side.button,side.held);
            else if (device!=Device::Stick) keys[device==Device::Arrows ? side.arrow : boundKey(defaults,side.binding)]=side.held;
        }
        if (device==Device::Stick) {
            // Nobody pushes a stick all the way, or quite straight.
            const Vec push=length(way)>0 ? way*24000+Vec{way.y,way.x}*5000 : Vec{};
            SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTX,static_cast<Sint16>(push.x));
            SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTY,static_cast<Sint16>(push.y));
        }
        SDL_GameControllerUpdate();
    }

    void strike(Game& game, bool heavy) const {
        const Options defaults;
        const Binding binding=heavy ? Binding::Heavy : Binding::Light;
        if (device==Device::Stick || device==Device::Cross) controller(game,static_cast<Uint8>(boundButton(defaults,binding)));
        else if (device!=Device::Mouse) keyboard(game,SDL_GetKeyFromScancode(boundKey(defaults,binding)),boundKey(defaults,binding));
        else if (heavy) game.key(Key::Heavy);
        else game.click({600,300});
    }
};

// Hold a direction and hit, press both at once, find the direction a moment late, or let it go a moment early.
enum class Timing { Held, Together, Late, Early };
constexpr std::array timings{Timing::Held,Timing::Together,Timing::Late,Timing::Early};
constexpr std::array timingNames{"held","pressed together","a moment late","let go a moment early"};

bool verifyInput(View& view, Sound& sound, SDL_GameController* pad) {
    constexpr std::array held{Vec{},Vec{1,0},Vec{0,-1},Vec{0,1},Vec{-1,0}};
    for (const auto hero : playableCharacters) for (const auto device : devices) for (const auto timing : timings)
        for (std::size_t way=0;way<directions.size();++way) for (const bool heavy : {false,true}) {
            const auto who=static_cast<std::size_t>(hero);
            Game game(view,sound,{});
            game.click({65,layout::title.menuY+layout::title.menuPitch+16});
            game.click({layout::characters.x+static_cast<float>(who)*layout::characters.pitch+20,layout::characters.y+20.f});
            if (game.screen!=Screen::Field || game.encounter()->character!=hero
                || game.encounter()->enemies.front().body.position.x<game.encounter()->player.position.x) return false;
            const Player player{device,pad};
            const auto wait=[&](int ticks) { for (int i=0;i<ticks;++i) game.update(pollInput(game.preferences(),pad)); };
            if (timing!=Timing::Late) player.lean(held[way]);
            if (timing==Timing::Held) wait(30);
            if (timing==Timing::Early) {
                wait(8);
                player.lean({});
                wait(3);
            }
            player.strike(game,heavy);
            if (timing==Timing::Late) {
                wait(4);
                player.lean(held[way]);
            }
            wait(1);
            player.lean({});
            const Action expected=strikeFor(directions[way],heavy,hero), given=game.encounter()->player.action;
            if (given==expected) continue;
            std::fprintf(stderr,"%s, %s, %s, %s attack: expected %s but got %s.\n",slugs[who],deviceNames[static_cast<std::size_t>(device)],
                         ways[way],heavy ? "heavy" : "light",strikeName(expected,hero),strikeName(given,hero));
            std::fprintf(stderr,"The direction was %s.\n",timingNames[static_cast<std::size_t>(timing)]);
            return false;
        }
    return true;
}

constexpr int cellWidth=width/5, cellHeight=height/2;
using Cell=std::vector<Uint32>;

// The part of the screen around a fighter, as the window shows it.
Cell read(SDL_Renderer* renderer, Vec feet) {
    SDL_Rect port{};
    float across=1, down=1;
    SDL_RenderGetViewport(renderer,&port);
    SDL_RenderGetScale(renderer,&across,&down);
    const SDL_Rect area{static_cast<int>((feet.x-70+port.x)*across),static_cast<int>((feet.y-195+port.y)*down),
        static_cast<int>(cellWidth*across),static_cast<int>(cellHeight*down)};
    Cell pixels(static_cast<std::size_t>(area.w*area.h));
    if (SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),area.w*4)!=0) pixels.clear();
    return pixels;
}

// How much of the picture is plainly different, from none to all of it.
float difference(const Cell& a, const Cell& b) {
    if (a.empty() || a.size()!=b.size()) return 0;
    std::size_t changed=0;
    for (std::size_t i=0;i<a.size();++i) {
        const auto channel=[](Uint32 color,int shift) { return static_cast<int>(color>>shift & 255); };
        int gap=0;
        for (const int shift : {0,8,16}) gap=std::max(gap,std::abs(channel(a[i],shift)-channel(b[i],shift)));
        changed+=gap>32;
    }
    return static_cast<float>(changed)/a.size();
}

// A strike on a foe caught off its guard, up to the moment it lands or a little beyond.
Battle land(Character hero, Toward way, bool heavy, float beyond=0, EnemyType type=EnemyType::Raker) {
    constexpr std::array held{Vec{},Vec{1,0},Vec{0,-1},Vec{0,1},Vec{-1,0}};
    Expedition run;
    run.character=hero;
    Battle battle(1,run);
    battle.time=4;
    battle.enemies.resize(1);
    battle.player.position={400,356};
    auto& foe=battle.enemies.front();
    foe.type=type;
    foe.body.position={462,352};
    foe.body.facing=foe.body.aim={-1,0};
    foe.body.health=foe.body.maxHealth=400;
    Input input{held[static_cast<std::size_t>(way)]};
    (heavy ? input.heavy : input.light)=true;
    battle.update(tick,input);
    const float impact=attackProfile(battle.player.action,hero)->impact;
    while (battle.player.timer<impact) {
        foe.body.action=Action::Recover;
        foe.body.timer=0;
        battle.update(tick,{});
    }
    for (float after=0;after<beyond;after+=tick) {
        battle.update(tick,{});
        while (battle.frozen()>0) battle.update(tick,{});
    }
    return battle;
}

bool writeSheet(const std::vector<Cell>& cells, const std::filesystem::path& path) {
    Sdl<SDL_Surface,SDL_FreeSurface> sheet(SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
    if (!sheet) return false;
    for (std::size_t i=0;i<cells.size();++i) {
        if (cells[i].size()!=static_cast<std::size_t>(cellWidth*cellHeight)) return false;
        auto* corner=static_cast<Uint8*>(sheet->pixels)+static_cast<int>(i/5)*cellHeight*sheet->pitch+static_cast<int>(i%5)*cellWidth*4;
        for (int row=0;row<cellHeight;++row)
            std::copy_n(cells[i].data()+row*cellWidth,cellWidth,reinterpret_cast<Uint32*>(corner+row*sheet->pitch));
    }
    return SDL_SaveBMP(sheet.get(),path.string().c_str())==0;
}

bool verifyLooks(SDL_Renderer* renderer, View& view, const std::filesystem::path& captures) {
    const auto show=[&](Battle battle,CharacterPixels pixels,Vec feet,bool bare) {
        Options options;
        options.characterPixels=pixels;
        if (bare) {
            // The same weather, a still camera and no debris, so that only the fighters can differ.
            options.shake=false;
            battle.time=5;
            battle.particles.clear();
        }
        Expedition run;
        run.character=battle.character;
        view.draw(Screen::Field,run,1,0,true,&battle,options,-1,false,battle.time,0,"",SaveIssue::None);
        return read(renderer,feet);
    };
    // Every strike is drawn as it lands, at the coarsest size a player can pick.
    constexpr float enough=.10f;
    for (const auto hero : playableCharacters) {
        std::vector<Cell> cells, sheet;
        std::vector<Action> strikes;
        for (const bool heavy : {false,true}) for (const Toward way : directions) {
            const Battle battle=land(hero,way,heavy);
            const Vec feet{400,356};
            if (!captures.empty()) sheet.push_back(show(battle,CharacterPixels::MatchArena,feet,false));
            const Action strike=battle.player.action;
            if (std::find(strikes.begin(),strikes.end(),strike)!=strikes.end()) continue;
            strikes.push_back(strike);
            cells.push_back(show(battle,CharacterPixels::Four,feet,true));
        }
        for (std::size_t i=0;i<cells.size();++i) for (std::size_t j=0;j<i;++j) {
            const float share=difference(cells[i],cells[j]);
            if (share>=enough) continue;
            std::fprintf(stderr,"%s: %s and %s look alike at 4 px.\n",slugs[static_cast<std::size_t>(hero)],
                         strikeName(strikes[i],hero),strikeName(strikes[j],hero));
            return false;
        }
        if (!captures.empty() && !writeSheet(sheet,captures/(std::string("strikes-")+slugs[static_cast<std::size_t>(hero)]+".bmp"))) return false;
    }

    // What a blow does to a body has to show on the body alone, at once or a moment later.
    struct Hit { Toward way; bool heavy; Blow blow; };
    constexpr std::array hits{Hit{Toward::Neutral,false,Blow::Reel},Hit{Toward::Forward,false,Blow::Jolt},Hit{Toward::Up,false,Blow::Launch},
        Hit{Toward::Down,false,Blow::Trip},Hit{Toward::Down,true,Blow::Slam}};
    std::array<std::array<Cell,hits.size()>,2> bodies;
    for (std::size_t moment=0;moment<bodies.size();++moment) for (std::size_t i=0;i<hits.size();++i) {
        Battle battle=land(Character::Knight,hits[i].way,hits[i].heavy,moment==0 ? .03f : .20f);
        auto& foe=battle.enemies.front().body;
        if (foe.action!=Action::Stagger || foe.blow!=hits[i].blow) {
            std::fprintf(stderr,"%s does not have the effect it should.\n",strikeName(strikeFor(hits[i].way,hits[i].heavy,Character::Knight),Character::Knight));
            return false;
        }
        battle.rift={};
        battle.player.action=Action::Idle;
        battle.player.position={200,356};
        foe.position={462,352};
        foe.slide={};
        bodies[moment][i]=show(battle,CharacterPixels::Four,foe.position,true);
    }
    for (std::size_t i=0;i<hits.size();++i) for (std::size_t j=0;j<i;++j) {
        const float share=std::max(difference(bodies[0][i],bodies[0][j]),difference(bodies[1][i],bodies[1][j]));
        if (share>=enough*.5f) continue;
        std::fprintf(stderr,"Blows %zu and %zu leave a foe looking the same.\n",i,j);
        return false;
    }
    if (captures.empty()) return true;
    std::vector<Cell> sheet;
    for (const float beyond : {.04f,.26f}) for (const auto& hit : hits)
        sheet.push_back(show(land(Character::Knight,hit.way,hit.heavy,beyond),CharacterPixels::MatchArena,{430,356},false));
    return writeSheet(sheet,captures/"strike-reactions.bmp");
}

} // namespace

bool smokeStrikes(SDL_Renderer* renderer, View& view, Sound& sound, const std::filesystem::path& captures) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    const int device=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
        SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
    if (device<0) return false;
    bool ok=false;
    {
        Sdl<SDL_GameController,SDL_GameControllerClose> pad(SDL_GameControllerOpen(device),SDL_GameControllerClose);
        ok=pad && verifyInput(view,sound,pad.get());
    }
    const bool detached=SDL_JoystickDetachVirtual(device)==0;
    SDL_FlushEvents(SDL_FIRSTEVENT,SDL_LASTEVENT);
    return ok && detached && verifyLooks(renderer,view,captures);
}

} // namespace tideward
