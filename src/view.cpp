#include "view_draw.hpp"
#include "input_bindings.hpp"

namespace tideward {
using namespace drawing;

View::View(SDL_Renderer* r) : renderer(r) {
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    for (int i=0;i<static_cast<int>(backdrops.size());i++) backdrops[i]=backdrop(r,i);
    const auto canvas=[r](int w,int h) {
        auto* texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,w,h);
        if (texture) SDL_SetTextureScaleMode(texture,SDL_ScaleModeNearest);
        return texture;
    };
    pixelCanvas=canvas(width/2,height/2);
    sharpCanvas=canvas(width,height);
    pixelScratch=canvas(128,128);
    sharpScratch=canvas(256,256);
    for (auto* scratch : {pixelScratch,sharpScratch}) if (scratch) SDL_SetTextureBlendMode(scratch,SDL_BLENDMODE_BLEND);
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
}

View::~View() {
    for (auto* texture : backdrops) if (texture) SDL_DestroyTexture(texture);
    if (pixelCanvas) SDL_DestroyTexture(pixelCanvas);
    if (sharpCanvas) SDL_DestroyTexture(sharpCanvas);
    if (pixelScratch) SDL_DestroyTexture(pixelScratch);
    if (sharpScratch) SDL_DestroyTexture(sharpScratch);
    if (crtShade) SDL_DestroyTexture(crtShade);
}

