#include "view_scene.hpp"
#include "input_bindings.hpp"

namespace tideward {
using namespace drawing;

View::View(SDL_Renderer* r) : renderer(r), scenery(std::make_unique<Scenery>(r)) {
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    for (int i=0;i<regionCount;i++) charts[static_cast<std::size_t>(i)]=chartBackdrop(r,i);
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
}

View::~View() {
    for (auto* texture : charts) if (texture) SDL_DestroyTexture(texture);
    for (const auto& surface : {pixel,sharp,coarse})
        for (auto* texture : {surface.canvas,surface.scratch,surface.shape,surface.edge}) if (texture) SDL_DestroyTexture(texture);
}

bool View::ready() const {
    return std::all_of(charts.begin(),charts.end(),[](auto* value) { return value != nullptr; });
}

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
    SDL_SetRenderTarget(renderer,nullptr);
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
    SDL_RenderCopy(renderer,stage,&crop,nullptr);
    const Canvas cv{renderer};
    if (pixelArt) {
        // Faint scanlines on the lower half of each art pixel recall a CRT without hiding detail.
        cv.color({0,0,0,26});
        for (int y=1;y<height;y+=2) SDL_RenderDrawLine(renderer,0,y,width,y);
    }
    const float sx=static_cast<float>(stageWidth)/w, sy=static_cast<float>(stageHeight)/h;
    for (const auto& label : stagedText)
        text(cv,{(label.position.x-source.x/k)*sx,(label.position.y-source.y/k)*sy},label.value,label.scale,label.color);
    stagedText.clear();
}

// A place with nobody in it, for screens that sit in front of one.
void View::vista(int theme, float time, Uint8 shade) {
    auto* stage=beginStage();
    const Canvas cv{renderer};
    const float pan=.4f*std::sin(time*.13f);
    scenery->sky(cv,theme,pan);
    scenery->near(cv,theme,pan,time);
    std::vector<Light> lights;
    sceneLamps(lights,theme,time,false);
    lights.push_back({{480,360},420,{255,240,220,255},.24f});
    if (theme!=titleTheme) scenery->floor(cv,theme,lights,0,time);
    scenery->front(cv,theme,pan);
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
    const Color threat=hazardColor(TerrainHazard::None,options.accessibleColors);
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
        if (battle.character==Character::Wizard) for (int i=1;i<=3;++i)
            lights.push_back({player.position+player.aim*(attack->reach*i/3.f),attack->laneWidth*3+90,hue,power*.8f});
        else lights.push_back({player.position+player.aim*(attack->heavy ? 0.f : attack->reach*.6f),attack->reach*1.5f,hue,power});
    }

    constexpr std::array<Color,4> powers{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
    for (const auto& pickup : battle.pickups) lights.push_back({pickup.position,96,powers[static_cast<std::size_t>(pickup.kind)],.46f});
    if (battle.keyPickup) lights.push_back({*battle.keyPickup,190,courtKeyColors[static_cast<std::size_t>(sites[static_cast<std::size_t>(battle.node)].region)],.8f});
    if (battle.warpstonePickup) lights.push_back({*battle.warpstonePickup,230,warpstoneColor,.9f});
    if (battle.bossDefeat>0) lights.push_back({battle.enemies.back().body.position,420,
        courtKeyColors[static_cast<std::size_t>(sites[static_cast<std::size_t>(battle.node)].region)],battle.bossDefeat});
    return lights;
}

