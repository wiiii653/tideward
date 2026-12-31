#include "view_scene.hpp"
#include "input_bindings.hpp"

namespace tideward {
using namespace drawing;

View::View(SDL_Renderer* r) : renderer(r), scenery(std::make_unique<Scenery>(r)) {
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    chartSheet(0);
    while (!scenery->complete(titleTheme)) scenery->prepare(titleTheme);
    const auto canvas=[r](int w,int h) {
        auto* texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,w,h);
        if (texture) SDL_SetTextureScaleMode(texture,SDL_ScaleModeNearest);
        return texture;
    };
    const auto surface=[&](int unit) {
        Surface made{canvas(width/unit,height/unit),canvas(256/unit,256/unit),
                     canvas(figureWidth/unit,figureHeight/unit),canvas(figureWidth/unit,figureHeight/unit)};
        if (made.scratch) SDL_SetTextureBlendMode(made.scratch,SDL_BLENDMODE_BLEND);
        if (made.shape) SDL_SetTextureBlendMode(made.shape,SDL_BLENDMODE_BLEND);
        if (made.edge) SDL_SetTextureBlendMode(made.edge,SDL_BLENDMODE_ADD);
        return made;
    };
    sharp=surface(1);
    pixel=surface(2);
    coarse=surface(4);
    badge=canvas(44,44);
    constexpr int shadeWidth=width/4, shadeHeight=height/4;
    crtShade=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_STATIC,shadeWidth,shadeHeight);
    if (crtShade) {
        std::vector<std::uint32_t> shade(shadeWidth*shadeHeight);
        for (int y=0;y<shadeHeight;++y) {
            for (int x=0;x<shadeWidth;++x) {
                const float dx=2.f*x/(shadeWidth-1)-1, dy=2.f*y/(shadeHeight-1)-1;
                shade[y*shadeWidth+x]=static_cast<std::uint32_t>(98*ease((dx*dx+dy*dy-.32f)/1.68f));
            }
        }
        SDL_UpdateTexture(crtShade,nullptr,shade.data(),shadeWidth*sizeof(shade[0]));
        SDL_SetTextureBlendMode(crtShade,SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(crtShade,SDL_ScaleModeLinear);
    }
    SDL_RendererInfo info{};
    software=SDL_GetRendererInfo(r,&info)!=0 || (info.flags&SDL_RENDERER_SOFTWARE)!=0;
}

View::~View() {
    for (const auto& sheet : charts) if (sheet.map) SDL_DestroyTexture(sheet.map);
    for (auto* texture : {badge,crtShade,frame}) if (texture) SDL_DestroyTexture(texture);
    for (const auto& surface : {pixel,sharp,coarse})
        for (auto* texture : {surface.canvas,surface.scratch,surface.shape,surface.edge}) if (texture) SDL_DestroyTexture(texture);
}

bool View::ready() const { return charts[0].map!=nullptr; }

bool View::setIntegerScale(bool enabled) {
    return SDL_RenderSetIntegerScale(renderer,enabled ? SDL_TRUE : SDL_FALSE)==0;
}

bool View::setVSync(bool enabled) {
    return SDL_RenderSetVSync(renderer,enabled ? 1 : 0)==0;
}

bool View::vsyncEnabled() const {
    SDL_RendererInfo info{};
    return SDL_GetRendererInfo(renderer,&info)==0 && (info.flags&SDL_RENDERER_PRESENTVSYNC)!=0;
}

void View::openFrame() {
    framed=false;
    float scale=1;
    SDL_RenderGetScale(renderer,&scale,nullptr);
    const bool whole=std::abs(scale-std::round(scale))<.01f;
    // Between one and two window pixels per line, scanlines would only beat against the window.
    scanlines=whole || scale>=2;
    if (whole) return;
    // The software renderer pays for every pixel, so it only goes as far as the canvas itself.
    const int unit=software ? 1 : static_cast<int>(std::ceil(scale));
    if (!frame || unit!=frameScale) {
        if (frame) SDL_DestroyTexture(frame);
        frame=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width*unit,height*unit);
        frameScale=unit;
        if (!frame) return;
        SDL_SetTextureBlendMode(frame,SDL_BLENDMODE_NONE);
        SDL_SetTextureScaleMode(frame,SDL_ScaleModeLinear);
    }
    framed=true;
    toFrame();
}