bool View::ready() const {
    return std::all_of(backdrops.begin(),backdrops.end(),[](auto* value) { return value != nullptr; });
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

// Scenes are drawn to an offscreen stage: half resolution for pixel art, so polygons share
// the backdrop's pixel grid. Text is deferred and drawn sharp once the stage is scaled up.
SDL_Texture* View::beginStage() {
    SDL_Texture* stage=pixelArt ? pixelCanvas : sharpCanvas;
    if (!stage || SDL_SetRenderTarget(renderer,stage)!=0) return nullptr;
    if (pixelArt) SDL_RenderSetScale(renderer,.5f,.5f);
    SDL_SetRenderDrawColor(renderer,ink.r,ink.g,ink.b,ink.a);
    SDL_RenderClear(renderer);
    stagedText.clear();
    deferredText=&stagedText;
    drawing::stage={stage,pixelArt ? pixelScratch : sharpScratch,pixelArt ? .5f : 1.f};
    return stage;
}

void View::endStage(SDL_Texture* stage, float zoom, Vec focus) {
    if (!stage) return;
    deferredText=nullptr;
    drawing::stage={};
    SDL_SetRenderTarget(renderer,nullptr);
    int stageWidth=width, stageHeight=height;
    SDL_QueryTexture(stage,nullptr,nullptr,&stageWidth,&stageHeight);
    const float k=static_cast<float>(stageWidth)/width;
    const int w=static_cast<int>(std::round(stageWidth/std::max(1.f,zoom)));
    const int h=static_cast<int>(std::round(stageHeight/std::max(1.f,zoom)));
    const SDL_Rect source{
        std::clamp(static_cast<int>(std::round(focus.x*k-w*.5f)),0,stageWidth-w),
        std::clamp(static_cast<int>(std::round(focus.y*k-h*.5f)),0,stageHeight-h),w,h};
    if (crt) SDL_SetTextureColorMod(stage,239,255,239);
    SDL_RenderCopy(renderer,stage,&source,nullptr);
    if (crt) {
        const SDL_Rect left{-1,0,width,height}, right{1,0,width,height};
        SDL_SetTextureBlendMode(stage,SDL_BLENDMODE_ADD);
        SDL_SetTextureColorMod(stage,16,0,0);
        SDL_RenderCopy(renderer,stage,&source,&left);
        SDL_SetTextureColorMod(stage,0,0,16);
        SDL_RenderCopy(renderer,stage,&source,&right);
        SDL_SetTextureBlendMode(stage,SDL_BLENDMODE_NONE);
        SDL_SetTextureColorMod(stage,255,255,255);
        if (crtShade) SDL_RenderCopy(renderer,crtShade,nullptr,nullptr);
    }
    const Canvas cv{renderer};
    if (pixelArt) {
        // Faint scanlines on the lower half of each art pixel recall a CRT without hiding detail.
        cv.color({0,0,0,static_cast<Uint8>(crt ? 62 : 26)});
        for (int y=1;y<height;y+=2) SDL_RenderDrawLine(renderer,0,y,width,y);
    }
    const float sx=static_cast<float>(stageWidth)/w, sy=static_cast<float>(stageHeight)/h;
    for (const auto& label : stagedText)
        text(cv,{(label.position.x-source.x/k)*sx,(label.position.y-source.y/k)*sy},label.value,label.scale,label.color);
    stagedText.clear();
}

static void bossWarnings(const Canvas& cv, const Battle& battle, const Enemy& boss, bool large) {
    const auto warning=[&](int row, const char* label, Color hue, float remaining, const char* state) {
        const float y=13.f+row*(large ? 47.f : 35.f);
        const int scale=large ? 2 : 1;
        if (large && row>=2) cv.rect(720,y-4,225,44,alpha(ink,221));
        text(cv,{733,y},label,large ? 3 : 2,hue);
        text(cv,{936-textWidth(state,scale),y+(large ? 24 : 18)},state,scale,cream);
        bar(cv,{733,y+(large ? 27 : 19)},large ? 101 : 130,remaining,hue,large ? 7 : 5);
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

static int fitHud(std::string_view value, int scale, float span) {
    return textWidth(value,scale)<=span ? scale : 1;
}

static void bossHealth(const Canvas& cv, const Battle& battle, const Enemy& boss, const Options& options, bool showControls) {
    constexpr float x=220, span=520;
    const bool medusa=boss.type==EnemyType::Medusa;
    const bool large=options.hudText==HudText::Large;
    const int scale=large ? 2 : 1;
    center(cv,480,large ? 482 : 486,battle.node==mirrorWarden && boss.type==EnemyType::Regent
        ? "MIRROR WARDEN" : enemyName(boss.type),large ? 3 : 2,cream);
    bar(cv,{x,510},span,boss.body.health/boss.body.maxHealth,coral,11);
    if (medusa) {
        const auto phase="PHASE "+std::to_string(battle.medusaPhase)+" / "+std::to_string(medusaPhaseThresholds.size()+1);
        text(cv,{x+span-textWidth(phase,scale),large ? 488.f : 492.f},phase,scale,gazeJade);
        for (const float threshold : medusaPhaseThresholds) {
            const float edge=x+span*threshold;
            cv.rect(edge-1,509,3,13,ink);
            cv.rect(edge,507,1,17,cream);
        }
    }

    const auto left=[&](float y, std::string label, Color color) {
        text(cv,{24,y},label,fitHud(label,scale,190),color);
    };
    const auto right=[&](float y, std::string label, Color color) {
        const int fitted=fitHud(label,scale,204);
        text(cv,{large ? 936-textWidth(label,fitted) : 779,y},label,fitted,color);
    };
    left(488,controlName(options,Binding::Flare)+" FLARE  "+std::to_string(battle.flares),battle.flares>0 ? amber : muted);
    right(522,"ESC / START PAUSE",muted);
    if (!showControls) return;
    left(505,controlName(options,Binding::Guard)+" GUARD",cream);
    left(522,controlName(options,Binding::Dodge)+" DODGE",cream);
    right(488,controlName(options,Binding::Light)+" LIGHT",cream);
    right(505,controlName(options,Binding::Heavy)+" HEAVY",cream);
}

void View::field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse, bool showControls) {
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    const bool large=options.hudText==HudText::Large;
    const int scale=large ? 2 : 1;
    const FinisherCue cue=finisherCue(battle);
    SDL_Texture* stage=beginStage();
    const float r=options.shake ? battle.shake : 0;
    const Vec shake{r*21*std::sin(r*114),r*13*std::cos(r*157)};
    const Canvas world{renderer,shake,options.accessibleColors,options.reduceFlashes};
    const SDL_FRect background{-3+shake.x*.42f,-3+shake.y*.42f,width+6.f,height+6.f};
    SDL_RenderCopyF(renderer,backdrops[sites[battle.node].theme],nullptr,&background);
    const int theme=sites[battle.node].theme;
    scenery(cv,theme);
    const bool bossPressure=(sites[battle.node].kind==Kind::Boss || battle.drakeIntercepted)
        && (!battle.surges.empty() || std::any_of(battle.enemies.begin(),battle.enemies.end(),[](const Enemy& enemy) {
            return enemy.body.health>0 && (airborne(enemy.body.action) || enemy.body.action==Action::Windup);
        }));
    if (!bossPressure) atmosphere(cv,battle.time,theme);
    weather(cv,battle,bossPressure);
    if (sites[battle.node].modifier==SiteModifier::Mist && battle.fightingSite()) {
        for (int i=0;i<7;++i) {
            const float x=-180+std::fmod(i*173.f+battle.time*(11+i),1320.f);
            const float y=242+i*19.f;
            const Vec near{x,y}, far{x+210,y+3}, crest{x+86,y-12};
            cv.facet(near,far,crest,alpha(currentBlue,0),alpha(currentBlue,0),alpha(currentBlue,56));
            cv.facet(near,far,crest+Vec{8,28},alpha(currentBlue,0),alpha(currentBlue,0),alpha(currentBlue,37));
        }
    }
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
            const float span=textWidth(powerNames[i],scale)+8;
            SDL_FRect label{floor.x-span*.5f,floor.y+8,span,large ? 18.f : 11.f};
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
            center(world,label.x+label.w*.5f,label.y+2,powerNames[i],scale,powerColors[i]);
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
    for (const auto& layer : layers) {
        const bool showHealth=!boss || layer.fighter!=&boss->body;
        if (layer.style==drakeStyle) {
            drake(world,*layer.fighter,fire,showHealth);
            if (layer.fighter->health<=0 && layer.fighter->execution) executionAftermath(world,*layer.fighter,drakeStyle,options.gore);
        }
        else figure(world,*layer.fighter,layer.style,options.gore,1.f,showHealth);
    }
    finisherWindup(world,battle,cue,playerStyle(battle.character));
    figure(world,battle.player,playerStyle(battle.character),options.gore);
    finisherImpact(world,battle,cue,struck.data(),struckCount,playerStyle(battle.character),struckStyles.data(),options.gore);
    if (battle.petrified>0) {
        world.disk(battle.player.position+Vec{0,-28},30,36,alpha({195,202,162,255},128));
        center(world,battle.player.position.x,battle.player.position.y-82,"PETRIFIED",scale,cream);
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
    endStage(stage,options.shake ? finisherZoom(cue) : 1.f,cue.focus);
    if (victim && lesson<0) finalBlowBanner(cv,*victim,cue.swinging ? cue.hue : amber);

    const float topBand=large ? 99.f : 91.f;
    cv.rect(0,0,960,topBand,alpha(ink,221));
    cv.line({0,topBand},{960,topBand},rule);
    const float resourceWidth=large ? 218.f : 205.f;
    text(cv,{23,16},"VITALITY",scale,cream);
    const auto vitality=std::to_string(static_cast<int>(std::ceil(battle.player.health)))+" / "+
        std::to_string(static_cast<int>(battle.player.maxHealth));
    text(cv,{23+resourceWidth-textWidth(vitality,scale),16},vitality,scale,cream);
    bar(cv,{23,large ? 34.f : 30.f},resourceWidth,battle.player.health/battle.player.maxHealth,teal,8);
    text(cv,{23,52},"STAMINA",scale,cream);
    bar(cv,{23,large ? 70.f : 66.f},resourceWidth,battle.stamina/100,amber,7);
    center(cv,480,22,lesson>=0 ? "TRAINING YARD" : sites[battle.node].name,3,cream);
    if (collecting) {
        center(cv,480,53,"AREA CLEAR",large ? 3 : 2,teal);
    } else if (battle.riposte>0) {
        center(cv,480,53,"RIPOSTE READY",large ? 3 : 2,teal);
        bar(cv,{403,large ? 77.f : 74.f},154,battle.riposte/battle.riposteDuration(),teal,3);
    } else if (battle.followTime>0 && (battle.canLink() || battle.chainHits>1)) {
        const bool chain=battle.chainHits>1;
        center(cv,480,53,chain ? std::to_string(battle.chainHits)+" HIT CHAIN" : "CHAIN READY",large ? 3 : 2,amber);
        bar(cv,{403,large ? 77.f : 74.f},154,battle.followTime/.47f,amber,3);
    } else if (lesson<0) {
        const auto tide=battle.rising ? "HIGH TIDE" : "LOW TIDE";
        center(cv,480,55,replay ? std::string("REPLAY / ")+tide : tide,scale,battle.rising ? coral : teal);
    }
    if (battle.totalWaves>1)
        center(cv,(battle.riposte>0 || battle.followTime>0) ? (large ? 265.f : 340.f) : 480.f,large ? 72 : 69,
            "WAVE " + std::to_string(battle.wave) + " / " + std::to_string(battle.totalWaves),scale,amber);
    if (collecting) {
        const auto remaining=battle.collectiblesRemaining();
        const bool onlyKey=collectKey && remaining==1;
        const auto message=battle.warpstonePickup ? "COLLECT THE WARPSTONE"
            : onlyKey ? std::string("COLLECT THE ")+battle.courtKey->name
            : std::to_string(remaining)+(remaining==1 ? " COLLECTIBLE LEFT" : " COLLECTIBLES LEFT");
        cv.rect(large ? 265 : 327,108,large ? 430 : 306,large ? 62 : 49,pane);
        cv.frame(large ? 265 : 327,108,large ? 430 : 306,large ? 62 : 49,rule);
        center(cv,480,118,message,fitHud(message,large ? 3 : 2,large ? 410 : 306),battle.warpstonePickup ? warpstoneColor
            : onlyKey ? courtKeyColors[sites[battle.node].region] : amber);
        center(cv,480,large ? 146 : 140,"WALK OVER THE MARKED ITEMS",scale,cream);
    } else if (battle.powerNotice>0) {
        const auto i=static_cast<int>(battle.lastPower);
        center(cv,480,large ? 165 : 111,std::string(powerNames[i])+" COLLECTED",scale,powerColors[i]);
    }
    if (battle.fury>0) text(cv,{246,28},"FURY",scale,powerColors[2]);
    if (battle.ward>0) text(cv,{246,55},"WARD",scale,powerColors[3]);
    if (battle.nextWave>0) {
        cv.rect(large ? 225 : 320,125,large ? 510 : 320,large ? 59 : 43,pane);
        cv.frame(large ? 225 : 320,125,large ? 510 : 320,large ? 59 : 43,rule);
        center(cv,480,134,"REINFORCEMENTS APPROACHING",large ? 3 : 2,cream);
        center(cv,480,large ? 160 : 153,"VITALITY AND STAMINA RECOVERED",scale,teal);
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
        cv.rect(large ? 72 : 243,113,large ? 816 : 474,large ? 69 : 62,pane);
        cv.frame(large ? 72 : 243,113,large ? 816 : 474,large ? 69 : 62,rule);
        center(cv,480,124,goals[lesson],large ? 3 : 2,teal);
        center(cv,480,large ? 155 : 151,hints[lesson],fitHud(hints[lesson],scale,large ? 792 : 474),cream);
    }
    if (lesson<0 && !collecting && battle.wave==1 && battle.time<2.8f && (!large || battle.nextWave==0)) {
        constexpr std::array regionStories{"THE TIDE PULLS TOWARD THE BEACON.", "THE FORGE FEEDS THE FLOOD.",
            "THE ANCHORS HELD THE FLOOD BELOW.", "THE WARPSTONE HAS TURNED THE TIDE."};
        constexpr std::array regionRules{"FLOOD SURGES PUSH WITH THE TIDE", "CINDERS STOP STAMINA RECOVERY",
            "GUARD TO BRACE AGAINST CURRENTS", "PARRIES GRANT A BRIEF WARD"};
        constexpr std::array bossStories{"THE KEEPER SEALED THE FLOODGATE.", "THE REGENT KEEPS THE FORGE BURNING.",
            "THE TIDEHEART DRIVES THE CURRENT.", "THE COURT SEALED THE WARPSTONE HERE."};
        const auto& site=sites[battle.node];
        if ((boss && boss->type!=EnemyType::Drake) || battle.node==regions[site.region].first || battle.node==1) {
            const bool mirror=battle.node==mirrorWarden;
            cv.rect(large ? 218 : 265,104,large ? 524 : 430,large ? 56 : 47,pane);
            cv.frame(large ? 218 : 265,104,large ? 524 : 430,large ? 56 : 47,rule);
            center(cv,480,112,mirror ? "THE WARDEN STILL GUARDS MEDUSA'S COURT."
                : boss ? bossStories[site.region] : regionStories[site.region],scale,cream);
            center(cv,480,large ? 137 : 134,regionRules[site.region],scale,teal);
        }
    }
    if (battle.challenge!=Challenge::None) {
        auto label=std::string(challengeNames[static_cast<std::size_t>(battle.challenge)]);
        if (battle.challenge==Challenge::Timed) {
            const auto remaining=static_cast<int>(std::ceil(std::max(0.f,challengeTime-battle.time)));
            label="TIME LEFT  "+std::to_string(remaining)+"S";
        }
        center(cv,480,large ? 83 : 80,label,scale,amber);
    }
    cv.rect(0,476,960,64,pane);
    cv.line({0,476},{960,476},rule);
    if (boss) {
        bossWarnings(cv,battle,*boss,large);
        bossHealth(cv,battle,*boss,options,showControls);
        if (boss->type==EnemyType::Drake && battle.time-battle.waveStartedAt<1.15f)
            center(cv,480,112,"THE DRAKE INTERCEPTS",scale,cream);
        return;
    }
    int enemyRow=0;
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();i++) {
        const auto& enemy=battle.enemies[i];
        if (enemy.body.health<=0) continue;
        const float row=static_cast<float>(enemyRow++)*35;
        text(cv,{733,15+row},enemyName(enemy.type),scale,cream);
        bar(cv,{733,(large ? 34 : 29)+row},203,enemy.body.health/enemy.body.maxHealth,coral,6);
    }
    if (!showControls) {
        text(cv,{24,503},controlName(options,Binding::Flare)+" FLARES  "+std::to_string(battle.flares),scale,battle.flares>0 ? amber : muted);
        center(cv,480,503,battle.canLink() ? "FOLLOW WITH LIGHT OR HEAVY"
            : battle.riposte>0 ? "COUNTER WITH LIGHT OR HEAVY" : "",scale,cream);
        text(cv,{large ? 936-textWidth("ESC / START PAUSE",scale) : 779,503},"ESC / START PAUSE",scale,muted);
        return;
    }
    if (large) {
        const auto control=[&](Vec p, std::string label, Color color=cream) {
            text(cv,p,label,fitHud(label,scale,211),color);
        };
        control({24,488},"ARROWS / STICK MOVE");
        control({255,488},controlName(options,Binding::Light)+" LIGHT");
        control({488,488},controlName(options,Binding::Heavy)+" HEAVY");
        control({722,488},controlName(options,Binding::Guard)+" GUARD");
        control({24,512},controlName(options,Binding::Dodge)+" DODGE");
        control({255,512},controlName(options,Binding::Flare)+" FLARE "+std::to_string(battle.flares),amber);
        control({722,512},"ESC / START PAUSE",muted);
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
    crt=pixelArt && options.crt;
    cv.color(ink);
    SDL_RenderClear(renderer);
    switch (screen) {
    case Screen::Title: title(menu,hasExpedition,expedition.character,time); break;
    case Screen::CharacterSelect: characterSelect(menu,time); break;
    case Screen::Chart: chart(expedition,selected,time,challenge); break;
    case Screen::ChartPaused:
        chart(expedition,selected,time,challenge);
        chartPause(expedition,menu);
        break;
    case Screen::Boons: boonChoice(expedition,menu); break;
    case Screen::Chapter: chapter(sites[selected].region); break;
    case Screen::Ending: ending(expedition); break;
    case Screen::Settings: settings(options,menu); break;
    case Screen::Bindings: bindings(options,menu,awaitingBinding); break;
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
        const float y=(screen==Screen::Paused || screen==Screen::ChartPaused) ? 476 : screen==Screen::Settings || screen==Screen::Bindings ? 513 : 451;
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
