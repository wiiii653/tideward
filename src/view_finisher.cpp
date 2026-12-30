#include "view_draw.hpp"

// Combo finishers and the final blow are presented entirely from simulation state, so they
// leave the fixed-step rules, replays and balance runs untouched.
namespace tideward::drawing {

namespace {

// Offsets land on whole pixels of the 480 x 270 pixel canvas so afterimages do not shimmer.
Vec snap(Vec p) { return {std::round(p.x*.5f)*2,std::round(p.y*.5f)*2}; }

Color finisherHue(Character character, Technique technique) {
    if (technique==Technique::Breaker) return coral;
    if (technique==Technique::Flow) return teal;
    switch (character) {
    case Character::Wizard: return frostAccent;
    case Character::Sorceress: return flameAccent;
    case Character::WarPrincess: return Color{255,199,105,255};
    case Character::Knight: break;
    }
    return amber;
}

void star(const Canvas& cv, Vec p, float size, Color c) {
    // Two crossed convex diamonds; a single eight-point fan would fold over itself.
    const float waist=std::max(1.5f,size*.16f);
    cv.polygon({p+Vec{0,-size},p+Vec{waist,0},p+Vec{0,size},p+Vec{-waist,0}},c);
    cv.polygon({p+Vec{-size,0},p+Vec{0,-waist},p+Vec{size,0},p+Vec{0,waist}},c);
    cv.rect(p.x-1,p.y-1,2,2,cream);
}

} // namespace

FinisherCue finisherCue(const Battle& battle) {
    FinisherCue cue;
    const auto& player=battle.player;
    if (player.action!=Action::Finisher || player.health<=0) return cue;
    const auto* attack=attackProfile(Action::Finisher,battle.character);
    if (!attack) return cue;
    cue.swinging=true;
    cue.timer=player.timer;
    cue.impact=attack->impact;
    cue.activeEnd=attack->activeEnd;
    cue.advance=attack->advance;
    cue.hue=finisherHue(battle.character,battle.technique);
    cue.focus=player.position+Vec{player.aim.x*46,-30+player.aim.y*26};
    if (player.timer<attack->impact) return cue;
    cue.since=player.timer-attack->impact;
    Vec sum{};
    int struck=0;
    for (const auto& enemy : battle.enemies) {
        if (enemy.body.impactFlash<=0) continue;
        sum+=enemy.body.position+enemy.body.slide+Vec{0,-30};
        ++struck;
    }
    if (struck>0) {
        cue.connected=true;
        cue.focus=interpolate(player.position+Vec{0,-34},sum*(1.f/struck),.62f);
    }
    return cue;
}

float finisherZoom(const FinisherCue& cue) {
    if (!cue.swinging) return 1;
    if (cue.timer<cue.impact) {
        // Lean in slightly while the blade is raised, then punch in on contact.
        return 1+.025f*ease((cue.timer-cue.impact*.4f)/(cue.impact*.6f));
    }
    const float swell=cue.connected ? .08f : .025f;
    if (cue.since<.03f) return 1.025f+(swell-.025f)*ease(cue.since/.03f);
    return 1+swell*(1-ease((cue.since-.03f)/.2f));
}

void dodgeTrail(const Canvas& cv, const Fighter& hero, int style) {
    if (hero.action!=Action::Dodge || hero.health<=0) return;
    constexpr float length=.25f, gap=.036f, speed=434;
    const Color hue=heroHue(style);
    const float fade=std::min(1.f,(length-hero.timer)/.07f);
    Canvas ghost=cv;
    ghost.silhouette=ghost.posing=true;
    for (int k=4;k>=1;--k) {
        Fighter echo=hero;
        echo.timer=hero.timer-gap*k;
        if (echo.timer<0) continue;
        echo.position=snap(hero.position-hero.aim*(speed*gap*k));
        echo.flash=echo.impactFlash=0;
        echo.charged=false;
        ghost.silhouetteColor=alpha(blend(hue,ink,.12f*k),static_cast<Uint8>((188-k*36)*fade));
        figure(ghost,echo,style,false,1.f,false);
    }
    // Wind streaks run beside the body, longest in the middle of the move.
    const float reach=70*std::sin(pi*std::min(1.f,hero.timer/length));
    for (int i=0;i<5;++i) {
        const Vec from=hero.position+Vec{0,-10.f-i*13}-hero.aim*(16+10*random(i,891));
        cv.segment(from,from-hero.aim*(reach*(.5f+.6f*random(i,892))),2,alpha(i%2 ? cream : hue,210));
    }
}

void finisherWindup(const Canvas& cv, const Fighter& hero, const FinisherCue& cue, int style) {
    if (!cue.swinging) return;
    const float face=hero.facing.x<0 ? -1.f : 1.f;
    // A blade glint marks the held anticipation pose.
    const float raise=(cue.timer-cue.impact*.45f)/(cue.impact*.55f);
    if (raise>0 && raise<1.05f) {
        const Vec tip=hero.position+Vec{-50*face,-104};
        const float twinkle=std::sin(std::min(raise,1.f)*pi);
        cv.glow(tip,22*twinkle,22*twinkle,alpha(cue.hue,static_cast<Uint8>(120*twinkle)));
        star(cv,snap(tip),3+11*twinkle,alpha(cream,static_cast<Uint8>(235*twinkle)));
    }
    // Afterimages trail the swing at 30 ms intervals.
    if (cue.timer<cue.impact*.5f || cue.timer>cue.activeEnd+.1f) return;
    Canvas ghost=cv;
    ghost.silhouette=ghost.posing=true;
    const auto& attack=*attackProfile(Action::Finisher);
    for (int k=3;k>=1;--k) {
        Fighter echo=hero;
        echo.timer=std::max(0.f,hero.timer-.03f*k);
        echo.position=snap(hero.position-hero.aim*(cue.advance*(swingGlide(attack,hero.timer)-swingGlide(attack,echo.timer))));
        echo.flash=echo.impactFlash=0;
        echo.charged=false;
        ghost.silhouetteColor=alpha(cue.hue,static_cast<Uint8>(150-k*38));
        figure(ghost,echo,style,false,1.f,false);
    }
}

void finisherImpact(const Canvas& cv, const Fighter& hero, const FinisherCue& cue, const Fighter* const* struck,
                    std::size_t struckCount, int playerStyle, const int* styles, bool gore) {
    if (!cue.connected) return;
    // Impact frame: the arena drops to ink and the blow reads as bright silhouettes.
    if (cue.since<.05f && struckCount>0) {
        Canvas flash=cv;
        flash.silhouette=true;
        if (!cv.reduceFlashes) {
            cv.rect(-20,-20,1000,580,alpha(ink,196));
            flash.silhouetteColor=cue.hue;
            figure(flash,hero,playerStyle,false,1.f,false);
            flash.silhouetteColor=Color{255,250,236,255};
        } else {
            flash.silhouetteColor=Color{255,250,236,128};
        }
        for (std::size_t i=0;i<struckCount;++i) {
            if (styles[i]==drakeStyle) drake(flash,*struck[i],nullptr,gore,false);
            else figure(flash,*struck[i],styles[i],gore,1.f,false);
        }
    }
    // Stepped speed lines and a shock ring radiate from the point of contact.
    const float life=.2f;
    if (cue.since>=life) return;
    const float fade=1-cue.since/life;
    const float reach=std::floor((cue.since/life)*4)/4;
    for (int i=0;i<22;++i) {
        const float a=i*(2*pi/22)+random(i,903)*.22f;
        const Vec d{std::cos(a),std::sin(a)*.62f};
        const float inner=58+150*reach+random(i,907)*24;
        const float span=(40+random(i,911)*60)*(1-reach*.6f);
        cv.segment(cue.focus+d*inner,cue.focus+d*(inner+span),i%3==0 ? 3.f : 2.f,
                   alpha(i%2 ? cream : cue.hue,static_cast<Uint8>(215*fade)));
    }
    const float ring=18+130*ease(cue.since/life);
    cv.disk(cue.focus,ring,ring*.55f,alpha(cue.hue,static_cast<Uint8>(230*fade)),false);
    cv.disk(cue.focus,ring*.82f,ring*.45f,alpha(cream,static_cast<Uint8>(150*fade)),false);
    if (cue.since<.09f) {
        const float burst=1-cue.since/.09f;
        star(cv,snap(cue.focus),10+34*burst,alpha(cream,static_cast<Uint8>(240*burst)));
    }
}

const Fighter* finalVictim(const Battle& battle) {
    if (battle.wave!=battle.totalWaves || battle.player.health<=0 || battle.enemies.empty()) return nullptr;
    const Fighter* latest=nullptr;
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();++i) {
        const auto& body=battle.enemies[i].body;
        if (body.health>0) return nullptr;
        if (!latest || body.fall<latest->fall) latest=&body;
    }
    return latest && latest->fall<.7f ? latest : nullptr;
}