void View::toFrame() {
    SDL_SetRenderTarget(renderer,framed ? frame : nullptr);
    if (framed) SDL_RenderSetScale(renderer,static_cast<float>(frameScale),static_cast<float>(frameScale));
}

void View::closeFrame() {
    if (!framed) return;
    framed=false;
    toFrame();
    SDL_RenderCopy(renderer,frame,nullptr,nullptr);
}

// Faint scanlines on the lower half of each art pixel recall a CRT without hiding detail. The CRT filter
// deepens them, and keeps them in a window of any size.
void View::scan(SDL_Rect area) {
    if (!pixelArt || !(scanlines || crt)) return;
    std::array<SDL_Rect,height/2> lines;
    int count=0;
    for (int y=area.y+1;y<area.y+area.h;y+=2) lines[static_cast<std::size_t>(count++)]={area.x,y,area.w,1};
    SDL_SetRenderDrawColor(renderer,0,0,0,crt ? 62 : 26);
    SDL_RenderFillRects(renderer,lines.data(),count);
}

// Puts a part of the stage on the screen. With the CRT filter, a little red strays to one side of it and a
// little blue to the other.
void View::project(SDL_Texture* stage, SDL_Rect from, SDL_Rect to) {
    if (crt) SDL_SetTextureColorMod(stage,239,255,239);
    SDL_RenderCopy(renderer,stage,&from,&to);
    if (!crt) return;
    const SDL_Rect left{to.x-1,to.y,to.w,to.h}, right{to.x+1,to.y,to.w,to.h};
    SDL_RenderSetClipRect(renderer,&to);
    SDL_SetTextureBlendMode(stage,SDL_BLENDMODE_ADD);
    SDL_SetTextureColorMod(stage,16,0,0);
    SDL_RenderCopy(renderer,stage,&from,&left);
    SDL_SetTextureColorMod(stage,0,0,16);
    SDL_RenderCopy(renderer,stage,&from,&right);
    SDL_SetTextureBlendMode(stage,SDL_BLENDMODE_NONE);
    SDL_SetTextureColorMod(stage,255,255,255);
    SDL_RenderSetClipRect(renderer,nullptr);
}

namespace {
std::vector<DeferredText> stagedText;
}

Stage drawing::characterStage;
Mood drawing::mood;

// Scenes are drawn to an offscreen stage: half resolution for pixel art, so polygons share
// the backdrop's pixel grid. Text is deferred and drawn sharp once the stage is scaled up.
SDL_Texture* View::beginStage() {
    const Surface& surface=pixelArt ? pixel : sharp;
    SDL_Texture* stage=surface.canvas;
    if (!stage || SDL_SetRenderTarget(renderer,stage)!=0) return nullptr;
    if (pixelArt) SDL_RenderSetScale(renderer,.5f,.5f);
    SDL_SetRenderDrawColor(renderer,ink.r,ink.g,ink.b,ink.a);
    SDL_RenderClear(renderer);
    stagedText.clear();
    deferredText=&stagedText;
    drawing::stage={stage,surface.scratch,pixelArt ? .5f : 1.f,surface.shape,surface.edge};
    return stage;
}

void View::setCharacterPixels(CharacterPixels pixels) {
    if (!drawing::stage.target) return;
    switch (pixels) {
    case CharacterPixels::MatchArena:
        break;
    case CharacterPixels::Off:
        // Keep the arena already drawn on its pixel grid, then draw figures at native resolution.
        if (pixelArt && sharp.canvas && SDL_SetRenderTarget(renderer,sharp.canvas)==0) {
            SDL_RenderSetScale(renderer,1,1);
            SDL_RenderCopy(renderer,pixel.canvas,nullptr,nullptr);
            drawing::stage={sharp.canvas,sharp.scratch,1,sharp.shape,sharp.edge};
        }
        break;
    case CharacterPixels::Two:
        if (!pixelArt && pixel.canvas) characterStage={pixel.canvas,pixel.scratch,.5f,pixel.shape,pixel.edge};
        break;
    case CharacterPixels::Four:
        if (coarse.canvas) characterStage={coarse.canvas,coarse.scratch,.25f,coarse.shape,coarse.edge};
        break;
    }
}

