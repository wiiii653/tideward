#include "view_scene.hpp"
#include "input_bindings.hpp"

// What the player reads during a fight. It sits on the scene itself, over a little shade, so the
// arena keeps the whole screen. HUD Text Size makes every line of it one size larger.
namespace tideward {
using namespace drawing;

namespace {

constexpr std::array<Color,4> powerColors{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
constexpr std::array<const char*,4> powerNames{"VITALITY","STAMINA","FURY","WARD"};

// Large text steps back down wherever it would not fit.
int fitted(std::string_view value, int scale, float span) {
    while (scale>1 && textWidth(value,scale)>span) --scale;
    return scale;
}

void plaque(const Canvas& cv, float y, float w, float h, Color accent, std::string_view head, Color headHue, std::string_view line, Color lineHue, bool large) {
    const int fine=fitted(line,large ? 2 : 1,w-24);
    panel(cv,480-w/2,y,w,h,accent,214);
    center(cv,480,y+10,head,fitted(head,large ? 3 : 2,w-24),headHue);
    center(cv,480,y+h-8-7*fine,line,fine,lineHue);
}

// One line on a little shade of its own, with the time left to answer it.
void prompt(const Canvas& cv, std::string_view value, Color hue, bool large, float left=-1) {
    const int scale=large ? 3 : 2;
    const float top=large ? 60.f : 51.f, tall=7.f*scale, w=std::max(154.f,textWidth(value,scale));
    for (int i=0;i<3;++i) cv.rect(480-w/2-22+i*8,top-5+i*2.f,w+44-i*16.f,tall+(left<0 ? 10.f : 20.f)-i*4.f,alpha(ink,72));
    centerLabel(cv,480,top,value,scale,hue);
    if (left>=0) bar(cv,{403,top+tall+5},154,left,hue,5);
}

void bossWarnings(const Canvas& cv, const Battle& battle, const Enemy& boss, bool large) {
    const int small=large ? 2 : 1;
    const auto warning=[&](int row, const char* name, Color hue, float remaining, const char* state) {
        const float y=14.f+row*(large ? 50.f : 38.f), under=y+6+7*(small+1), left=944-textWidth(state,small);
        label(cv,{944-textWidth(name,small+1),y},name,small+1,hue);
        bar(cv,{748,under+(large ? 3.f : 0.f)},large ? std::min(94.f,left-756) : 130.f,remaining,hue,8);
        label(cv,{left,under},state,small,cream);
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

void bossHealth(const Canvas& cv, const Battle& battle, const Enemy& boss, bool large) {
    const int small=large ? 2 : 1;
    const float y=512, span=large ? 408.f : 520.f, x=480-span/2;
    centerLabel(cv,480,y-10-7*(small+1),battle.node==mirrorWarden && boss.type==EnemyType::Regent ? "MIRROR WARDEN" : enemyName(boss.type),small+1,cream);
    bar(cv,{x,y},span,boss.body.health/boss.body.maxHealth,boss.body.flash>0 ? blend(coral,cream,.5f) : coral,14);
    for (float end : {x-10,x+span+10}) {
        cv.diamond({end,y+7},11,outline);
        cv.diamond({end,y+7},8,coral);
        cv.diamond({end,y+5},3,cream);
    }
    if (boss.type!=EnemyType::Medusa) return;
    const auto phase="PHASE "+std::to_string(battle.medusaPhase)+" / "+std::to_string(medusaPhaseThresholds.size()+1);
    label(cv,{x+span-textWidth(phase,small),y-7-7*small},phase,small,gazeJade);
    for (const float threshold : medusaPhaseThresholds) {
        const float edge=x+span*threshold;
        cv.rect(edge-2,y-4,5,22,outline);
        cv.rect(edge-1,y-3,2,20,cream);
    }
}

// What the moment asks for, across the middle of the screen.
void notices(const Canvas& cv, const Battle& battle, const Options& options, int lesson, bool collecting) {
    const bool large=options.hudText==HudText::Large;
    if (collecting) prompt(cv,"AREA CLEAR",teal,large);
    else if (battle.riposte>0) prompt(cv,"RIPOSTE READY",teal,large,battle.riposte/battle.riposteDuration());
    else if (battle.followTime>0 && (battle.canLink() || battle.chainHits>1))
        prompt(cv,battle.chainHits>1 ? std::to_string(battle.chainHits)+" HIT CHAIN" : "CHAIN READY",amber,large,battle.followTime/.47f);
    else if (battle.challenge!=Challenge::None) {
        auto terms=std::string(challengeNames[static_cast<std::size_t>(battle.challenge)]);
        if (battle.challenge==Challenge::Timed)
            terms="TIME LEFT  "+std::to_string(static_cast<int>(std::ceil(std::max(0.f,challengeTime-battle.time))))+"S";
        prompt(cv,terms,amber,large);
    }

    if (collecting) {
        const auto remaining=battle.collectiblesRemaining();
        const bool onlyKey=battle.keyPickup && remaining==1;
        const auto message=battle.warpstonePickup ? "COLLECT THE WARPSTONE" : onlyKey ? std::string("COLLECT THE ")+battle.courtKey->name
            : std::to_string(remaining)+(remaining==1 ? " COLLECTIBLE LEFT" : " COLLECTIBLES LEFT");
        const Color hue=battle.warpstonePickup ? warpstoneColor : onlyKey ? courtKeyColors[static_cast<std::size_t>(sites[battle.node].region)] : amber;
        plaque(cv,large ? 100.f : 96.f,large ? 470.f : 330.f,large ? 64.f : 50.f,hue,message,hue,"WALK OVER THE MARKED ITEMS",cream,large);
    } else if (battle.powerNotice>0) {
        const auto i=static_cast<std::size_t>(battle.lastPower);
        centerLabel(cv,480,100,std::string(powerNames[i])+" COLLECTED",large ? 3 : 2,powerColors[i]);
    }
    if (battle.nextWave>0) plaque(cv,104,large ? 510.f : 344.f,large ? 62.f : 48.f,teal,"REINFORCEMENTS APPROACHING",cream,"VITALITY AND STAMINA RECOVERED",teal,large);
    if (lesson>=0) {
        constexpr std::array<const char*,6> goals{
            "MOVE TOWARD THE SENTRY","PARRY THE SENTRY","STRIKE WHILE CHARGED","LAND A THREE HIT CHAIN","STRIKE IN EVERY DIRECTION","FINISH THE SENTRY"
        };
        const std::array<std::string,6> hints{
            "USE YOUR MOVEMENT KEYS, ARROWS OR LEFT STICK.",
            "TAP GUARD ("+controlName(options,Binding::Guard)+") JUST BEFORE IMPACT.",
            "USE LIGHT OR HEAVY WHILE RIPOSTE READY IS LIT.",
            "LIGHT, LIGHT, HEAVY. PRESS THE NEXT ATTACK AS EACH HIT LANDS.",
            "HOLD A DIRECTION AND PRESS LIGHT. HEAVY HAS A STRIKE FOR EACH ONE TOO.",
            "LIGHT ATTACKS ARE QUICK. HEAVY ATTACKS CAN STAGGER."
        };
        const bool ways=lesson==4;
        plaque(cv,large ? 100.f : 96.f,large ? 884.f : 474.f,(ways ? 88.f : 54.f)+(large ? 12.f : 0.f),teal,
               goals[static_cast<std::size_t>(lesson)],teal,hints[static_cast<std::size_t>(lesson)],cream,large);
        if (ways) strikeMarks(cv,{480,large ? 143.f : 133.f},battle,large ? 2 : 1);
    }
}

// The keys along the bottom edge in large letters. What each attack button would do now takes the place of
// the table that lists every strike.
void largeKeys(const Canvas& cv, const Battle& battle, const Options& options, bool showControls, bool boss) {
    constexpr float line=510;
    const auto cap=[&](float x, float y, const std::string& both, const std::string& key, const char* use, float end) {
        const auto over=[&](const std::string& name) { return x+textWidth(name,2)+21+textWidth(use,2)>end; };
        return over(both) ? keycap(cv,x,y,key,use,over(key) ? 1 : 2) : keycap(cv,x,y,both,use,2);
    };
    const auto own=[&](float x, float y, Binding binding, const char* use, float end) {
        return cap(x,y,controlName(options,binding),keyName(options,binding),use,end);
    };
    if (showControls && !boss) {
        label(cv,{16,line-48},"HOLD A DIRECTION WITH AN ATTACK FOR ANOTHER STRIKE.",2,teal);
        cap(16,line-28,"ARROWS / STICK","ARROWS","MOVE",264);
        own(276,line-28,Binding::Guard,"GUARD",452);
        own(464,line-28,Binding::Dodge,"DODGE",670);
    } else if (showControls) {
        own(16,line-56,Binding::Guard,"GUARD",250);
        own(16,line-28,Binding::Dodge,"DODGE",250);
    }
    const float flare=own(16,line,Binding::Flare,"FLARE",190)-12;
    const int stock=std::max(1,battle.flares);
    for (int i=0;i<stock;++i) icon(cv,{flare+i*18.f,line+4},flameIcon,2,battle.flares>0 ? amber : Color{70,88,94,255});
    strikeReadout(cv,{730,line-48},battle,options);
    constexpr std::string_view pause="ESC / START PAUSE";
    label(cv,{944-textWidth(pause,2),line+9},pause,2,muted);
    if (!boss && (battle.canLink() || battle.riposte>0))
        centerLabel(cv,480,line+6,battle.canLink() ? "FOLLOW WITH LIGHT OR HEAVY" : "COUNTER WITH LIGHT OR HEAVY",2,cream);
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
    // Where each face sits above the feet, and how close to stand so a hat still fits.
    struct Pose { float x, brow, size; };
    constexpr std::array<Pose,4> poses{{{20,71,1.32f},{20,72,1.32f},{18,87,.98f},{18,83,1.22f}}};
    const Pose& pose=poses[static_cast<std::size_t>(battle.character)];
    Fighter face;
    face.position={pose.x,22+pose.brow*figureScale(style)*pose.size};
    face.gait=battle.player.gait*.6f;
    face.flash=battle.player.flash;
    face.recoil={-1,0};
    face.impactFlash=battle.player.impactFlash;
    Canvas close=cv;
    close.posing=true;
    figure(close,face,style,false,pose.size,false);
    drawing::stage={};
    toFrame();
}

// A panel covers the middle of the screen while the fight is paused or over.
void View::hud(const Battle& battle, const Options& options, int lesson, bool replay, bool showControls, bool covered) {
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    const auto& site=sites[battle.node];
    const auto& hero=battle.player;
    const bool large=options.hudText==HudText::Large;
    const int small=large ? 2 : 1;
    const bool closing=lesson<0 && finalVictim(battle);
    const bool collecting=battle.collecting() && !closing;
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
    // Pale stone needs a deeper shade behind the names than a night sky does.
    const bool pale=site.theme==9 && lesson<0;
    scrim(cv,0,(pale ? 104.f : 80.f)+(large ? 20.f : 0.f),pale ? 232 : 150);
    scrim(cv,height,large ? -96.f : -72.f,pale ? 226 : 150);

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
    bar(cv,{94,large ? 14.f : 16.f},204,wounded,hero.flash>0 ? blend(life,cream,.55f) : life,large ? 25.f : 18.f);
    icon(cv,{74,large ? 19.f : 17.f},heartIcon,2,life);
    const auto vitality=std::to_string(static_cast<int>(std::ceil(hero.health)));
    const auto most="/ "+std::to_string(static_cast<int>(hero.maxHealth));
    const float drained=94+204*std::clamp(wounded,0.f,1.f);
    gaugeText(cv,{100,large ? 16.f : 18.f},vitality,small+1,drained);
    gaugeText(cv,{292-textWidth(most,small),22},most,small,drained);
    bar(cv,{94,large ? 47.f : 42.f},164,battle.stamina/100,amber,10);
    icon(cv,{74,large ? 44.f : 39.f},boltIcon,2,amber);
    float chip=76;
    const auto lent=[&](const Icon& bits,const char* name,float left,Color hue) {
        const float y=large ? 67.f : 59.f, unit=static_cast<float>(small);
        icon(cv,{chip,y},bits,unit,hue);
        label(cv,{chip+4+8*unit,y},name,small,hue);
        bar(cv,{chip+9+32*unit,y+unit*3-2},38,left,hue,2+2*unit);
        chip+=large ? 128.f : 94.f;
    };
    if (battle.fury>0) lent(flameIcon,"FURY",battle.fury/7,powerColors[2]);
    if (battle.ward>0) lent(shieldIcon,"WARD",battle.ward/14,powerColors[3]);

    // Where this is, and what the moment asks for. A large card names the place on arrival.
    constexpr float card=2.8f;
    const bool contested=std::any_of(battle.enemies.begin()+static_cast<std::ptrdiff_t>(battle.waveStart),battle.enemies.end(),
        [](const Enemy& enemy) { return enemy.body.health>0; });
    const bool arriving=lesson<0 && !covered && contested && battle.wave==1 && battle.time<card;
    const std::string_view name=lesson>=0 ? "TRAINING YARD" : site.name;
    if (!arriving) centerLabel(cv,480,large ? 12.f : 14.f,name,fitted(name,small+1,340),cream);
    std::string where=lesson>=0 ? "" : battle.rising ? "HIGH TIDE" : "LOW TIDE";
    if (replay) where="REPLAY / "+where;
    if (battle.totalWaves>1) where+=(where.empty() ? "WAVE " : "  /  WAVE ")+std::to_string(battle.wave)+" OF "+std::to_string(battle.totalWaves);
    if (!where.empty()) centerLabel(cv,480,arriving ? 18.f : large ? 39.f : 34.f,where,fitted(where,small,420),battle.rising ? coral : teal);
    if (!covered) notices(cv,battle,options,lesson,collecting);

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
        const std::string_view title=drake ? std::string_view("THE DRAKE INTERCEPTS") : name;
        const std::string_view story=battle.node==mirrorWarden ? "THE WARDEN STILL GUARDS MEDUSA'S COURT."
            : boss ? bossStories[region] : regionStories[region];
        const float written=told && large ? textWidth(story,2) : 0.f;
        const float span=std::max(textWidth(title,4),written)+44, slide=-60*(1-ease(battle.time/.30f)), y=98;
        for (int i=0;i<4;++i) cv.rect(480-span/2-40+i*14,y-6.f,span+80-i*28.f,told ? large ? 98.f : 78.f : 48.f,alpha(ink,static_cast<Uint8>(46*shown)));
        cv.rect(480-span/2*shown,y+38,span*shown,2,alpha(hue,seen));
        cv.diamond({480,y+39},5,alpha(hue,seen));
        centerLabel(cv,480+slide,y,title,4,alpha(cream,seen));
        if (told) {
            centerLabel(cv,480,y+48,story,small,alpha(cream,seen));
            centerLabel(cv,480,y+53+7*small,regionRules[region],small,alpha(teal,seen));
        }
    }

    // Who is on the other side.
    if (boss) {
        bossWarnings(cv,battle,*boss,large);
        bossHealth(cv,battle,*boss,large);
    } else {
        float row=0;
        for (std::size_t i=battle.waveStart;i<battle.enemies.size();i++) {
            const auto& enemy=battle.enemies[i];
            if (enemy.body.health<=0) continue;
            const char* foe=enemyName(enemy.type);
            label(cv,{944-textWidth(foe,small+1),14+row},foe,small+1,cream);
            bar(cv,{752,large ? 41+row : 34+row},192,enemy.body.health/enemy.body.maxHealth,enemy.body.flash>0 ? blend(coral,cream,.5f) : coral,8);
            row+=large ? 46.f : 38.f;
        }
    }

    // Keys along the bottom edge. Larger ones, or a strip of boons, would show around the edges of an overlay.
    if (covered && (large || battle.hasBoons())) return;
    if (large) {
        largeKeys(cv,battle,options,showControls,boss!=nullptr);
        return;
    }
    const float floor=height-22;
    const bool hints=showControls && !boss;
    float x=16;
    if (hints) {
        label(cv,{x,floor-36},"HOLD A DIRECTION WITH AN ATTACK FOR ANOTHER STRIKE.  LIGHT, LIGHT, HEAVY MAKES A CHAIN.",1,teal);
        x=keycap(cv,x,floor-20,"ARROWS","MOVE");
        x=keycap(cv,x,floor-20,keyName(options,Binding::Guard),"GUARD");
        x=keycap(cv,x,floor-20,keyName(options,Binding::Dodge),"DODGE");
    } else if (showControls) {
        keycap(cv,16,floor-40,controlName(options,Binding::Guard),"GUARD");
        keycap(cv,16,floor-20,controlName(options,Binding::Dodge),"DODGE");
    }
    float flare=hints ? x : 16;
    const float line=hints ? floor-20 : floor;
    flare=keycap(cv,flare,line,hints ? std::string(keyName(options,Binding::Flare)) : controlName(options,Binding::Flare),"FLARE")-8;
    const int stock=std::max(1,battle.flares);
    for (int i=0;i<stock;++i) icon(cv,{flare+i*18.f,line},flameIcon,2,battle.flares>0 ? amber : Color{70,88,94,255});
    if (hints) {
        keycap(cv,flare+stock*18.f+8,line,"ESC","PAUSE");
        label(cv,{16,floor+4},"PAD  LEFT STICK MOVE  /  "+std::string(padName(options,Binding::Guard))+" GUARD  /  "+padName(options,Binding::Dodge)
            +" DODGE  /  "+padName(options,Binding::Flare)+" FLARE  /  START PAUSE",1,muted);
        // The whole set of strikes, for as long as the controls are shown.
        constexpr float table=754, light=table+15, heavy=light+79;
        for (int i=0;i<3;++i) cv.rect(table-14+i*6,floor-66+i*3,width-table+14-i*6,height-floor+66-i*3,alpha(ink,60));
        const auto head=[&](float at,Binding binding,std::string_view use) {
            auto key=controlName(options,binding);
            if (textWidth(key,1)+15+textWidth(use,1)>77) key=keyName(options,binding);
            keycap(cv,at,floor-60,key,textWidth(key,1)+15+textWidth(use,1)>77 ? "" : use);
        };
        head(light,Binding::Light,"LIGHT");
        head(heavy,Binding::Heavy,"HEAVY");
        strikeTable(cv,{table,floor-39},light,heavy,battle.character,&battle);
        return;
    }
    strikeReadout(cv,{796,floor-40},battle,options);
    constexpr std::string_view pause="ESC / START PAUSE";
    label(cv,{944-textWidth(pause,1),floor+4},pause,1,muted);
    if (!boss && (battle.canLink() || battle.riposte>0))
        centerLabel(cv,480,floor+4,battle.canLink() ? "FOLLOW WITH LIGHT OR HEAVY" : "COUNTER WITH LIGHT OR HEAVY",1,cream);
}

} // namespace tideward