static void bossWarnings(const Canvas& cv, const Battle& battle, const Enemy& boss) {
    const auto warning=[&](int row, const char* label, Color hue, float remaining, const char* state) {
        const float y=13.f+row*35.f;
        text(cv,{733,y},label,2,hue);
        text(cv,{936-textWidth(state,1),y+18},state,1,cream);
        bar(cv,{733,y+19},130,remaining,hue,5);
    };
    if (airborne(boss.body.action)) {
        const bool locked=boss.body.action==Action::Dive;
        warning(0,"DRAKE DIVE",hazardColor(locked ? TerrainHazard::Cinders : TerrainHazard::None,cv.accessible),
                locked ? 1-boss.body.timer/DrakeDive::warning : 1,locked ? "MOVE CLEAR" : "TRACKING");
        return;
    }

    constexpr std::array names{"","FLOOD SURGE","CINDERS","CURRENT","GAZE","FIRE BREATH"};
    std::array<const Surge*,names.size()> threats{};
    for (const auto& surge : battle.surges) {
        if (surge.age<0) continue;
        auto& next=threats[static_cast<std::size_t>(surge.kind)];
        const bool charging=surge.age<surge.warning();
        if (!next || (charging && (next->age>=next->warning() || surge.age>next->age))) next=&surge;
    }
    int row=0;
    for (std::size_t i=1;i<threats.size();++i) {
        const auto* surge=threats[i];
        if (!surge) continue;
        const bool charging=surge->age<surge->warning();
        warning(row++,names[i],hazardColor(surge->kind,cv.accessible),charging ? 1-surge->age/surge->warning() : 0,
                charging ? "INCOMING" : "IMPACT");
    }
}

static void bossHealth(const Canvas& cv, const Battle& battle, const Enemy& boss, const Options& options, bool showControls) {
    constexpr float x=220, span=520;
    const bool medusa=boss.type==EnemyType::Medusa;
    center(cv,480,486,battle.node==mirrorWarden && boss.type==EnemyType::Regent
        ? "MIRROR WARDEN" : enemyName(boss.type),2,cream);
    bar(cv,{x,510},span,boss.body.health/boss.body.maxHealth,coral,11);
    if (medusa) {
        const auto phase="PHASE "+std::to_string(battle.medusaPhase)+" / "+std::to_string(medusaPhaseThresholds.size()+1);
        text(cv,{x+span-textWidth(phase,1),492},phase,1,gazeJade);
        for (const float threshold : medusaPhaseThresholds) {
            const float edge=x+span*threshold;
            cv.rect(edge-1,509,3,13,ink);
            cv.rect(edge,507,1,17,cream);
        }
    }

    text(cv,{24,488},controlName(options,Binding::Flare)+" FLARE  "+std::to_string(battle.flares),1,battle.flares>0 ? amber : muted);
    text(cv,{779,522},"ESC / START PAUSE",1,muted);
    if (!showControls) return;
    text(cv,{24,505},controlName(options,Binding::Guard)+" GUARD",1,cream);
    text(cv,{24,522},controlName(options,Binding::Dodge)+" DODGE",1,cream);
    text(cv,{779,488},controlName(options,Binding::Light)+" LIGHT",1,cream);
    text(cv,{779,505},controlName(options,Binding::Heavy)+" HEAVY",1,cream);
}