void View::endStage(SDL_Texture* stage, float zoom, Vec focus) {
    if (!stage) return;
    deferredText=nullptr;
    drawing::stage={};
    characterStage={};
    mood={};
    toFrame();
    const int stageWidth=pixelArt ? width/2 : width;
    const int stageHeight=pixelArt ? height/2 : height;
    const float k=static_cast<float>(stageWidth)/width;
    const int w=static_cast<int>(std::round(stageWidth/std::max(1.f,zoom)));
    const int h=static_cast<int>(std::round(stageHeight/std::max(1.f,zoom)));
    const SDL_Rect source{
        std::clamp(static_cast<int>(std::round(focus.x*k-w*.5f)),0,stageWidth-w),
        std::clamp(static_cast<int>(std::round(focus.y*k-h*.5f)),0,stageHeight-h),w,h};
    const int upscale=pixelArt && stage==sharp.canvas ? 2 : 1;
    const SDL_Rect crop{source.x*upscale,source.y*upscale,source.w*upscale,source.h*upscale};
    project(stage,crop,{0,0,width,height});
    if (crt && crtShade) SDL_RenderCopy(renderer,crtShade,nullptr,nullptr);
    const Canvas cv{renderer};
    scan({0,0,width,height});
    const float sx=static_cast<float>(stageWidth)/w, sy=static_cast<float>(stageHeight)/h;
    for (const auto& label : stagedText)
        text(cv,{(label.position.x-source.x/k)*sx,(label.position.y-source.y/k)*sy},label.value,label.scale,label.color);
    stagedText.clear();
}

void View::insetStage(SDL_Texture* stage, SDL_Rect area) {
    if (!stage) return;
    deferredText=nullptr;
    drawing::stage={};
    mood={};
    toFrame();
    const int unit=pixelArt ? 2 : 1;
    const SDL_Rect from{area.x/unit,area.y/unit,area.w/unit,area.h/unit};
    project(stage,from,area);
    scan(area);
}

// A place with nobody in it.
void View::place(const Canvas& cv, int theme, float time) {
    const float pan=.4f*std::sin(time*.13f);
    scenery->sky(cv,theme,pan);
    scenery->near(cv,theme,pan,time);
    std::vector<Light> lights;
    sceneLamps(lights,theme,time,false);
    lights.push_back({{480,360},420,{255,240,220,255},.24f});
    if (theme!=titleTheme) scenery->floor(cv,theme,lights,0,time);
}

void View::vista(int theme, float time, Uint8 shade) {
    auto* stage=beginStage();
    const Canvas cv{renderer};
    if (theme==titleTheme) coast(cv,time,false);
    else place(cv,theme,time);
    scenery->front(cv,theme,0);
    cv.rect(0,0,width,height,alpha(ink,shade));
    endStage(stage);
}

