#include "view_scene.hpp"
#include "input_bindings.hpp"

// What the player reads during a fight. It sits on the scene itself, over a little shade, so the
// arena keeps the whole screen.
namespace tideward {
using namespace drawing;

namespace {

constexpr std::array<Color,4> powerColors{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
constexpr std::array<const char*,4> powerNames{"VITALITY","STAMINA","FURY","WARD"};

using Bits=std::array<unsigned char,8>;
constexpr Bits heart{0x66,0xff,0xff,0xff,0x7e,0x3c,0x18,0x00}, bolt{0x0c,0x18,0x30,0x7e,0x1c,0x18,0x30,0x20},
    flame{0x10,0x18,0x3a,0x7e,0xff,0xef,0x66,0x3c}, shield{0xff,0xff,0xff,0xff,0x7e,0x7e,0x3c,0x18};

void icon(const Canvas& cv, Vec p, const Bits& bits, float unit, Color c) {
    for (int row=0;row<8;++row) for (int col=0;col<8;++col) {
        if (!(bits[static_cast<std::size_t>(row)] & (128>>col))) continue;
        cv.rect(p.x+col*unit,p.y+row*unit,unit,unit,row<2 ? blend(c,cream,.5f) : row>4 ? blend(c,ink,.3f) : c);
    }
}

// Writing on a gauge: dark where it is full, pale where it has drained.
void gaugeText(const Canvas& cv, Vec p, std::string_view value, int scale, float edge) {
    const int split=static_cast<int>(std::round(edge));
    const SDL_Rect full{0,0,std::max(1,split),height}, spent{split,0,std::max(1,width-split),height};
    SDL_RenderSetClipRect(cv.r,&full);
    text(cv,p,value,scale,{12,34,38,255});
    SDL_RenderSetClipRect(cv.r,&spent);
    text(cv,p,value,scale,cream);
    SDL_RenderSetClipRect(cv.r,nullptr);
}

// Shade gathers in steps toward an edge of the screen.
void scrim(const Canvas& cv, float edge, float reach, int strength) {
    constexpr int steps=8;
    const float h=std::abs(reach)/steps;
    for (int i=0;i<steps;++i) {
        const float y=reach>0 ? edge+i*h : edge-(i+1)*h;
        cv.rect(0,y,width,h,alpha(ink,static_cast<Uint8>(strength*(steps-i)/steps)));
    }
}

// A key as it looks on the board, followed by what it does. Returns where the next one starts.
float keycap(const Canvas& cv, float x, float y, std::string_view key, std::string_view use) {
    const float w=textWidth(key,1)+10;
    cv.rect(x,y+2,w,14,alpha(outline,235));
    cv.rect(x+1,y+1,w-2,12,{52,78,86,255});
    cv.rect(x+1,y+1,w-2,1,{128,160,164,255});
    cv.rect(x+1,y+13,w-2,2,{26,42,50,255});
    text(cv,{x+5,y+4},key,1,cream);
    label(cv,{x+w+5,y+4},use,1,cream);
    return x+w+5+textWidth(use,1)+16;
}

void plaque(const Canvas& cv, float y, float w, float h, Color accent, std::string_view head, Color headHue, int scale, std::string_view line, Color lineHue) {
    panel(cv,480-w/2,y,w,h,accent,214);
    center(cv,480,y+10,head,scale,headHue);
    center(cv,480,y+h-15,line,1,lineHue);
}

// What the moment asks for, on a little shade of its own, with the time left to answer it.
void prompt(const Canvas& cv, std::string_view value, Color hue, float left=-1) {
    const float w=std::max(154.f,static_cast<float>(textWidth(value,2)));
    for (int i=0;i<3;++i) cv.rect(480-w/2-22+i*8,46+i*2.f,w+44-i*16.f,(left<0 ? 24.f : 34.f)-i*4.f,alpha(ink,72));
    centerLabel(cv,480,51,value,2,hue);
    if (left>=0) bar(cv,{403,70},154,left,hue,5);
}

void bossWarnings(const Canvas& cv, const Battle& battle, const Enemy& boss) {
    const auto warning=[&](int row, const char* name, Color hue, float remaining, const char* state) {
        const float y=14.f+row*38.f;
        label(cv,{944-textWidth(name,2),y},name,2,hue);
        bar(cv,{748,y+20},130,remaining,hue,8);
        label(cv,{944-textWidth(state,1),y+20},state,1,cream);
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

void bossHealth(const Canvas& cv, const Battle& battle, const Enemy& boss) {
    constexpr float x=220, y=512, span=520;
    centerLabel(cv,480,y-24,battle.node==mirrorWarden && boss.type==EnemyType::Regent ? "MIRROR WARDEN" : enemyName(boss.type),2,cream);
    bar(cv,{x,y},span,boss.body.health/boss.body.maxHealth,boss.body.flash>0 ? blend(coral,cream,.5f) : coral,14);
    for (float end : {x-10,x+span+10}) {
        cv.diamond({end,y+7},11,outline);
        cv.diamond({end,y+7},8,coral);
        cv.diamond({end,y+5},3,cream);
    }
    if (boss.type!=EnemyType::Medusa) return;
    const auto phase="PHASE "+std::to_string(battle.medusaPhase)+" / "+std::to_string(medusaPhaseThresholds.size()+1);
    label(cv,{x+span-textWidth(phase,1),y-14},phase,1,gazeJade);
    for (const float threshold : medusaPhaseThresholds) {
        const float edge=x+span*threshold;
        cv.rect(edge-2,y-4,5,22,outline);
        cv.rect(edge-1,y-3,2,20,cream);
    }
}

} // namespace

// The hero's face, drawn small enough to share the arena's pixels.
void View::paintBadge(const Battle& battle) {
    if (!badge || SDL_SetRenderTarget(renderer,badge)!=0) return;
    const float unit=pixelArt ? .5f : 1.f;
    const int style=playerStyle(battle.character);
    SDL_RenderSetScale(renderer,unit,unit);
    SDL_SetRenderDrawColor(renderer,20,34,44,255);
    SDL_RenderClear(renderer);
    drawing::stage={badge,nullptr,unit};
    const Canvas cv{renderer};
    const Color hue=heroHue(style);
    cv.disk({22,26},24,24,blend({20,34,44,255},hue,.20f));
    cv.disk({22,26},16,16,blend({20,34,44,255},hue,.34f));
    constexpr std::array<float,4> brow{71,72,90,84};
    constexpr float size=1.32f;
    Fighter face;
    face.position={20,22+brow[static_cast<std::size_t>(battle.character)]*figureScale(style)*size};
    face.gait=battle.player.gait*.6f;
    face.flash=battle.player.flash;
    face.recoil={-1,0};
    face.impactFlash=battle.player.impactFlash;
    Canvas close=cv;
    close.posing=true;
    figure(close,face,style,false,size,false);
    drawing::stage={};
    SDL_SetRenderTarget(renderer,nullptr);
}

void View::hud(const Battle& battle, const Options& options, int lesson, bool replay, bool showControls) {
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    const auto& site=sites[battle.node];
    const auto& hero=battle.player;
    const bool collecting=battle.collecting();
    const Enemy* boss=nullptr;
    if (battle.waveStart<battle.enemies.size()) {
        const auto& lead=battle.enemies[battle.waveStart];
        if (lead.body.health>0 && (lead.type==EnemyType::Drake || (battle.fightingSite() && site.kind==Kind::Boss))) boss=&lead;
    }

    // Pain closes in from the edges, and stays there faintly while the lamp is almost out.
    const float wounded=hero.maxHealth>0 ? hero.health/hero.maxHealth : 1;
    const bool faint=wounded<.28f && hero.health>0;
    const float ache=std::max(hero.flash/.22f*(options.reduceFlashes ? .35f : 1.f),
        faint ? .26f+(options.reduceFlashes ? 0.f : .10f*std::sin(battle.time*5)) : 0.f);
    if (ache>0) for (int i=0;i<5;++i) {
        const float in=i*8.f, b=8;
        const Color tint=alpha({196,22,40,255},static_cast<Uint8>(std::min(1.f,ache)*(150-i*28)));
        cv.rect(in,in,width-in*2,b,tint);
        cv.rect(in,height-in-b,width-in*2,b,tint);
        cv.rect(in,in+b,b,height-in*2-b*2,tint);
        cv.rect(width-in-b,in+b,b,height-in*2-b*2,tint);
    }
    scrim(cv,0,80,150);
    scrim(cv,height,boss || showControls ? 72.f : 48.f,150);

    // The hero: a face, vitality, stamina and whatever is lending a hand.
    const Color own=heroHue(playerStyle(battle.character));
    cv.rect(14,12,52,52,outline);
    cv.rect(16,14,48,48,blend(own,ink,.30f));
    cv.rect(16,14,48,2,blend(own,cream,.4f));
    cv.rect(18,16,44,44,outline);
    if (badge) {
        const int side=pixelArt ? 22 : 44;
        const SDL_Rect from{0,0,side,side}, to{18,16,44,44};
        SDL_RenderCopy(renderer,badge,&from,&to);
    }
    const Color life=faint ? (options.reduceFlashes || std::sin(battle.time*10)>0 ? coral : Color{255,92,84,255}) : teal;
    bar(cv,{94,16},204,wounded,hero.flash>0 ? blend(life,cream,.55f) : life,18);
    icon(cv,{74,17},heart,2,life);
    const auto vitality=std::to_string(static_cast<int>(std::ceil(hero.health)));
    const auto most="/ "+std::to_string(static_cast<int>(hero.maxHealth));
    const float drained=94+204*std::clamp(wounded,0.f,1.f);
    gaugeText(cv,{100,18},vitality,2,drained);
    gaugeText(cv,{292-textWidth(most,1),22},most,1,drained);
    bar(cv,{94,42},164,battle.stamina/100,amber,10);
    icon(cv,{74,39},bolt,2,amber);
    float chip=76;
    const auto lent=[&](const Bits& bits,const char* name,float left,Color hue) {
        icon(cv,{chip,59},bits,1,hue);
        label(cv,{chip+12,59},name,1,hue);
        bar(cv,{chip+41,60},38,left,hue,4);
        chip+=94;
    };
    if (battle.fury>0) lent(flame,"FURY",battle.fury/7,powerColors[2]);
    if (battle.ward>0) lent(shield,"WARD",battle.ward/14,powerColors[3]);

    // Where this is, and what the moment asks for. A large card names the place on arrival.
    constexpr float card=2.8f;
    const bool arriving=lesson<0 && !collecting && battle.wave==1 && battle.time<card;
    if (!arriving) centerLabel(cv,480,14,lesson>=0 ? "TRAINING YARD" : site.name,2,cream);
    std::string where=lesson>=0 ? "" : battle.rising ? "HIGH TIDE" : "LOW TIDE";
    if (replay) where="REPLAY / "+where;
    if (battle.totalWaves>1) where+=(where.empty() ? "WAVE " : "  /  WAVE ")+std::to_string(battle.wave)+" OF "+std::to_string(battle.totalWaves);
    if (!where.empty()) centerLabel(cv,480,arriving ? 18.f : 34.f,where,1,battle.rising ? coral : teal);
    if (collecting) prompt(cv,"AREA CLEAR",teal);
    else if (battle.riposte>0) prompt(cv,"RIPOSTE READY",teal,battle.riposte/2.5f);
    else if (battle.followTime>0 && (battle.canLink() || battle.chainHits>1))
        prompt(cv,battle.chainHits>1 ? std::to_string(battle.chainHits)+" HIT CHAIN" : "CHAIN READY",amber,battle.followTime/.47f);
    else if (battle.challenge!=Challenge::None) {
        auto terms=std::string(challengeNames[static_cast<std::size_t>(battle.challenge)]);
        if (battle.challenge==Challenge::Timed)
            terms="TIME LEFT  "+std::to_string(static_cast<int>(std::ceil(std::max(0.f,challengeTime-battle.time))))+"S";
        prompt(cv,terms,amber);
    }

    if (collecting) {
        const auto remaining=battle.collectiblesRemaining();
        const bool onlyKey=battle.keyPickup && remaining==1;
        const auto message=battle.warpstonePickup ? "COLLECT THE WARPSTONE" : onlyKey ? std::string("COLLECT THE ")+battle.courtKey->name
            : std::to_string(remaining)+(remaining==1 ? " COLLECTIBLE LEFT" : " COLLECTIBLES LEFT");
        const Color hue=battle.warpstonePickup ? warpstoneColor : onlyKey ? courtKeyColors[static_cast<std::size_t>(site.region)] : amber;
        plaque(cv,96,330,50,hue,message,hue,2,"WALK OVER THE MARKED ITEMS",cream);
    } else if (battle.powerNotice>0) {
        const auto i=static_cast<std::size_t>(battle.lastPower);
        centerLabel(cv,480,100,std::string(powerNames[i])+" COLLECTED",2,powerColors[i]);
    }
    if (battle.nextWave>0) plaque(cv,104,344,48,teal,"REINFORCEMENTS APPROACHING",cream,2,"VITALITY AND STAMINA RECOVERED",teal);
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
        plaque(cv,96,474,54,teal,goals[static_cast<std::size_t>(lesson)],teal,2,hints[static_cast<std::size_t>(lesson)],cream);
    }

    // Arrival: the name of the place, then what is known about it.
    if (arriving) {
        constexpr std::array regionStories{"THE TIDE PULLS TOWARD THE BEACON.", "THE FORGE FEEDS THE FLOOD.",
            "THE ANCHORS HELD THE FLOOD BELOW.", "THE WARPSTONE HAS TURNED THE TIDE."};
        constexpr std::array regionRules{"FLOOD SURGES PUSH WITH THE TIDE", "CINDERS STOP STAMINA RECOVERY",
            "GUARD TO BRACE AGAINST CURRENTS", "PARRIES GRANT A BRIEF WARD"};
        constexpr std::array bossStories{"THE KEEPER SEALED THE FLOODGATE.", "THE REGENT KEEPS THE FORGE BURNING.",
            "THE TIDEHEART DRIVES THE CURRENT.", "THE COURT SEALED THE WARPSTONE HERE."};
        const auto region=static_cast<std::size_t>(site.region);
        const bool drake=boss && boss->type==EnemyType::Drake;
        const bool told=(boss && !drake) || battle.node==regions[region].first || battle.node==1;
        const float shown=ease(battle.time/.30f)*(1-ease((battle.time-card+.45f)/.45f));
        const auto seen=static_cast<Uint8>(255*shown);
        const Color hue=drake ? coral : courtKeyColors[region];
        const std::string_view name=drake ? std::string_view("THE DRAKE INTERCEPTS") : std::string_view(site.name);
        const float span=textWidth(name,4)+44, slide=-60*(1-ease(battle.time/.30f)), y=98;
        for (int i=0;i<4;++i) cv.rect(480-span/2-40+i*14,y-6.f,span+80-i*28.f,told ? 78.f : 48.f,alpha(ink,static_cast<Uint8>(46*shown)));
        cv.rect(480-span/2*shown,y+38,span*shown,2,alpha(hue,seen));
        cv.diamond({480,y+39},5,alpha(hue,seen));
        centerLabel(cv,480+slide,y,name,4,alpha(cream,seen));
        if (told) {
            const char* story=battle.node==mirrorWarden ? "THE WARDEN STILL GUARDS MEDUSA'S COURT."
                : boss ? bossStories[region] : regionStories[region];
            centerLabel(cv,480,y+48,story,1,alpha(cream,seen));
            centerLabel(cv,480,y+60,regionRules[region],1,alpha(teal,seen));
        }
    }

    // Who is on the other side.
    if (boss) {
        bossWarnings(cv,battle,*boss);
        bossHealth(cv,battle,*boss);
    } else {
        float row=0;
        for (std::size_t i=battle.waveStart;i<battle.enemies.size();i++) {
            const auto& enemy=battle.enemies[i];
            if (enemy.body.health<=0) continue;
            const char* name=enemyName(enemy.type);
            label(cv,{944-textWidth(name,2),14+row},name,2,cream);
            bar(cv,{752,34+row},192,enemy.body.health/enemy.body.maxHealth,enemy.body.flash>0 ? blend(coral,cream,.5f) : coral,8);
            row+=38;
        }
    }

    // Keys along the bottom edge.
    const float floor=height-22;
    const bool hints=showControls && !boss;
    float x=16;
    if (hints) {
        x=keycap(cv,x,floor-20,"ARROWS","MOVE");
        x=keycap(cv,x,floor-20,keyName(options,Binding::Light),"LIGHT");
        x=keycap(cv,x,floor-20,keyName(options,Binding::Heavy),"HEAVY");
        x=keycap(cv,x,floor-20,keyName(options,Binding::Guard),"GUARD");
        x=keycap(cv,x,floor-20,keyName(options,Binding::Dodge),"DODGE");
    } else if (showControls) {
        keycap(cv,16,floor-40,controlName(options,Binding::Guard),"GUARD");
        keycap(cv,16,floor-20,controlName(options,Binding::Dodge),"DODGE");
        keycap(cv,776,floor-40,controlName(options,Binding::Light),"LIGHT");
        keycap(cv,776,floor-20,controlName(options,Binding::Heavy),"HEAVY");
    }
    float flare=hints ? x : 16;
    const float line=hints ? floor-20 : floor;
    flare=keycap(cv,flare,line,hints ? std::string(keyName(options,Binding::Flare)) : controlName(options,Binding::Flare),"FLARE")-8;
    for (int i=0;i<std::max(1,battle.flares);++i) icon(cv,{flare+i*18.f,line},flame,2,battle.flares>0 ? amber : Color{70,88,94,255});
    const std::string pause=hints ? "ESC PAUSE" : "ESC / START PAUSE";
    label(cv,{944-textWidth(pause,1),floor+4},pause,1,muted);
    if (hints) {
        const auto character=static_cast<std::size_t>(battle.character);
        constexpr std::array attackHints{"LIGHT LIGHT HEAVY  /  FORWARD + HEAVY TO LUNGE",
            "LIGHT LIGHT HEAVY  /  FORWARD + HEAVY TO LUNGE",
            "LIGHT FROST BOLT  /  HEAVY LIGHTNING LANCE",
            "LIGHT FLAME FAN  /  HEAVY FIRE RING"};
        label(cv,{944-textWidth(attackHints[character],1),floor-16},attackHints[character],1,teal);
        label(cv,{16,floor+4},"PAD  "+std::string(padName(options,Binding::Light))+" LIGHT  /  "+padName(options,Binding::Heavy)
            +" HEAVY  /  "+padName(options,Binding::Guard)+" GUARD  /  "+padName(options,Binding::Dodge)
            +" DODGE  /  "+padName(options,Binding::Flare)+" FLARE",1,muted);
    } else if (!boss && (battle.canLink() || battle.riposte>0))
        centerLabel(cv,480,floor+4,battle.canLink() ? "FOLLOW WITH LIGHT OR HEAVY" : "COUNTER WITH LIGHT OR HEAVY",1,cream);
}

} // namespace tideward