float finalBlowFall(float fall) {
    // The last body falls at half speed for 0.4 s, then catches up as the clock stops at 0.7 s.
    return fall<.4f ? fall*.5f : std::min(.7f,.2f+(fall-.4f)*(.5f/.3f));
}

void finalBlowBanner(const Canvas& cv, const Fighter& victim, Color hue, float middle) {
    const float t=victim.fall;
    const float in=ease(t/.12f), out=1-ease((t-.55f)/.15f);
    const float shown=in*out;
    if (shown<=0) return;
    const float bar=std::round(39*shown)*2;
    cv.rect(0,0,960,bar,ink);
    cv.rect(0,540-bar,960,bar,ink);
    cv.rect(0,bar,960,2,alpha(hue,static_cast<Uint8>(200*shown)));
    cv.rect(0,538-bar,960,2,alpha(hue,static_cast<Uint8>(200*shown)));
    const int scale=t<.05f ? 7 : t<.1f ? 6 : 5;
    const std::string_view label="FINAL BLOW";
    const float y=middle-scale*3.5f;
    const float w=textWidth(label,scale);
    const float slide=(1-in)*-90;
    cv.rect(480-w/2-24+slide,y-12,w+48,scale*7+24.f,alpha(ink,static_cast<Uint8>(200*shown)));
    cv.rect(480-w/2-24+slide,y-12,w+48,3,alpha(hue,static_cast<Uint8>(255*shown)));
    cv.rect(480-w/2-24+slide,y+scale*7+9,w+48,3,alpha(hue,static_cast<Uint8>(255*shown)));
    center(cv,480+slide+scale*.5f,y+scale*.5f,label,scale,alpha(outline,static_cast<Uint8>(255*shown)));
    center(cv,480+slide,y,label,scale,alpha(t<.04f ? Color{255,255,255,255} : hue,static_cast<Uint8>(255*shown)));
}

} // namespace tideward::drawing