// Everything in a fight that gives light: the hero's lamp, spells, fires and warnings.
static std::vector<Light> arenaLights(const Battle& battle, const Options& options, float pulse) {
    std::vector<Light> lights;
    lights.reserve(48);
    const int theme=sites[static_cast<std::size_t>(battle.node)].theme;
    sceneLamps(lights,theme,battle.time,options.reduceFlashes);
    constexpr std::array<Color,4> lamps{{{255,226,184,255},{255,220,190,255},{206,228,255,255},{255,204,160,255}}};
    const auto& player=battle.player;
    const float alive=player.health>0 ? 1.f : 1-ease(player.fall/1.1f);
    const auto lamp=lamps[static_cast<std::size_t>(battle.character)];
    lights.push_back({player.position,250,lamp,.52f*alive});
    lights.push_back({player.position,130,lamp,.42f*alive});
    if (battle.riposte>0) lights.push_back({player.position,150,teal,.5f});
    if (pulse>0) lights.push_back({player.position,900,amber,1.2f*pulse});

    const float flash=options.reduceFlashes ? .3f : 1.f;
    const auto struck=[&](const Fighter& fighter,Color hue) {
        if (fighter.impactFlash>0) lights.push_back({fighter.position,240,hue,flash*fighter.impactFlash/Fighter::impactFlashDuration});
    };
    struck(player,{255,150,130,255});
    const Color threat=threatColor(options.accessibleColors);
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();++i) {
        const auto& body=battle.enemies[i].body;
        struck(body,{255,244,214,255});
        if (body.health<=0) continue;
        lights.push_back({body.position,128,{206,214,224,255},.24f});
        if (body.action==Action::Windup)
            lights.push_back({body.position+body.aim*(body.warningReach*.45f),body.warningReach*1.5f,threat,.25f+.55f*ease(body.windup)});
        else if (body.action==Action::Strike) lights.push_back({body.position+body.aim*40,170,{255,190,150,255},.7f*flash});
        if (airborne(body.action)) lights.push_back({body.position,DrakeDive::radius*2.4f,threat,.6f});
    }

    for (const auto& surge : battle.surges) {
        if (surge.age<0) continue;
        const float charge=ease(surge.age/surge.warning()), since=surge.age-surge.warning();
        const bool live=since>=0;
        const float power=live ? 1.1f*(1-ease(since/Surge::afterglow)) : .18f+.36f*charge;
        const Color hue=surge.kind==TerrainHazard::Fire && live ? fireGold : hazardColor(surge.kind,options.accessibleColors);
        if (surge.beam()) {
            for (float x=30;x<980;x+=118) {
                const Vec p=surge.position+surge.aim*x;
                if (p.x>-120 && p.x<1080 && p.y>120 && p.y<620) lights.push_back({p,120+surge.radius*1.3f,hue,power*.72f});
            }
        } else if (surge.kind==TerrainHazard::Current) {
            const int count=surge.vertical ? 3 : 7;
            for (int i=0;i<count;++i) {
                const Vec p=surge.vertical ? Vec{surge.position.x,264.f+i*82} : Vec{140.f+i*114,surge.position.y};
                lights.push_back({p,surge.radius*2.6f,hue,power*.42f});
            }
        } else lights.push_back({surge.position,surge.radius*(live ? 2.7f : 1.9f),hue,power,.8f});
    }

    const auto* attack=castsSpells(battle.character) ? attackProfile(player.action,battle.character) : nullptr;
    if (attack && player.timer<attack->activeEnd+.12f) {
        const bool released=player.timer>=attack->impact;
        const float power=released ? 1.2f*(1-ease((player.timer-attack->impact)/(attack->activeEnd+.12f-attack->impact))) : .5f*ease(player.timer/attack->impact);
        const Color hue=battle.character==Character::Wizard ? frostAccent : flameAccent;
        if (attack->blast>0) lights.push_back({battle.mark,attack->blast*3.2f+90,hue,power*1.15f});
        else if (attack->laneWidth>0) for (int i=1;i<=3;++i)
            lights.push_back({player.position+player.aim*(attack->reach*i/3.f),attack->laneWidth*3+90,hue,power*.8f});
        else lights.push_back({player.position+player.aim*(attack->cone<=-1 ? 0.f : attack->reach*.6f),attack->reach*1.5f,hue,power});
    }

    if (battle.rift.age<.3f) lights.push_back({battle.rift.position,battle.rift.radius*4.6f,
        castsSpells(battle.character) ? battle.character==Character::Wizard ? frostAccent : flameAccent : Color{255,236,200,255},
        1.15f*flash*(1-ease(battle.rift.age/.3f))});

    constexpr std::array<Color,4> powers{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
    for (const auto& pickup : battle.pickups) lights.push_back({pickup.position,96,powers[static_cast<std::size_t>(pickup.kind)],.46f});
    if (battle.keyPickup) lights.push_back({*battle.keyPickup,190,courtKeyColors[static_cast<std::size_t>(sites[static_cast<std::size_t>(battle.node)].region)],.8f});
    if (battle.warpstonePickup) lights.push_back({*battle.warpstonePickup,230,warpstoneColor,.9f});
    if (battle.bossDefeat>0) lights.push_back({battle.enemies.back().body.position,420,
        courtKeyColors[static_cast<std::size_t>(sites[static_cast<std::size_t>(battle.node)].region)],battle.bossDefeat});
    return lights;
}