void View::field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse, bool showControls) {
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    const FinisherCue cue=finisherCue(battle);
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
    for (const auto& surge : battle.surges) fireReflection(world,surge);
    if (options.gore) stains(world,battle);
    debris(world,battle,options.gore,bossPressure);
    constexpr std::array<Color,4> powerColors{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
    constexpr std::array<const char*,4> powerNames{"VITALITY","STAMINA","FURY","WARD"};
    constexpr std::array<const char*,4> powerSymbols{"+","S","F","W"};
    const bool collecting=battle.collecting();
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
            const float span=textWidth(powerNames[i],1)+8;
            SDL_FRect label{floor.x-span*.5f,floor.y+8,span,11};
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
        for (std::size_t n=0;n<labels.size();++n) {
            const auto& label=labels[n];
            const auto i=static_cast<int>(battle.pickups[n].kind);
            world.rect(label.x,label.y,label.w,label.h,alpha(ink,228));
            center(world,label.x+label.w*.5f,label.y+2,powerNames[i],1,powerColors[i]);
        }
    };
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
        const bool locked=body.action==Action::Dive;
        const float r=DrakeDive::radius;
        const Color edge=hazardColor(locked ? TerrainHazard::Cinders : TerrainHazard::None,cv.accessible);
        world.disk(body.position,r,r,alpha(edge,32));
        markerSparks(world,body.position,body.timer,edge,r*.4f,26);
        world.disk(body.position,r,r,edge,false);
        const float clock=locked ? std::max(2.f,r*(1-body.timer/DrakeDive::warning)) : r-4;
        world.disk(body.position,clock,clock,alpha(cream,200),false);
    }
    spell(world,battle);
    if (!collecting) drawPickups();
    struct Layer { const Fighter* fighter; int style; };
    std::vector<Layer> layers;
    layers.reserve(1 + battle.enemies.size());
    const Fighter* victim=finalVictim(battle);
    Fighter slowed{};
    std::array<const Fighter*,8> struck{};
    std::array<int,8> struckStyles{};
    std::size_t struckCount=0;
    for (const auto& enemy : battle.enemies) {
        const int style=battle.node==mirrorWarden && enemy.type==EnemyType::Regent
            ? wardenStyle : enemyStyle(enemy.type);
        const Fighter* body=&enemy.body;
        if (body==victim) {
            slowed=enemy.body;
            slowed.fall=finalBlowFall(slowed.fall);
            body=&slowed;
        }
        layers.push_back({body,style});
        if (cue.connected && enemy.body.impactFlash>0 && struckCount<struck.size()) {
            struck[struckCount]=body;
            struckStyles[struckCount++]=style;
        }
    }
    std::sort(layers.begin(),layers.end(),[](const Layer& a,const Layer& b) {
        return a.fighter->position.y < b.fighter->position.y;
    });
    if (battle.riposte>0) {
        world.disk(battle.player.position,34,11,alpha(teal,184),false);
        world.diamond(battle.player.position+Vec{0,16},3,teal);
    }
    setCharacterPixels(options.characterPixels);
    mood=sceneMood(theme);
    for (const auto& layer : layers) {
        const bool showHealth=!boss || layer.fighter!=&boss->body;
        if (layer.style==drakeStyle) drake(world,*layer.fighter,fire,options.gore,showHealth);
        else figure(world,*layer.fighter,layer.style,options.gore,1.f,showHealth);
    }
    finisherWindup(world,battle,cue,playerStyle(battle.character));
    figure(world,battle.player,playerStyle(battle.character),options.gore);
    finisherImpact(world,battle,cue,struck.data(),struckCount,playerStyle(battle.character),struckStyles.data(),options.gore);
    if (battle.petrified>0) {
        world.disk(battle.player.position+Vec{0,-28},30,36,alpha({195,202,162,255},128));
        center(world,battle.player.position.x,battle.player.position.y-82,"PETRIFIED",1,cream);
    }
    if (collecting) drawPickups();
    const bool collectKey=battle.keyPickup.has_value();
    if (collectKey) {
        const Vec floor=*battle.keyPickup;
        const Vec p=floor+Vec{0,-26-std::sin(battle.time*5)*4};
        const auto color=courtKeyColors[sites[battle.node].region];
        markerSparks(world,floor,battle.time,color,25,48);
        world.disk(floor,27,9,alpha(color,180),false);
        world.segment(floor,p,5,alpha(color,72));
        world.disk(p,25,17,alpha(ink,220));
        keyIcon(world,p,2.1f,color);
    }
    if (battle.warpstonePickup) {
        const Vec floor=*battle.warpstonePickup;
        const Vec p=floor+Vec{0,-29-std::sin(battle.time*5)*4};
        markerSparks(world,floor,battle.time,warpstoneColor,25,48);
        world.disk(floor,27,9,alpha(warpstoneColor,190),false);
        world.segment(floor,p,5,alpha(warpstoneColor,90));
        world.disk(p,22,22,alpha(ink,220));
        warpstoneIcon(world,p,1.35f);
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
    if (victim && lesson<0) finalBlowBanner(cv,*victim,cue.swinging ? cue.hue : amber);

    cv.rect(0,0,960,91,alpha(ink,221));
    cv.line({0,91},{960,91},rule);
    text(cv,{23,16},"VITALITY",1,cream);
    const auto vitality=std::to_string(static_cast<int>(std::ceil(battle.player.health)))+" / "+
        std::to_string(static_cast<int>(battle.player.maxHealth));
    text(cv,{228-textWidth(vitality,1),16},vitality,1,cream);
    bar(cv,{23,30},205,battle.player.health/battle.player.maxHealth,teal,8);
    text(cv,{23,52},"STAMINA",1,cream);
    bar(cv,{23,66},205,battle.stamina/100,amber,7);
    center(cv,480,22,lesson>=0 ? "TRAINING YARD" : sites[battle.node].name,3,cream);
    if (collecting) {
        center(cv,480,53,"AREA CLEAR",2,teal);
    } else if (battle.riposte>0) {
        center(cv,480,53,"RIPOSTE READY",2,teal);
        bar(cv,{403,74},154,battle.riposte/2.5f,teal,3);
    } else if (battle.followTime>0 && (battle.canLink() || battle.chainHits>1)) {
        const bool chain=battle.chainHits>1;
        center(cv,480,53,chain ? std::to_string(battle.chainHits)+" HIT CHAIN" : "CHAIN READY",2,amber);
        bar(cv,{403,74},154,battle.followTime/.47f,amber,3);
    } else if (lesson<0) {
        const auto tide=battle.rising ? "HIGH TIDE" : "LOW TIDE";
        center(cv,480,55,replay ? std::string("REPLAY / ")+tide : tide,1,battle.rising ? coral : teal);
    }
    if (battle.totalWaves>1)
        center(cv,(battle.riposte>0 || battle.followTime>0) ? 340.f : 480.f,69,
            "WAVE " + std::to_string(battle.wave) + " / " + std::to_string(battle.totalWaves),1,amber);
    if (collecting) {
        const auto remaining=battle.collectiblesRemaining();
        const bool onlyKey=collectKey && remaining==1;
        const auto message=battle.warpstonePickup ? "COLLECT THE WARPSTONE"
            : onlyKey ? std::string("COLLECT THE ")+battle.courtKey->name
            : std::to_string(remaining)+(remaining==1 ? " COLLECTIBLE LEFT" : " COLLECTIBLES LEFT");
        cv.rect(327,108,306,49,pane);
        cv.frame(327,108,306,49,rule);
        center(cv,480,118,message,2,battle.warpstonePickup ? warpstoneColor
            : onlyKey ? courtKeyColors[sites[battle.node].region] : amber);
        center(cv,480,140,"WALK OVER THE MARKED ITEMS",1,cream);
    } else if (battle.powerNotice>0) {
        const auto i=static_cast<int>(battle.lastPower);
        center(cv,480,111,std::string(powerNames[i])+" COLLECTED",1,powerColors[i]);
    }
    if (battle.fury>0) text(cv,{246,28},"FURY",1,powerColors[2]);
    if (battle.ward>0) text(cv,{246,55},"WARD",1,powerColors[3]);
    if (battle.nextWave>0) {
        cv.rect(320,125,320,43,pane);
        cv.frame(320,125,320,43,rule);
        center(cv,480,134,"REINFORCEMENTS APPROACHING",2,cream);
        center(cv,480,153,"VITALITY AND STAMINA RECOVERED",1,teal);
    }
    if (lesson>=0) {
        constexpr std::array<const char*,5> goals{
            "MOVE TOWARD THE SENTRY","PARRY THE SENTRY","STRIKE WHILE CHARGED","LAND A THREE HIT CHAIN","FINISH THE SENTRY"
        };
        const std::array<std::string,5> hints{
            "USE YOUR MOVEMENT KEYS, ARROWS OR LEFT STICK.",
            "TAP GUARD ("+controlName(options,Binding::Guard)+") JUST BEFORE IMPACT.",
            "USE LIGHT OR HEAVY WHILE RIPOSTE READY IS LIT.",
            "LIGHT, LIGHT, HEAVY. PRESS THE NEXT ATTACK AS EACH HIT LANDS.",
            "LIGHT ATTACKS ARE QUICK. HEAVY ATTACKS CAN STAGGER."
        };
        cv.rect(243,113,474,62,pane);
        cv.frame(243,113,474,62,rule);
        center(cv,480,124,goals[lesson],2,teal);
        center(cv,480,151,hints[lesson],1,cream);
    }
    if (lesson<0 && !collecting && battle.wave==1 && battle.time<2.8f) {
        constexpr std::array regionStories{"THE TIDE PULLS TOWARD THE BEACON.", "THE FORGE FEEDS THE FLOOD.",
            "THE ANCHORS HELD THE FLOOD BELOW.", "THE WARPSTONE HAS TURNED THE TIDE."};
        constexpr std::array regionRules{"FLOOD SURGES PUSH WITH THE TIDE", "CINDERS STOP STAMINA RECOVERY",
            "GUARD TO BRACE AGAINST CURRENTS", "PARRIES GRANT A BRIEF WARD"};
        constexpr std::array bossStories{"THE KEEPER SEALED THE FLOODGATE.", "THE REGENT KEEPS THE FORGE BURNING.",
            "THE TIDEHEART DRIVES THE CURRENT.", "THE COURT SEALED THE WARPSTONE HERE."};
        const auto& site=sites[battle.node];
        if ((boss && boss->type!=EnemyType::Drake) || battle.node==regions[site.region].first || battle.node==1) {
            const bool mirror=battle.node==mirrorWarden;
            cv.rect(265,104,430,47,pane);
            cv.frame(265,104,430,47,rule);
            center(cv,480,112,mirror ? "THE WARDEN STILL GUARDS MEDUSA'S COURT."
                : boss ? bossStories[site.region] : regionStories[site.region],1,cream);
            center(cv,480,134,regionRules[site.region],1,teal);
        }
    }
    if (battle.challenge!=Challenge::None) {
        auto label=std::string(challengeNames[static_cast<std::size_t>(battle.challenge)]);
        if (battle.challenge==Challenge::Timed) {
            const auto remaining=static_cast<int>(std::ceil(std::max(0.f,challengeTime-battle.time)));
            label="TIME LEFT  "+std::to_string(remaining)+"S";
        }
        center(cv,480,80,label,1,amber);
    }
    cv.rect(0,476,960,64,pane);
    cv.line({0,476},{960,476},rule);
    if (boss) {
        bossWarnings(cv,battle,*boss);
        bossHealth(cv,battle,*boss,options,showControls);
        if (boss->type==EnemyType::Drake && battle.time-battle.waveStartedAt<1.15f)
            center(cv,480,112,"THE DRAKE INTERCEPTS",1,cream);
        return;
    }
    int enemyRow=0;
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();i++) {
        const auto& enemy=battle.enemies[i];
        if (enemy.body.health<=0) continue;
        const float row=static_cast<float>(enemyRow++)*35;
        text(cv,{733,15+row},enemyName(enemy.type),1,cream);
        bar(cv,{733,29+row},203,enemy.body.health/enemy.body.maxHealth,coral,6);
    }
    if (!showControls) {
        text(cv,{24,503},controlName(options,Binding::Flare)+" FLARES  "+std::to_string(battle.flares),1,battle.flares>0 ? amber : muted);
        center(cv,480,503,battle.canLink() ? "FOLLOW WITH LIGHT OR HEAVY"
            : battle.riposte>0 ? "COUNTER WITH LIGHT OR HEAVY" : "",1,cream);
        text(cv,{779,503},"ESC / START PAUSE",1,muted);
        return;
    }
    text(cv,{24,493},"ARROWS MOVE",1,cream);
    text(cv,{133,493},keyName(options,Binding::Light)+" LIGHT",1,cream);
    text(cv,{224,493},keyName(options,Binding::Heavy)+" HEAVY",1,cream);
    text(cv,{315,493},keyName(options,Binding::Guard)+" GUARD",1,cream);
    text(cv,{405,493},keyName(options,Binding::Dodge)+" DODGE",1,cream);
    text(cv,{546,493},keyName(options,Binding::Flare)+" FLARE  "+std::to_string(battle.flares),1,battle.flares>0 ? amber : muted);
    text(cv,{824,493},"ESC PAUSE",1,muted);
    text(cv,{24,515},"PAD  "+std::string(padName(options,Binding::Light))+" LIGHT  /  "+padName(options,Binding::Heavy)
        +" HEAVY  /  "+padName(options,Binding::Guard)+" GUARD  /  "+padName(options,Binding::Dodge)
        +" DODGE  /  "+padName(options,Binding::Flare)+" FLARE",1,muted);
    const auto character=static_cast<std::size_t>(battle.character);
    constexpr std::array attackHints{"LIGHT LIGHT HEAVY  /  FORWARD + HEAVY TO LUNGE",
        "LIGHT LIGHT HEAVY  /  FORWARD + HEAVY TO LUNGE",
        "LIGHT FROST BOLT  /  HEAVY LIGHTNING LANCE",
        "LIGHT FLAME FAN  /  HEAVY FIRE RING"};
    text(cv,{568,515},attackHints[character],1,muted);
}