// The rules stop with the last blow. On screen the rain keeps falling, the swing that felled the hero
// follows through and whoever dealt it comes to rest. This is a copy: none of it reaches the rules.
static Battle settled(Battle battle) {
    const float since=battle.aftermath;
    battle.time+=since;
    battle.petrified=std::max(0.f,battle.petrified-since);
    battle.player.flash=std::max(0.f,battle.player.flash-since);
    for (auto& enemy : battle.enemies) {
        auto& body=enemy.body;
        if (body.health<=0) continue;
        body.flash=std::max(0.f,body.flash-since);
        body.gait+=since*5;
        body.pace*=1-ease(since/.16f);
        constexpr float relax=.24f, crouch=DrakeDive::recovery-DrakeDive::leapBack;
        switch (body.action) {
        case Action::Windup:
            body.windup*=1-ease(since/relax);
            if (since>=relax) body.action=Action::Idle;
            break;
        case Action::Strike:
            body.timer+=since;
            if (body.timer<=.16f) break;
            body.timer-=.16f;
            body.previousAction=Action::Strike;
            body.action=Action::Recover;
            break;
        case Action::Breathe:
            body.timer+=since;
            if (body.timer>=(enemy.type==EnemyType::Caller ? .54f : Surge::fireWarning+Surge::afterglow)) body.action=Action::Idle;
            break;
        case Action::Landed:
            body.timer=body.timer<crouch ? std::min(body.timer+since,crouch) : body.timer+since;
            if (body.timer>=DrakeDive::recovery) body.action=Action::Idle;
            break;
        case Action::Takeoff:
        case Action::Dive:
            break;
        default:
            body.timer+=since;
        }
    }
    for (auto& surge : battle.surges) surge.age+=since;
    battle.surges.erase(std::remove_if(battle.surges.begin(),battle.surges.end(),[](const Surge& surge) {
        return surge.age>=surge.warning()+Surge::afterglow;
    }),battle.surges.end());
    return battle;
}

void View::field(const Battle& fight, const Options& options, int lesson, bool replay, float pulse, bool showControls, bool covered) {
    std::optional<Battle> rest;
    if (fight.aftermath>0) rest=settled(fight);
    const Battle& battle=rest ? *rest : fight;
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    const int writing=options.hudText==HudText::Large ? 2 : 1;
    const FinisherCue cue=finisherCue(battle);
    paintBadge(battle);
    beginStage();
    const float r=options.shake ? battle.shake : 0;
    const Vec shake{r*21*std::sin(r*114),r*13*std::cos(r*157)};
    const Canvas world{renderer,shake,options.accessibleColors,options.reduceFlashes};
    const int theme=sites[battle.node].theme;
    // The view leans after the hero, so distance slides behind the floor.
    const float pan=std::clamp((battle.player.position.x-480)/374,-1.f,1.f);
    const float storm=lightning(battle,options.reduceFlashes);
    const bool bossPressure=(sites[battle.node].kind==Kind::Boss || battle.drakeIntercepted)
        && (!battle.surges.empty() || std::any_of(battle.enemies.begin(),battle.enemies.end(),[](const Enemy& enemy) {
            return enemy.body.health>0 && (airborne(enemy.body.action) || enemy.body.action==Action::Windup);
        }));
    scenery->sky(cv,theme,pan);
    lightningBolt(cv,battle,storm);
    scenery->near(world,theme,pan,battle.time);
    scenery->floor(world,theme,arenaLights(battle,options,pulse),storm*.45f,battle.time);
    if (options.gore) stains(world,battle);
    debris(world,battle,options.gore,bossPressure,false);
    constexpr std::array<Color,4> powerColors{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
    constexpr std::array<const char*,4> powerNames{"VITALITY","STAMINA","FURY","WARD"};
    constexpr std::array<const char*,4> powerSymbols{"+","S","F","W"};
    // The last blow has the stage to itself; what it leaves behind is offered once it is over.
    const Fighter* victim=finalVictim(battle);
    const bool closing=victim && lesson<0;
    const bool collecting=battle.collecting() && !closing;
    const Enemy* boss=nullptr;
    if (battle.waveStart<battle.enemies.size()) {
        const auto& lead=battle.enemies[battle.waveStart];
        if (lead.body.health>0 && (lead.type==EnemyType::Drake
            || (battle.fightingSite() && sites[battle.node].kind==Kind::Boss))) boss=&lead;
    }
    if (boss) {
        const float arrival=1-ease((battle.time-battle.waveStartedAt)/.76f);
        if (arrival>0) {
            const auto floor=boss->body.position+Vec{0,3};
            world.disk(floor,54+23*(1-arrival),16+10*(1-arrival),alpha(teal,static_cast<Uint8>(77*arrival)),false);
            world.disk(floor,42,12,alpha(cream,static_cast<Uint8>(38*arrival)));
        }
    }
    const auto drawPickups=[&]() {
        std::vector<SDL_FRect> labels;
        labels.reserve(battle.pickups.size());
        for (const auto& pickup : battle.pickups) {
            const auto i=static_cast<int>(pickup.kind);
            const auto tint=powerColors[i];
            const auto floor=pickup.position;
            const auto p=floor+Vec{0,-12-std::sin(battle.time*5)*3};
            markerSparks(world,floor,battle.time+floor.x*.02f,tint,16,30);
            world.disk(floor,collecting ? 20 : 12,collecting ? 8 : 5,alpha(tint,collecting ? 211 : 155),false);
            world.diamond(p,13,outline);
            world.diamond(p,10,tint);
            center(world,p.x,p.y-3,powerSymbols[i],1,ink);
            const float span=textWidth(powerNames[i],writing)+8;
            SDL_FRect label{floor.x-span*.5f,floor.y+8,span,4+7.f*writing};
            const auto occupied=[&] {
                return std::any_of(labels.begin(),labels.end(),[&](const SDL_FRect& other) {
                    return SDL_HasIntersectionF(&label,&other)==SDL_TRUE;
                });
            };
            while (label.y+label.h<=475 && occupied()) label.y+=label.h;
            if (label.y+label.h>475) {
                label.y=floor.y-label.h-28;
                while (occupied()) label.y-=label.h;
            }
            labels.push_back(label);
        }
        // Names are written over the whole scene, so one steps aside for whoever stands in front of it.
        const auto covered=[&](const SDL_FRect& label) {
            const auto over=[&](const Fighter& body) {
                return body.health>0 && body.position.y>label.y && body.position.y<label.y+label.h+84
                    && std::abs(body.position.x-label.x-label.w*.5f)<label.w*.5f+20;
            };
            return over(battle.player) || std::any_of(battle.enemies.begin(),battle.enemies.end(),
                [&](const Enemy& enemy) { return over(enemy.body); });
        };
        for (std::size_t n=0;n<labels.size();++n) {
            const auto& label=labels[n];
            if (!collecting && covered(label)) continue;
            const auto i=static_cast<int>(battle.pickups[n].kind);
            world.rect(label.x,label.y,label.w,label.h,alpha(ink,228));
            center(world,label.x+label.w*.5f,label.y+2,powerNames[i],writing,powerColors[i]);
        }
    };
    // A key or the warpstone springs out of the last blow, hangs above the fighters for a moment
    // and comes down to be taken.
    const float since=closing ? victim->fall : .7f;
    const float spring=96*ease(since/.18f)*(1-ease((since-.5f)/.2f));
    const bool rewarded=since>0 && (battle.keyPickup || battle.warpstonePickup);
    const Vec rewardFloor=battle.keyPickup ? *battle.keyPickup : battle.warpstonePickup.value_or(Vec{});
    const Vec rewardSpot=rewardFloor+Vec{0,-28-spring-std::sin(battle.time*5)*4};
    const Color rewardHue=battle.keyPickup ? courtKeyColors[sites[battle.node].region] : warpstoneColor;
    if (rewarded) {
        markerSparks(world,rewardFloor,battle.time,rewardHue,25,48);
        world.disk(rewardFloor,27,9,alpha(rewardHue,185),false);
        world.segment(rewardFloor,rewardSpot,5,alpha(rewardHue,80));
    }
    const Surge* fire=nullptr;
    for (const auto& surge : battle.surges) {
        if (surge.age<0) continue;
        if (surge.kind==TerrainHazard::Fire) {
            fire=&surge;
            fireLane(world,surge);
            continue;
        }
        if (surge.kind==TerrainHazard::Gaze) gazeLane(world,surge);
        else if (surge.kind==TerrainHazard::Current) currentLane(world,surge);
        else surgeRing(world,surge);
    }
    for (const auto& enemy : battle.enemies) {
        const auto& body=enemy.body;
        warningArc(world,body);
        if (!airborne(body.action)) continue;
        diveRing(world,body);
    }
    rift(world,battle,false);
    spell(world,battle,Turn::Floor);
    if (!collecting) drawPickups();
    struct Layer { Fighter body; int style; bool health; };
    std::vector<Layer> layers;
    layers.reserve(battle.enemies.size());
    for (const auto& enemy : battle.enemies) {
        const int style=battle.node==mirrorWarden && enemy.type==EnemyType::Regent
            ? wardenStyle : enemyStyle(enemy.type);
        Fighter body=staged(battle,enemy);
        if (&enemy.body==victim) body.fall=finalBlowFall(body.fall);
        // Whoever is struck shivers while the world holds still.
        if (options.shake && battle.frozen()>0 && body.impactFlash>0)
            body.position.x+=static_cast<int>(battle.frozen()*120)%2 ? 3.f : -3.f;
        layers.push_back({body,style,&enemy!=boss});
    }
    std::sort(layers.begin(),layers.end(),[](const Layer& a,const Layer& b) {
        return a.body.position.y < b.body.position.y;
    });
    std::array<const Fighter*,8> struck{};
    std::array<int,8> struckStyles{};
    std::size_t struckCount=0;
    if (cue.connected) for (const auto& layer : layers) if (layer.body.impactFlash>0 && struckCount<struck.size()) {
        struck[struckCount]=&layer.body;
        struckStyles[struckCount++]=layer.style;
    }
    const Fighter hero=staged(battle);
    if (battle.riposte>0) {
        world.ring(hero.position,34,11,2,alpha(teal,184));
        world.diamond(hero.position+Vec{0,16},3,teal);
    }
    footwork(world,battle,hero,false);
    setCharacterPixels(options.characterPixels);
    mood=sceneMood(theme);
    for (const auto& layer : layers) {
        if (layer.style==drakeStyle) drake(world,layer.body,fire,options.gore,layer.health);
        else figure(world,layer.body,layer.style,options.gore,1.f,layer.health);
    }
    spell(world,battle,Turn::Behind);
    dodgeTrail(world,hero,playerStyle(battle.character));
    finisherWindup(world,hero,cue,playerStyle(battle.character));
    figure(world,hero,playerStyle(battle.character),options.gore);
    footwork(world,battle,hero,true);
    rift(world,battle,true);
    debris(world,battle,options.gore,bossPressure,true);
    hits(world,battle,hero,cue.connected);
    finisherImpact(world,hero,cue,struck.data(),struckCount,playerStyle(battle.character),struckStyles.data(),options.gore);
    spell(world,battle,Turn::Front);
    if (battle.petrified>0) {
        world.disk(hero.position+Vec{0,-28},30,36,alpha({195,202,162,255},128));
        center(world,hero.position.x,hero.position.y-75-7.f*writing,"PETRIFIED",writing,cream);
    }
    if (collecting) drawPickups();
    if (rewarded) {
        world.disk(rewardSpot,battle.keyPickup ? 25 : 22,battle.keyPickup ? 17 : 22,alpha(ink,220));
        if (battle.keyPickup) keyIcon(world,rewardSpot,2.1f,rewardHue);
        else warpstoneIcon(world,rewardSpot,1.35f);
    }
    if (sites[battle.node].modifier==SiteModifier::Mist && battle.fightingSite()) fog(cv,battle.time);
    scenery->front(world,theme,pan);
    weather(cv,battle,bossPressure);
    if (pulse > 0) {
        cv.disk(battle.player.position,180*(1.15f-pulse),125*(1.15f-pulse),alpha(amber,static_cast<Uint8>(100*pulse)),false);
        if (!options.reduceFlashes) cv.rect(0,0,960,462,alpha(amber,static_cast<Uint8>(pulse*31)));
    }

    if (battle.bossDefeat>0) {
        const auto& fallen=battle.enemies.back().body;
        const float age=1.2f-battle.bossDefeat;
        const float opacity=1-ease(age/1.2f);
        const auto color=courtKeyColors[sites[battle.node].region];
        world.glow(fallen.position,76+62*age,25+14*age,alpha(color,static_cast<Uint8>(102*opacity)));
        world.disk(fallen.position,20+83*age,7+26*age,alpha(color,static_cast<Uint8>(145*opacity)),false);
    }
    endStage(drawing::stage.target,options.shake ? finisherZoom(cue) : 1.f,cue.focus);
    hud(fight,options,lesson,replay,showControls,covered);
    if (closing && !covered) {
        // The banner keeps clear of heads, and of a reward in the air.
        constexpr std::array<float,4> heights{100,96,142,118};
        const float heads=std::min(hero.position.y-heights[static_cast<std::size_t>(battle.character)],victim->position.y-90);
        const bool low=(rewarded || heads<228) && std::max(hero.position.y,victim->position.y)<384;
        finalBlowBanner(cv,*victim,cue.swinging ? cue.hue : amber,low ? 414.f : 196.f);
    }
}

void View::draw(Screen screen, const Expedition& expedition, int selected, int menu,
                bool hasExpedition, const Battle* battle, const Options& options, int lesson, bool replay,
                float time, float pulse, std::string_view message, SaveIssue saveIssue, float curtain, bool awaitingBinding, Challenge challenge) {
    const Canvas cv{renderer};
    pixelArt=options.pixelArt;
    crt=pixelArt && options.crt;
    cv.color(ink);
    SDL_RenderClear(renderer);
    openFrame();
    if (framed) {
        cv.color(ink);
        SDL_RenderClear(renderer);
    }
    switch (screen) {
    case Screen::Title: title(menu,hasExpedition,expedition.character,time); break;
    case Screen::CharacterSelect: characterSelect(menu,time); break;
    case Screen::Chart:
    case Screen::ChartPaused:
        chart(expedition,selected,time,challenge,!message.empty() && screen==Screen::Chart);
        scenery->prepare(sites[selected].theme);
        if (screen==Screen::ChartPaused) chartPause(expedition,menu);
        break;
    case Screen::Boons: boonChoice(expedition,menu,time); break;
    case Screen::Chapter: chapter(sites[selected].region,expedition.character,time); break;
    case Screen::Ending: ending(expedition,time); break;
    case Screen::Settings: settings(options,menu,time); break;
    case Screen::Bindings: bindings(options,battle ? battle->character : expedition.character,menu,awaitingBinding,time); break;
    case Screen::Field:
    case Screen::Paused:
    case Screen::Victory:
    case Screen::Defeat:
        if (battle) {
            field(*battle,options,lesson,replay,pulse,lesson>=0 || expedition.crossings<3,screen!=Screen::Field);
            if (screen!=Screen::Field) banner(screen,*battle,options,menu,lesson>=0,replay);
        }
        break;
    }
    if (curtain>0) cv.rect(0,0,width,height,alpha(ink,static_cast<Uint8>(ease(curtain)*166)));
    if (!message.empty()) {
        const float w=textWidth(message,1)+20;
        const float x=screen==Screen::Chart ? 418 : 480;
        const float y=screen==Screen::Paused ? layout::saveStatus.pausedY-26 : screen==Screen::Settings || screen==Screen::Bindings ? 513 : screen==Screen::Chart ? layout::chart.hintY+3 : 446;
        panel(cv,x-w/2,y,w,20,amber,232);
        center(cv,x,y+7,message,1,amber);
    }
    if (canRetry(saveIssue) || (saveIssue==SaveIssue::Unreadable
        && (screen==Screen::Title || screen==Screen::CharacterSelect))) {
        const auto label=saveIssue==SaveIssue::Unreadable ? "CHECKPOINT COULD NOT BE LOADED"
            : saveIssue==SaveIssue::BackupFailed ? "UNSAVED / BACKUP FAILED" : "CHECKPOINT COULD NOT BE SAVED";
        const float y=screen==Screen::Paused ? layout::saveStatus.pausedY : layout::saveStatus.y;
        cv.rect(layout::saveStatus.x,y,layout::saveStatus.width,layout::saveStatus.height,pane);
        cv.frame(layout::saveStatus.x,y,layout::saveStatus.width,layout::saveStatus.height,amber);
        text(cv,{layout::saveStatus.x+9,y+7},label,1,amber);
        if (canRetry(saveIssue)) {
            cv.line({layout::saveStatus.retryX,y},{layout::saveStatus.retryX,y+layout::saveStatus.height},rule);
            text(cv,{layout::saveStatus.retryX+9,y+7},"RETRY SAVE [F5 / LS CLICK]",1,teal);
        }
    }
    closeFrame();
}

}