void View::draw(Screen screen, const Expedition& expedition, int selected, int menu,
                bool hasExpedition, const Battle* battle, const Options& options, int lesson, bool replay,
                float time, float pulse, std::string_view message, SaveIssue saveIssue, float curtain, bool awaitingBinding, Challenge challenge) {
    const Canvas cv{renderer};
    pixelArt=options.pixelArt;
    cv.color(ink);
    SDL_RenderClear(renderer);
    switch (screen) {
    case Screen::Title: title(menu,hasExpedition,expedition.character,time); break;
    case Screen::CharacterSelect: characterSelect(menu,time); break;
    case Screen::Chart:
        chart(expedition,selected,time,challenge);
        scenery->prepare(sites[selected].theme);
        break;
    case Screen::Chapter: chapter(sites[selected].region,time); break;
    case Screen::Ending: ending(expedition,time); break;
    case Screen::Settings: settings(options,menu,time); break;
    case Screen::Bindings: bindings(options,menu,awaitingBinding,time); break;
    case Screen::Field:
    case Screen::Paused:
    case Screen::Victory:
    case Screen::Defeat:
        if (battle) {
            field(*battle,options,lesson,replay,pulse,lesson>=0 || expedition.crossings<3);
            if (screen!=Screen::Field) banner(screen,*battle,options,menu,lesson>=0,replay);
        }
        break;
    }
    if (curtain>0) cv.rect(0,0,width,height,alpha(ink,static_cast<Uint8>(ease(curtain)*166)));
    if (!message.empty()) {
        const float w=textWidth(message,1)+20;
        const float y=screen==Screen::Paused ? 476 : screen==Screen::Settings || screen==Screen::Bindings ? 513 : 451;
        cv.rect(480-w/2,y,w,20,pane);
        cv.frame(480-w/2,y,w,20,rule);
        center(cv,480,y+6,message,1,amber);
    }
    if (canRetry(saveIssue) || (saveIssue==SaveIssue::Unreadable
        && (screen==Screen::Title || screen==Screen::CharacterSelect))) {
        const auto label=saveIssue==SaveIssue::Unreadable ? "CHECKPOINT COULD NOT BE LOADED"
            : saveIssue==SaveIssue::BackupFailed ? "UNSAVED / BACKUP FAILED" : "CHECKPOINT COULD NOT BE SAVED";
        const float y=layout::saveStatus.y+7;
        cv.rect(layout::saveStatus.x,layout::saveStatus.y,layout::saveStatus.width,layout::saveStatus.height,pane);
        cv.frame(layout::saveStatus.x,layout::saveStatus.y,layout::saveStatus.width,layout::saveStatus.height,amber);
        text(cv,{layout::saveStatus.x+9,y},label,1,amber);
        if (canRetry(saveIssue)) {
            cv.line({layout::saveStatus.retryX,layout::saveStatus.y},{layout::saveStatus.retryX,layout::saveStatus.y+layout::saveStatus.height},rule);
            text(cv,{layout::saveStatus.retryX+9,y},"RETRY SAVE [F5 / LS CLICK]",1,teal);
        }
    }
}

}
