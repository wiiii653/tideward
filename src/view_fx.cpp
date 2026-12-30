#include "view_paint.hpp"

namespace tideward::drawing {

// Spilled blood: overlapping lobes with a wet core and a few drops thrown clear of it.
void stains(const Canvas& cv, const Battle& battle) {
    for (const auto& stain : battle.stains) {
        const Vec p=stain.position;
        const float r=stain.size;
        const int salt=static_cast<int>(stain.pattern & 0xffffu);
        if (r<6) {
            cv.disk(p,r,r*.5f,alpha(bloodDark,225));
            continue;
        }
        for (int i=0;i<6;++i) {
            const float a=(i+random(i,salt))*(pi/3), out=r*(.35f+.5f*random(i+9,salt)), lobe=r*(.30f+.28f*random(i+3,salt));
            cv.disk(p+Vec{std::cos(a)*out,std::sin(a)*out*.42f},lobe,lobe*.46f,bloodDark);
        }
        cv.disk(p,r*.66f,r*.30f,bloodDark);
        cv.disk(p+Vec{r*.06f,-r*.03f},r*.46f,r*.17f,blend(bloodDark,blood,.62f));
        cv.rect(p.x-r*.22f,p.y-r*.10f,r*.26f,cv.grid(),alpha({214,74,84,255},170));
        for (int i=0;i<5;++i) {
            const Vec fleck=p+Vec{(random(i,salt+1)-.5f)*r*3.4f,(random(i+7,salt)-.5f)*r*1.3f};
            cv.disk(fleck,1+random(i+4,salt)*3,1+random(i+4,salt)*1.4f,bloodDark);
        }
    }
}

static Color dustTone(const Battle& battle) {
    constexpr std::array<Color,4> tones{{{128,158,168,255},{196,148,110,255},{112,150,162,255},{214,206,178,255}}};
    return tones[static_cast<std::size_t>(sites[battle.node].region)];
}

// Dust that is meant to be seen stands out from the floor it came from.
static Color strikeDust(const Battle& battle) { return blend(dustTone(battle),cream,.42f); }

// Puffs swell, then break up from the underside.
static void puff(const Canvas& cv, Vec p, float size, float progress, Color tone) {
    if (progress<0 || progress>=1) return;
    const float thin=std::floor((1-progress)*4)/4, radius=size*(.9f+1.25f*progress);
    const Vec rise=p+Vec{0,-6*progress};
    cv.disk(rise,radius,radius*.62f,alpha(blend(tone,outline,.52f),static_cast<Uint8>(172*thin)));
    cv.disk(rise+Vec{-radius*.16f,-radius*.20f},radius*.70f,radius*.42f,alpha(blend(tone,outline,.18f),static_cast<Uint8>(150*thin)));
    if (progress<.55f) cv.disk(rise+Vec{-radius*.28f,-radius*.36f},radius*.34f,radius*.18f,alpha(blend(tone,cream,.5f),static_cast<Uint8>(190*thin)));
}

void debris(const Canvas& cv, const Battle& battle, bool gore, bool subdued, bool flying) {
    // Draw the newest impact feedback first when the particle budget is full.
    int remaining=subdued ? 24 : 64;
    for (auto it=battle.particles.rbegin();it!=battle.particles.rend() && remaining>0;++it) {
        const auto& part=*it;
        if (subdued && (part.kind==Debris::Dust || part.kind==Debris::Brine || part.kind==Debris::Blood)) continue;
        if (!gore && (part.kind==Debris::Head || part.kind==Debris::Gore || part.kind==Debris::Blood)) continue;
        --remaining;
        if (flying!=(part.lift>0 && part.kind!=Debris::Dust)) continue;
        const Vec ground=part.position;
        const Vec p=ground+Vec{0,-std::max(0.f,part.lift)};
        const float r=part.size, g=cv.grid();
        const float fade=std::min(1.f,(part.lifetime-part.age)*4);
        const Vec twist{std::cos(part.age*part.spin),std::sin(part.age*part.spin)};
        const Vec cross{-twist.y,twist.x};
        const Vec heading=unit(part.velocity+Vec{0,-part.rise*.62f});
        switch (part.kind) {
        case Debris::Head:
            cv.disk(ground,8,3,alpha(outline,145));
            cv.polygon({p+twist*r,p+cross*r,p-twist*r,p-cross*r},alpha(bloodDark,static_cast<Uint8>(255*fade)));
            cv.disk(p+twist*2,r*.76f,r*.65f,bone);
            cv.segment(p-cross*2,p+twist*5-cross*2,2,outline);
            cv.line(p-twist*4,p+cross*6,blood);
            break;
        case Debris::Gore:
            cv.polygon({p+twist*(r+2),p+cross*(r*.72f+2),p-twist*(r*.66f+2),p-cross*(r*.62f+2)},outline);
            cv.polygon({p+twist*r,p+cross*r*.72f,p-twist*r*.66f,p-cross*r*.62f},bloodDark);
            cv.segment(p-twist*r*.42f,p+twist*r*.62f,2,blood);
            break;
        case Debris::Blood: {
            // Drops stretch as they fly and carry a bright head.
            const float w=std::max(g,r);
            cv.segment(p-heading*r*4.2f,p-heading*r*1.5f,w*.7f,alpha(bloodDark,static_cast<Uint8>(255*fade)));
            cv.segment(p-heading*r*2.f,p,w*1.25f,alpha(blood,static_cast<Uint8>(255*fade)));
            cv.rect(p.x-g*.5f,p.y-g*.5f,g,g,alpha({238,82,88,255},static_cast<Uint8>(255*fade)));
            break;
        }
        case Debris::Spark: {
            // White at the head, cooling along the tail.
            const float reach=r*(part.lift>0 ? 7.f : 3.f)*fade;
            cv.line(p-heading*reach,p,alpha({222,96,48,255},static_cast<Uint8>(255*fade)));
            cv.line(p-heading*(reach*.62f),p,alpha({255,176,72,255},static_cast<Uint8>(255*fade)));
            cv.line(p-heading*(reach*.26f),p,{255,250,226,255});
            if (part.lift>0 && r>3.4f) cv.rect(p.x-g,p.y-g,g*2,g*2,{255,250,226,255});
            break;
        }
        case Debris::Brine:
            cv.segment(p-heading*r*2.4f,p,std::max(g,r*.8f),alpha({62,148,158,255},static_cast<Uint8>(210*fade)));
            cv.rect(p.x-g*.5f,p.y-g*.5f,g,g,alpha({206,250,240,255},static_cast<Uint8>(255*fade)));
            break;
        case Debris::Shell:
            cv.polygon({p+twist*(r+2),p+cross*(r+2),p-twist*(r+2)},alpha(outline,static_cast<Uint8>(232*fade)));
            cv.polygon({p+twist*r,p+cross*r,p-twist*r},alpha(Color{215,192,137,255},static_cast<Uint8>(255*fade)));
            cv.rect(p.x-g*.5f,p.y-g*.5f,g,g,alpha({255,244,206,255},static_cast<Uint8>(255*fade)));
            break;
        case Debris::Dust:
            puff(cv,p,r,part.age/part.lifetime,dustTone(battle));
            break;
        }
    }
}

// A blade in motion smears: a pale cutting edge, a colored body and a tail that narrows to a point.
void smear(const Canvas& cv, const Swipe* path, int count, Color hue, float breadth, bool behind) {
    const auto band=[&](float depth,float over,float until,Color color) {
        for (int i=0;i+1<count;++i) {
            const float a=static_cast<float>(i)/(count-1), b=std::min(until,static_cast<float>(i+1)/(count-1));
            if (a>=until) break;
            if (path[i].behind!=behind) continue;
            const auto width=[&](float age) { return depth*breadth*(1-age/until); };
            const Swipe &now=path[i], &was=path[i+1];
            const Vec cut=unit(now.tip-now.grip)*over, trailing=unit(was.tip-was.grip)*over;
            cv.polygon({now.tip+cut,was.tip+trailing,interpolate(was.tip,was.grip,width(b)),interpolate(now.tip,now.grip,width(a))},color);
        }
    };
    band(1.12f,4,1,alpha(outline,110));
    band(1,2,1,alpha(blend(hue,ink,.46f),190));
    band(.72f,2,.90f,hue);
    band(.36f,3,.70f,cv.reduceFlashes ? blend(hue,cream,.5f) : Color{255,253,240,255});
}

void thrust(const Canvas& cv, Vec from, Vec to, Color hue, float fade, float breadth) {
    if (fade<=0) return;
    const Vec axis=unit(to-from), side{-axis.y,axis.x};
    const auto spear=[&](float width,float start,float over,Color c) {
        const Vec wide=interpolate(from,to,.78f);
        width*=breadth;
        cv.polygon({interpolate(from,to,start),wide+side*(width*fade),to+axis*(over*fade),wide-side*(width*fade)},
                   alpha(c,static_cast<Uint8>(c.a*std::min(1.f,fade*1.6f))));
    };
    spear(18,0,27,alpha(outline,120));
    spear(15,.03f,24,alpha(blend(hue,ink,.46f),220));
    spear(10,.14f,20,hue);
    spear(4.6f,.32f,15,cv.reduceFlashes ? blend(hue,cream,.5f) : Color{255,253,240,255});
    for (float edge : {-1.f,1.f}) {
        const Vec lane=side*(edge*(17+9*(1-fade))*breadth);
        cv.segment(interpolate(from,to,.30f)+lane,interpolate(from,to,.30f+.55f*fade)+lane,2,alpha(hue,static_cast<Uint8>(230*fade)));
    }
}

// A blow that lands bursts: a hard white star, then shards thrown on along the blow. The keener the blow,
// the more of a needle the star becomes.
static void burst(const Canvas& cv, Vec p, Vec along, float age, float size, Color hue, int salt, float keen=0) {
    if (age<0 || age>=1) return;
    const auto drawn=[keen](float blunt,float sharp) { return blunt+(sharp-blunt)*keen; };
    const Vec axis=unit({along.x,along.y*.6f}), side{-axis.y,axis.x};
    const Color hot=cv.reduceFlashes ? blend(hue,cream,.6f) : Color{255,253,240,255};
    const float star=age<.30f ? .82f+.6f*age : 1-ease((age-.30f)/.42f);
    if (star>.05f) {
        const auto points=[&](float scale,float waist,Color c) {
            const auto spike=[&](Vec d,float back,float front) {
                const Vec n{-d.y,d.x};
                cv.polygon({p-d*back,p+n*waist,p+d*front,p-n*waist},c);
            };
            spike(axis,size*drawn(.78f,1.10f)*scale,size*drawn(1.34f,2.60f)*scale);
            spike(side,size*drawn(.86f,.62f)*scale,size*drawn(.86f,.62f)*scale);
            const Vec slant=unit(axis+side), other=unit(axis-side);
            spike(slant,size*drawn(.52f,.30f)*scale,size*drawn(.62f,.36f)*scale);
            spike(other,size*drawn(.52f,.30f)*scale,size*drawn(.62f,.36f)*scale);
        };
        points(star*1.08f+3/size,size*.27f*star+2,alpha(outline,170));
        points(star,size*.23f*star,hue);
        points(star*.72f,size*.15f*star,hot);
        cv.disk(p,size*.26f*star,size*.24f*star,hot);
    }
    if (age>.18f) {
        const float flight=ease((age-.18f)/.82f);
        for (int i=0;i<8;++i) {
            const float a=((i-3.5f)*.52f+(random(i,salt)-.5f)*.5f)*drawn(1,.34f);
            const Vec d{axis.x*std::cos(a)-axis.y*std::sin(a),axis.x*std::sin(a)+axis.y*std::cos(a)};
            const float reach=size*(.55f+(1.0f+.9f*random(i,salt+1))*flight), length=size*(.62f-.18f*random(i,salt+2))*(1-flight);
            cv.segment(p+d*reach,p+d*(reach+length),i%3==0 ? 4.f : 2.f,i%2 ? hue : hot);
        }
    }
}

void hits(const Canvas& cv, const Battle& battle, const Fighter& hero, bool finishing) {
    const auto age=[](const Fighter& body) { return 1-body.burst/Fighter::burstDuration; };
    const auto* attack=attackProfile(battle.player.action,battle.character);
    const Color hue=battle.player.charged ? teal : battle.character==Character::Wizard ? frostAccent
        : battle.character==Character::Sorceress ? flameAccent : Color{255,178,64,255};
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();++i) {
        const Enemy& enemy=battle.enemies[i];
        if (enemy.body.burst<=0 || finishing) continue;
        const Vec body=staged(battle,enemy).position, way=enemy.body.recoil;
        const float height=(enemy.type==EnemyType::Drake ? 1.1f : figureScale(enemyStyle(enemy.type)))*40;
        float size=(attack && attack->heavy ? 38.f : 27.f)*(enemy.body.health<=0 ? 1.25f : 1.f), keen=0;
        Vec at=body+Vec{-way.x*13,-height}, along=way;
        // The star shows how the blow went in: straight through, upward, at the legs or down from above.
        switch (enemy.body.blow) {
        case Blow::Reel: break;
        case Blow::Jolt: size*=.86f; keen=1; break;
        case Blow::Launch: along={way.x*.35f,-1.7f}; keen=.55f; break;
        case Blow::Trip: at.y=body.y-13; along={way.x,0}; keen=.35f; break;
        case Blow::Slam: at.y=body.y-height*.45f; along={0,1}; size*=1.1f; keen=.25f; break;
        }
        burst(cv,at,along,age(enemy.body),size,hue,static_cast<int>(enemy.body.health*7)+static_cast<int>(i)*131,keen);
    }
    if (hero.burst>0)
        burst(cv,hero.position+Vec{-hero.recoil.x*12,-42},hero.recoil,age(hero),32,threatColor(cv.accessible),static_cast<int>(hero.health*5));

    // Steel on steel: a bright clang on the shield, and a wide one for a parry.
    const float face=hero.facing.x<0 ? -1.f : 1.f;
    const Vec shield=hero.position+Vec{36*face,-46};
    const float parried=(2.5f-battle.riposte)/.26f;
    if (battle.riposte>0 && parried<1) {
        burst(cv,shield,{face,0},parried,44,teal,17);
        const float reach=ease(parried);
        cv.ring(shield,20+62*reach,(20+62*reach)*.86f,4*(1-parried)+2,alpha({214,255,244,255},static_cast<Uint8>(235*(1-parried))));
    } else if (hero.shieldImpact>0) burst(cv,shield,{face,0},(1-hero.shieldImpact)*.9f,20,amber,23);
}

// Stones torn out of the floor, on their way up and down again.
static void stones(const Canvas& cv, Vec from, float spread, float force, int count, float age, int salt, Color tone) {
    if (age<0) return;
    for (int i=0;i<count;++i) {
        const float a=random(i,salt)*2*pi, out=spread*(.25f+.75f*random(i,salt+1)), up=force*(.55f+.45f*random(i,salt+2));
        const float lift=up*age-460*age*age, r=2.5f+3.5f*random(i,salt+3);
        if (lift<-4) continue;
        const Vec p=from+Vec{std::cos(a)*out*(.4f+age*4.2f),std::sin(a)*out*.45f*(.4f+age*4.2f)-std::max(0.f,lift)};
        const float turn=age*(6+9*random(i,salt+4));
        const Vec d=Vec{std::cos(turn),std::sin(turn)}*r, n{-d.y*.8f,d.x*.8f};
        cv.polygon({p+d*1.5f,p+n*1.5f,p-d*1.5f,p-n*1.5f},outline);
        cv.polygon({p+d,p+n,p-d,p-n},blend(tone,outline,.36f));
        cv.polygon({p+d,p+n,p-d*.2f},blend(tone,cream,.35f));
    }
}

// Lines of air dragged up by a blow that goes that way.
static void updraft(const Canvas& cv, Vec floor, float spread, float height, int count, float age, int salt, Color tint) {
    for (int i=0;i<count;++i) {
        const float t=(age-.05f*random(i,salt))/(.16f+.12f*random(i,salt+1));
        if (t<=0 || t>=1) continue;
        const float x=(2*(i+.5f)/count-1)*spread, head=height*(.35f+.65f*random(i,salt+2))*ease(t*1.3f);
        const float length=height*.42f*std::sin(pi*t);
        cv.segment(floor+Vec{x,-head},floor+Vec{x,-std::max(0.f,head-length)},i%3 ? 2.f : 4.f,alpha(tint,static_cast<Uint8>(255*(1-t*t))));
    }
}

// What a blow from above leaves in the floor: cracks that run out to the edge of the blast, slabs heaved up
// around it and a wave ahead of them. A caster's glow with frost or fire.
void rift(const Canvas& cv, const Battle& battle, bool over) {
    constexpr float life=1.05f;
    const auto& broken=battle.rift;
    if (broken.age>=life) return;
    const float age=broken.age, r=broken.radius, progress=age/life;
    const bool frost=battle.character==Character::Wizard, fire=battle.character==Character::Sorceress;
    const Color dust=strikeDust(battle), rock=dustTone(battle);
    // Those at the back are drawn before the fighters, and those in front over them.
    const auto around=[&](int count,int salt,auto draw) {
        std::array<std::pair<float,int>,16> order;
        for (int i=0;i<count;++i) order[static_cast<std::size_t>(i)]={std::sin((i+.6f*random(i,salt))*2*pi/count),i};
        std::sort(order.begin(),order.begin()+count);
        for (int n=0;n<count;++n) {
            const auto [down,i]=order[static_cast<std::size_t>(n)];
            if ((down>.12f)==over) draw(i,Vec{std::cos((i+.6f*random(i,salt))*2*pi/count),down});
        }
    };
    const auto rim=[&] {
        around(14,911,[&](int i,Vec way) {
            const float out=r*(.62f+.34f*random(i,912))+26*ease(age/.4f);
            puff(cv,broken.position+way*out,6+4*random(i,913),(age-.02f*random(i,914))/(.34f+.22f*random(i,915)),dust);
        });
        const float height=ease((age+.03f)/.05f)*(1-ease((age-.52f)/.42f));
        if (height<=.05f) return;
        around(11,925,[&](int i,Vec way) {
            // Each slab stands on edge, leaning away from the blow, with one face in the light.
            const float half=6+5*random(i,926), tall=(13+13*random(i,927))*height;
            const Vec foot=broken.position+way*(r*(.60f+.34f*random(i,928))), top=foot+Vec{way.x*tall*.62f,-tall}, across{half,way.y*2};
            const Color stone=frost ? Color{150,206,250,255} : fire ? Color{92,50,48,255} : rock;
            cv.polygon({foot-across*1.2f+Vec{0,2},top-across*.62f+Vec{-1,-2},top+across*.44f+Vec{1,-2},foot+across*1.2f+Vec{0,2}},outline);
            cv.polygon({foot-across,top-across*.5f,top+across*.32f,foot+across},blend(stone,outline,.42f));
            cv.polygon({foot-across,top-across*.5f,top-across*.05f,foot+Vec{-way.x*2,1}},blend(stone,cream,.24f));
            if (fire) cv.segment(foot-across,foot+across,2,blend(fireCore,fireRed,progress*1.6f));
        });
    };
    if (over) {
        rim();
        if (!frost && !fire) stones(cv,broken.position,r*.8f,390,13,age,921,rock);
        return;
    }
    const float front=r*ease((age+.04f)/.05f), wave=age/.16f, line=std::max(2.f,cv.grid());
    const Color hot=frost ? Color{226,248,255,255} : fire ? fireCore : cream;
    // Fire cools in the cracks. Frost keeps its light.
    const Color seam=frost ? blend(frostAccent,cream,.25f) : fire ? blend(blend(fireCore,fireRed,progress*1.7f),Color{60,14,20,255},progress*1.5f-.4f) : outline;
    const std::array<Color,4> hues{hot,seam,alpha(frost ? Color{190,232,255,255} : fire ? Color{120,40,26,255} : dust,220),
        alpha(frost ? Color{60,104,168,255} : fire ? Color{24,8,14,255} : ink,frost ? 120 : 132)};
    cv.area(broken.position-Vec{r+3,r+3},broken.position+Vec{r+3,r+3},hues,[&](Vec p,int px,int py) {
        const Vec d=p-broken.position;
        const float q=length(d);
        if (q>front) return -1;
        const float grain=random(px,py);
        if (wave<1 && q>front-line*(3.4f-2.4f*wave)) return grain>wave*wave ? 0 : -1;
        // It closes again from the rim, a pixel at a time.
        if (grain*.45f+(1-q/r)*.55f<(progress-.42f)*1.75f) return -1;
        const float turn=std::atan2(d.y,d.x);
        for (int i=0;i<9;++i) {
            const float reach=r*(.66f+.34f*random(i,931));
            if (q>reach) continue;
            const float bend=(noise(q/7,static_cast<float>(i)*5,932)-.5f)*1.5f*std::min(1.f,14/std::max(q,1.f));
            const float off=std::remainder(turn-(i+.55f*random(i,933))*2*pi/9-bend,2*pi)*q, half=5.2f*(1-q/reach)+line*.6f;
            if (std::abs(off)<half) return 1;
            if (off>0 && off<half+line) return 2;
        }
        return q<r*(.48f+.3f*grain) ? 3 : -1;
    });
    rim();
}

// What a swing does to the floor under it: dust along a low sweep and around a whirl, air and stones
// dragged up by a rising blow, and a kick of dust where the hero pushes off.
void footwork(const Canvas& cv, const Battle& battle, const Fighter& hero, bool over) {
    const auto& player=battle.player;
    const auto* attack=castsSpells(battle.character) ? nullptr : attackProfile(player.action,battle.character);
    if (!attack || player.health<=0) return;
    const float start=swingStart(*attack), since=player.timer-start, side=player.facing.x<0 ? -1.f : 1.f;
    const Vec stood=hero.position-player.aim*swingTravel(*attack,player.timer), ahead{side,0};
    const Color dust=strikeDust(battle), air=blend(heroHue(playerStyle(battle.character)),cream,.45f);
    const auto kick=[&](Vec at,float drift,int count,float born,int salt) {
        if (over) for (int i=0;i<count;++i)
            puff(cv,at+Vec{(random(i,salt)-.5f)*18+drift*ease((player.timer-born)/.22f)*(.4f+.6f*random(i,salt+1)),3+4*random(i,salt+2)},
                 4+3*random(i,salt+3),(player.timer-born)/(.24f+.14f*random(i,salt+4)),dust);
    };
    switch (player.action) {
    case Action::Sweep:
    case Action::Whirl: {
        const bool whole=player.action==Action::Whirl;
        const int count=whole ? 15 : 9;
        const float round=whole ? 2*pi : 2.85f, radius=whole ? 92.f : 84.f, plane=whole ? .40f : .34f;
        const float span=(whole ? attack->activeEnd+.02f : attack->impact+.05f)-start;
        for (int i=0;i<count;++i) {
            const float u=(i+.5f)/count, a=2.95f-round*u;
            if ((std::sin(a)>0)!=over) continue;
            const float age=since-span*(.14f+.72f*u), out=radius+13*ease(age/.3f);
            puff(cv,hero.position+Vec{std::cos(a)*out*side,std::sin(a)*out*plane+3},4+3.5f*random(i,941),age/(.26f+.16f*random(i,942)),dust);
        }
        break;
    }
    case Action::Rise:
        if (!over) updraft(cv,stood+ahead*46,30,120,7,since-.03f,951,air);
        kick(stood-ahead*10,-22,3,start,953);
        break;
    case Action::Upheaval:
        if (!over) updraft(cv,stood+ahead*48,42,190,12,since-.02f,957,air);
        else stones(cv,stood+ahead*40,26,470,9,since-.05f,961,dust);
        kick(stood,-16,3,start,963);
        kick(stood,16,3,start,967);
        kick(hero.position,24,3,attack->follow,969);
        kick(hero.position,-24,3,attack->follow,971);
        break;
    case Action::Parting:
        kick(stood,26*side,5,attack->impact,973);
        kick(hero.position,-20*side,3,attack->follow,977);
        break;
    case Action::Thrust:
        kick(stood-ahead*14,-20*side,2,start,979);
        break;
    default:
        break;
    }
}

void markerSparks(const Canvas& cv, Vec floor, float time, Color tint, float spread, float height) {
    cv.glow(floor,spread*1.65f,spread*.62f,alpha(tint,135));
    for (int i=0;i<7;++i) {
        const float phase=time*(.68f+.28f*random(i,17))+i*.618f;
        const float life=phase-std::floor(phase);
        const float a=i*2.4f+life*1.6f;
        const Vec p=floor+Vec{spread*std::cos(a),spread*.26f*std::sin(a)-life*height};
        const float shine=std::sin(pi*life);
        const Color light=alpha(blend(tint,cream,life*.7f),static_cast<Uint8>(220*shine));
        cv.line(p+Vec{-2,4}*shine,p,light);
        cv.diamond(p,1.9f*shine,light);
    }
}

namespace {

// Every warning is built from the same parts, so one glance is enough: a dark edge to lift it off
// any floor, a hot rim where it is safe to stand outside, and a fill that grows until the blow lands.
enum Zone { Edge, Rim, Front, Swept, Hatch, Calm, ZoneCount };

std::array<Color,ZoneCount> zoneColors(Color hue, float charge, bool live, bool accessible) {
    const float heat=live ? 1.f : charge;
    return {alpha(ink,230),
            blend(hue,{255,250,224,255},live ? .85f : .14f+.62f*heat*heat*heat),
            alpha(blend(hue,{255,250,224,255},.55f),static_cast<Uint8>(170+70*heat)),
            alpha(hue,static_cast<Uint8>((live ? 170 : 74+66*heat)*(accessible ? 1.15f : 1.f))),
            alpha(hue,static_cast<Uint8>(accessible ? 84 : 62)),
            alpha(blend(hue,ink,.45f),static_cast<Uint8>(accessible ? 74 : 54))};
}

float across(Vec d, Vec axis) { return d.y*axis.x-d.x*axis.y; }
float along(Vec d, Vec axis) { return d.x*axis.x+d.y*axis.y; }
bool stripe(int value, int period, int width) { return ((value%period)+period)%period<width; }

// Arrowheads running down a lane, pointing the way the danger will travel.
bool chevron(float x, float y, float time, float speed, float period, float width) {
    const float phase=(x+std::abs(y)*.9f-time*speed)/period;
    return phase-std::floor(phase)<width;
}

} // namespace

void warningArc(const Canvas& cv, const Fighter& actor) {
    if (actor.action!=Action::Windup || actor.health<=0) return;
    const float half=std::acos(actor.warningCone), reach=actor.warningReach, charge=ease(actor.windup);
    const float line=std::max(cv.accessible ? 3.f : 2.f,cv.grid());
    const Color hue=threatColor(cv.accessible);
    const Vec origin=actor.position, room{reach+6,reach+6};
    const float sweep=16+(reach-16)*charge;
    const int scroll=static_cast<int>(actor.timer*26);
    cv.area(origin-room,origin+room,zoneColors(hue,charge,false,cv.accessible),[&](Vec p,int x,int y) {
        const Vec d=p-origin;
        const float r=length(d);
        if (r>reach+line || r<12) return -1;
        const float gap=(std::abs(std::atan2(across(d,actor.aim),along(d,actor.aim)))-half)*r;
        if (gap>line) return -1;
        if (gap>0 || r>reach) return static_cast<int>(Edge);
        if (r>reach-line*1.5f || gap>-line) return static_cast<int>(Rim);
        if (r<=sweep) return static_cast<int>(r>sweep-line*2 ? Front : Swept);
        return static_cast<int>(stripe(x+y+scroll,6,2) ? Hatch : Calm);
    });
}

void attackCrest(const Canvas& cv, Vec p, float progress) {
    p.y=std::max(108.f,p.y);
    const float charge=ease(progress);
    // The mark jumps as the wind-up starts and burns white just before the blow.
    const float pop=1+.5f*std::max(0.f,1-progress/.14f);
    const bool last=progress>.78f;
    const Color hue=threatColor(cv.accessible);
    const Color body=last ? Color{255,246,214,255} : blend(hue,fireGold,charge*.7f), mark=last ? Color{150,24,28,255} : cream;
    cv.diamond(p,17*pop,alpha(ink,235));
    cv.diamond(p,14*pop,body);
    cv.diamond(p,10.5f*pop,last ? cream : blend(hue,ink,.42f));
    cv.rect(p.x-2,p.y-7*pop,4,8*pop,mark);
    cv.rect(p.x-2,p.y+3*pop,4,4,mark);
}

// Beams share one lane: chevrons run down it while it charges and it floods with light when live.
static void beamLane(const Canvas& cv, const Surge& beam, Color hue) {
    const bool live=beam.age>=beam.warning();
    const float charge=ease(beam.age/beam.warning()), radius=beam.radius;
    const float line=std::max(cv.accessible ? 3.f : 2.f,cv.grid());
    const float fill=radius*(.10f+.90f*charge);
    Vec low=beam.position, high=beam.position;
    for (const Vec p : {beam.position+beam.aim*1100}) {
        low={std::min(low.x,p.x),std::min(low.y,p.y)};
        high={std::max(high.x,p.x),std::max(high.y,p.y)};
    }
    const Vec room{radius+6,radius+6};
    cv.area(low-room,high+room,zoneColors(hue,charge,live,cv.accessible),[&](Vec p,int,int) {
        const Vec d=p-beam.position;
        const float x=along(d,beam.aim), y=across(d,beam.aim), side=std::abs(y);
        if (x<0 || x>1100 || side>radius+line) return -1;
        if (side>radius) return static_cast<int>(Edge);
        if (side>radius-line*1.5f) return static_cast<int>(Rim);
        if (live) return static_cast<int>(side<radius*.3f ? Front : Swept);
        // The two banks close in from the rim, so the safe edge is never in doubt.
        if (side>radius-fill*.5f) return static_cast<int>(Swept);
        return static_cast<int>(chevron(x,y,beam.age,190,46,.26f) ? Front : chevron(x,y,beam.age,190,46,.5f) ? Hatch : Calm);
    });
}

void fireLane(const Canvas& cv, const Surge& fire) {
    beamLane(cv,fire,cv.accessible ? hazardColor(TerrainHazard::Fire,true) : Color{255,104,40,255});
    markerSparks(cv,fire.position+fire.aim*80,fire.age,fireGold,fire.radius*.7f,25);
}

void gazeLane(const Canvas& cv, const Surge& surge) {
    const Color jade=hazardColor(TerrainHazard::Gaze,cv.accessible);
    const Color gold=cv.accessible ? cream : Color{248,244,177,255};
    beamLane(cv,surge,jade);
    const bool live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning());
    const Vec side{-surge.aim.y,surge.aim.x};
    const auto at=[&](float x,float y) { return surge.position+surge.aim*x+side*y; };
    if (live) {
        const float fade=1-ease((surge.age-surge.warning())/Surge::afterglow);
        cv.segment(at(0,0),at(1100,0),surge.radius*.9f*fade,alpha(gold,static_cast<Uint8>(235*fade)));
    }
    // The eyelids open along the beam as the gaze charges.
    for (float x=84;x<1080;x+=128) {
        const float h=3+charge*13;
        cv.polygon({at(x-27,0),at(x-9,-h-2),at(x+9,-h-2),at(x+27,0),at(x+9,h+2),at(x-9,h+2)},ink);
        cv.polygon({at(x-23,0),at(x-8,-h),at(x+8,-h),at(x+23,0),at(x+8,h),at(x-8,h)},jade);
        cv.polygon({at(x-7,-h*.8f),at(x+7,-h*.8f),at(x+7,h*.8f),at(x-7,h*.8f)},gold);
        cv.segment(at(x,-h),at(x,h),4,ink);
    }
}

void currentLane(const Canvas& cv, const Surge& surge) {
    const bool live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning()), radius=surge.radius;
    const float line=std::max(cv.accessible ? 3.f : 2.f,cv.grid());
    const Color hue=cv.accessible ? hazardColor(TerrainHazard::Current,true) : Color{66,206,232,255};
    const Vec low=surge.vertical ? Vec{surge.position.x-radius,247} : Vec{106,surge.position.y-radius};
    const Vec high=surge.vertical ? Vec{surge.position.x+radius,444} : Vec{854,surge.position.y+radius};
    const Vec room{line+2,line+2};
    const float speed=live ? 520.f : 90+110*charge;
    cv.area(low-room,high+room,zoneColors(hue,charge,live,cv.accessible),[&](Vec p,int,int) {
        const float out=std::max({low.x-p.x,p.x-high.x,low.y-p.y,p.y-high.y});
        if (out>line) return -1;
        if (out>0) return static_cast<int>(Edge);
        if (out>-line*1.5f) return static_cast<int>(Rim);
        const float x=surge.vertical ? p.y-low.y : p.x-low.x;
        const float y=surge.vertical ? p.x-surge.position.x : p.y-surge.position.y;
        // Chop drifts over the crests so the lane reads as moving water, not as paint.
        const float bend=y+5*std::sin(x*.06f+surge.age*5);
        const float side=std::abs(y);
        if (!live && side>radius*(1-.5f*charge)) return static_cast<int>(Swept);
        const float reach=live ? .42f : .24f;
        return static_cast<int>(chevron(x,bend,surge.age,speed,44,reach) ? Front : chevron(x,bend,surge.age,speed,44,reach+.24f) ? Swept : live ? Swept : Calm);
    });
}

// Water stands up out of the floor in columns that fall back as they spread.
static void floodBurst(const Canvas& cv, Vec center, float r, float burst, Color hue) {
    const float height=std::sin(pi*std::min(1.f,burst*1.15f));
    for (int i=0;i<15;++i) {
        const float a=i*2*pi/15+random(i,811)*.3f, out=r*(.18f+.74f*random(i,812))*(.55f+.55f*burst);
        const Vec base=center+Vec{std::cos(a)*out,std::sin(a)*out*.8f};
        const float h=height*(34+46*random(i,813)), w=5+4*random(i,814);
        cv.polygon({base+Vec{-w,2},base+Vec{-w*.5f,-h*.7f},base+Vec{0,-h},base+Vec{w*.5f,-h*.7f},base+Vec{w,2}},alpha(blend(hue,ink,.15f),210));
        cv.polygon({base+Vec{-w*.5f,1},base+Vec{-w*.3f,-h*.66f},base+Vec{0,-h*.9f},base+Vec{w*.1f,1}},alpha({224,252,250,255},230));
        const float fly=20+34*burst;
        cv.rect(base.x+std::cos(a)*fly*.4f,base.y-h-6+20*burst,4,4,alpha(cream,static_cast<Uint8>(230*(1-burst))));
    }
}

// One ball of fire that rolls upward and is torn apart, cooling from its skin inward until only smoke is left.
void blast(const Canvas& cv, Vec center, float r, float burst) {
    const float grow=ease(burst*3.4f+.42f), climb=burst*(2-burst);
    const Vec heart=center+Vec{0,-r*(.24f+.46f*climb)}, size{r*(.52f+.52f*grow),r*(.48f+.40f*grow)};
    const std::array<Color,6> hues{cv.reduceFlashes ? fireCore : Color{255,250,224,255},fireCore,fireGold,fireRed,Color{150,38,34,255},Color{62,26,32,190}};
    constexpr std::array<float,6> burns{.86f,.66f,.42f,.20f,.06f,-.10f};
    cv.area(heart-size*1.3f,heart+size*1.3f,hues,[&](Vec p,int,int) {
        const Vec d=p-heart;
        // It is flat underneath, where the floor holds it back.
        const float q=length({d.x/size.x,d.y/size.y*(d.y>0 ? 1.35f : 1.f)});
        if (q>1.3f) return -1;
        const float curl=.62f*noise(d.x/(r*.30f)+9,(d.y+climb*r*.9f)/(r*.27f),871)+.38f*noise(d.x/(r*.13f)+5,(d.y+climb*r*1.7f)/(r*.12f),873);
        const float heat=1.36f-q*q*.62f-(1-curl)*(.34f+.72f*q)-1.12f*burst;
        for (std::size_t i=0;i<burns.size();++i) if (heat>burns[i]) return static_cast<int>(i);
        return -1;
    });
    for (int i=0;i<14;++i) {
        const float a=i*2*pi/14+random(i,841), speed=r*(1.1f+1.2f*random(i,842));
        const Vec way{std::cos(a),std::sin(a)*.7f}, p=center+way*(speed*ease(burst*1.5f+.1f))+Vec{0,-r*2.1f*burst*(1-burst)};
        const float g=cv.grid();
        cv.segment(p-way*(r*.30f*(1-burst)),p,i%3 ? g : g*2,alpha(burst<.4f ? fireCore : fireGold,static_cast<Uint8>(255*(1-burst))));
    }
}

void surgeRing(const Canvas& cv, const Surge& surge) {
    const bool cinders=surge.kind==TerrainHazard::Cinders, live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning());
    const float burst=std::clamp((surge.age-surge.warning())/Surge::afterglow,0.f,1.f);
    const float r=surge.radius, line=std::max(cv.accessible ? 3.f : 2.f,cv.grid());
    const Color hue=cv.accessible ? hazardColor(surge.kind,true) : cinders ? Color{255,122,40,255} : Color{74,190,240,255};
    const Vec center=surge.position, room{r+6,r+6};
    const float sweep=r*(.10f+.90f*charge);
    auto colors=zoneColors(hue,charge,live,cv.accessible);
    if (cinders) {
        // Scorched ground under the ring keeps it legible on a floor that already burns.
        colors[Calm]=alpha({22,8,12,255},168);
        colors[Hatch]=alpha({120,34,18,255},170);
    }
    if (live) for (auto& c : colors) c.a=static_cast<Uint8>(c.a*(1-burst*burst));
    const float spin=surge.age*(cinders ? .9f : 2.6f);
    cv.area(center-room,center+room,colors,[&](Vec p,int,int) {
        const Vec d=p-center;
        const float q=length(d);
        if (q>r+line) return -1;
        if (q>r) return static_cast<int>(Edge);
        const float turn=(std::atan2(d.y,d.x)+spin)/(2*pi)+2;
        // Notches in the rim turn faster the closer it comes.
        const float notch=turn*8-std::floor(turn*8);
        if (q>r-line*2) return static_cast<int>(q>r-line || notch<.5f+.5f*charge ? Rim : Hatch);
        if (q<=sweep) return static_cast<int>(q>sweep-line*1.6f ? Front : Swept);
        const float arm=turn*3+q/r*(cinders ? 0.f : 1.1f);
        return static_cast<int>(arm-std::floor(arm)<.22f ? Hatch : Calm);
    });
    if (live) {
        if (cinders) blast(cv,center,r,burst);
        else floodBurst(cv,center,r,burst,hue);
        return;
    }
    if (cinders) {
        // The cinder itself comes down on a slant and arrives with the last of the fill.
        const float height=1-charge;
        const Vec head=center+Vec{96,-330}*height;
        comet(cv,head,unit({96,-330}),30+82*height,13,surge.age);
        cv.diamond(head,11,{60,20,22,255});
        cv.diamond(head+Vec{-2,2},7,fireCore);
    } else {
        for (int i=0;i<6;++i) {
            const float life=surge.age*1.6f+random(i,821), up=life-std::floor(life);
            const Vec p=center+Vec{(random(i,822)-.5f)*r*1.3f,(random(i,823)-.5f)*r*1.1f-up*22*charge};
            cv.ring(p,2+3*up,2+3*up,2,alpha({214,250,255,255},static_cast<Uint8>(210*(1-up)*charge)));
        }
    }
}

// Where the Drake will land: open while it hunts for a spot, filling once it commits.
void diveRing(const Canvas& cv, const Fighter& drake) {
    const bool locked=drake.action==Action::Dive;
    const float r=DrakeDive::radius, line=std::max(cv.accessible ? 3.f : 2.f,cv.grid());
    const float charge=locked ? ease(drake.timer/DrakeDive::warning) : 0;
    // The ring follows in red and turns gold once the Drake has committed to a spot.
    const Color hue=locked ? hazardColor(TerrainHazard::Cinders,cv.accessible) : threatColor(cv.accessible);
    const Vec center=drake.position, room{r+6,r+6};
    const float sweep=locked ? r*(.12f+.88f*charge) : 0;
    cv.area(center-room,center+room,zoneColors(hue,locked ? charge : .2f,false,cv.accessible),[&](Vec p,int x,int y) {
        const Vec d=p-center;
        const float q=length(d);
        if (q>r+line) return -1;
        if (q>r) return static_cast<int>(Edge);
        const float turn=std::atan2(d.y,d.x)/(2*pi)+2+drake.timer*.35f, dash=turn*10-std::floor(turn*10);
        if (q>r-line*2) return static_cast<int>(locked || dash<.6f ? Rim : Hatch);
        if (q<=sweep) return static_cast<int>(q>sweep-line*1.6f ? Front : Swept);
        // A cross-hair marks the center until the dive is committed.
        if (!locked && std::min(std::abs(d.x),std::abs(d.y))<line && q>r*.24f && q<r*.62f) return static_cast<int>(Rim);
        return static_cast<int>(stripe(x+y,6,2) ? Hatch : Calm);
    });
}

// One lick of fire: red at the skin, gold inside and white at the root. It cools from the inside out.
void lick(const Canvas& cv, Vec base, float height, float width, float sway, float heat) {
    if (heat<=0 || height<3) return;
    const auto layer=[&](float k,Color c) {
        const float h=height*k, w=width*(.35f+.65f*k), drift=sway*k;
        const Vec root=base+Vec{0,2-(1-k)*3};
        cv.polygon({root+Vec{-w*.62f,0},root+Vec{-w,-h*.28f},root+Vec{drift*.35f-w*.52f,-h*.62f},root+Vec{drift,-h},
                    root+Vec{drift*.45f+w*.44f,-h*.56f},root+Vec{w*.96f,-h*.20f},root+Vec{w*.58f,0}},c);
    };
    layer(1.10f,alpha({74,18,26,255},150));
    layer(1,heat>.24f ? fireRed : Color{150,38,34,255});
    if (heat>.34f) layer(.70f,heat>.5f ? fireGold : Color{255,120,44,255});
    if (heat>.60f) layer(.42f,cv.reduceFlashes ? fireCore : Color{255,250,214,255});
}

// A shard of ice standing out of the floor, lit on one side.
static void crystal(const Canvas& cv, Vec base, float height, float width, float lean) {
    if (height<3) return;
    const Vec tip=base+Vec{lean,-height}, left=base+Vec{-width,0}, right=base+Vec{width,0}, low=base+Vec{0,width*.55f};
    const Vec shoulder=base+Vec{lean*.55f-width*.72f,-height*.52f}, back=base+Vec{lean*.5f+width*.8f,-height*.44f};
    cv.polygon({left+Vec{-2,1},shoulder+Vec{-2,-1},tip+Vec{0,-4},back+Vec{2,-1},right+Vec{2,1},low+Vec{0,2}},{18,42,78,235});
    cv.polygon({left,shoulder,tip,low},{226,248,255,255});
    cv.polygon({low,tip,back,right},{84,158,226,255});
    cv.polygon({base+Vec{-width*.25f,0},base+Vec{lean*.5f-width*.2f,-height*.5f},tip,low},{160,216,250,255});
}

// A forked bolt, drawn whole one layer at a time so its joints stay clean.
static void bolt(const Canvas& cv, Vec from, Vec to, float width, float wander, int salt, float strength) {
    if (strength<=.04f) return;
    constexpr int count=11;
    const Vec axis=unit(to-from), side{-axis.y,axis.x};
    std::array<Vec,count+1> path;
    for (int i=0;i<=count;++i) {
        const float t=static_cast<float>(i)/count, loose=i==0 || i==count ? 0.f : (random(i,salt)-.5f)*2*wander;
        path[static_cast<std::size_t>(i)]=interpolate(from,to,t)+side*loose;
    }
    const auto pass=[&](float w,Color c) {
        for (std::size_t i=0;i<count;++i) cv.segment(path[i],path[i+1],w*(1-.35f*static_cast<float>(i)/count),c);
        for (int fork=0;fork<3;++fork) {
            const std::size_t at=static_cast<std::size_t>(2+fork*3);
            const Vec branch=path[at]+axis*(16+16*random(fork,salt+3))+side*((fork%2 ? 1.f : -1.f)*(14+18*random(fork,salt+4)));
            cv.segment(path[at],branch,w*.5f,c);
        }
    };
    pass(width*strength+7,{20,38,96,200});
    pass(width*strength+2.5f,frostAccent);
    pass(std::max(cv.grid(),width*strength*.5f),cv.reduceFlashes ? Color{206,234,255,255} : Color{255,255,255,255});
}

void fireBreath(const Canvas& cv, const Surge& fire, Vec mouth) {
    const Vec side{-fire.aim.y,fire.aim.x};
    if (fire.age<fire.warning()) {
        // Embers are drawn in to a coal that swells between the jaws.
        const float charge=ease(fire.age/fire.warning());
        for (int i=0;i<10;++i) {
            const float life=fire.age*(1.1f+random(i,406))+random(i,410), in=1-(life-std::floor(life));
            const float a=random(i,422)*2*pi;
            const Vec spark=mouth+Vec{std::cos(a),std::sin(a)}*(10+42*in*charge);
            cv.rect(spark.x,spark.y,cv.grid()*(in<.5f ? 1.f : 2.f),cv.grid(),alpha(in<.4f ? fireCore : fireGold,static_cast<Uint8>(255*charge)));
        }
        const float beat=cv.reduceFlashes ? 1.f : 1+.12f*std::sin(fire.age*46);
        cv.disk(mouth,(8+15*charge)*beat,(7+12*charge)*beat,alpha(fireRed,static_cast<Uint8>(90+80*charge)));
        cv.disk(mouth,(5+9*charge)*beat,(4+8*charge)*beat,fireGold);
        cv.disk(mouth,(2+5*charge)*beat,(2+4*charge)*beat,Color{255,250,214,255});
        return;
    }
    const float time=fire.age-fire.warning();
    const float fade=1-ease((time-.17f)/(Surge::afterglow-.17f));
    if (fade<=0) return;
    constexpr float reach=1100;
    const float lead=along(mouth-fire.position,fire.aim), hang=across(mouth-fire.position,fire.aim);
    // The front is already out when it burns, because the world holds still at that moment.
    const float front=reach*ease((time+.05f)/.06f);
    // The jet leaves the jaws in the air and bends into the lane marked on the ground.
    const auto spine=[&](float x) { return hang*(1-ease(x/182))+std::sin(x*.029f-time*21)*5*ease(x/145)*fade; };
    const auto body=[&](float x) { return (7+fire.radius*.94f*ease(x/130))*(.45f+.55f*fade); };
    const std::array<Color,6> hues{cv.reduceFlashes ? fireCore : Color{255,250,214,255},fireCore,fireGold,fireRed,Color{168,34,34,255},Color{74,18,26,170}};
    constexpr std::array<float,6> burns{.90f,.72f,.44f,.17f,.04f,-.05f};
    const Vec far=fire.position+fire.aim*(lead+front), room{fire.radius*1.7f,fire.radius*1.7f};
    const Vec low=Vec{std::min(mouth.x,far.x),std::min(mouth.y,far.y)}-room, high=Vec{std::max(mouth.x,far.x),std::max(mouth.y,far.y)}+room;
    cv.area(low,high,hues,[&](Vec p,int,int) {
        const Vec d=p-fire.position;
        const float x=along(d,fire.aim)-lead;
        if (x<0 || x>front) return -1;
        // Flames reach further up than down.
        const float y=across(d,fire.aim)-spine(x), up=-y*side.y, wide=body(x)*(up>0 ? 1.22f : 1.f), r=std::abs(y)/wide;
        if (r>1.3f) return -1;
        // Gusts race down the jet and its edge lags behind its spine, so they tear it into tongues.
        const float flow=x+std::abs(y)*1.6f-time*900;
        const float gust=.62f*noise(flow/50,y/12,431)+.38f*noise(flow/20,y/6-time*8,433);
        const float heat=1.17f-r*r*.86f-(1-gust)*(.26f+.80f*r)-(1-fade)*.55f*(1-gust)-.5f*ease((x-front+70)/70);
        for (std::size_t i=0;i<burns.size();++i) if (heat>burns[i]) return static_cast<int>(i);
        return -1;
    });
    for (int i=0;i<34;i++) {
        const float x=8+std::fmod(random(i,530)*reach+time*(620+random(i,531)*730),reach);
        if (x>front) continue;
        const Vec base=fire.position+fire.aim*(lead+x)+side*(spine(x)+(random(i,532)-.5f)*body(x)*1.5f);
        const float rise=14+46*random(i,521)*ease(time/.22f+.35f);
        cv.rect(base.x,base.y-rise,cv.grid()*(i%3 ? 1.f : 2.f),cv.grid(),alpha(i%2 ? fireCore : fireGold,static_cast<Uint8>(255*fade)));
    }
}

// Spells mark the exact floor they strike. What stands up out of it is drawn over the fighters.
void spell(const Canvas& cv, const Battle& battle, bool airborne) {
    if (!castsSpells(battle.character)) return;
    const auto& player=battle.player;
    const auto* attack=attackProfile(player.action,battle.character);
    constexpr float linger=.20f;
    if (!attack || player.timer>=attack->activeEnd+linger) return;
    const Vec origin=player.position, dir=player.aim, side{-dir.y,dir.x};
    const bool released=player.timer>=attack->impact, strong=attack->heavy, linked=player.action==Action::Crosscut || player.action==Action::Finisher;
    const float since=player.timer-attack->impact, life=since/(attack->activeEnd+linger-attack->impact);
    const float charge=ease(player.timer/attack->impact), reach=attack->reach;
    // The front is already out when it connects, because the world holds still at that moment.
    const float front=reach*ease((since+.04f)/.05f);
    const float line=std::max(2.f,cv.grid());

    if (battle.character==Character::Wizard) {
        const float lane=attack->laneWidth;
        const Vec end=origin+dir*reach;
        if (!airborne) {
            const Vec low{std::min(origin.x,end.x),std::min(origin.y,end.y)}, high{std::max(origin.x,end.x),std::max(origin.y,end.y)};
            const std::array<Color,4> hues{Color{232,250,255,255},alpha(frostAccent,static_cast<Uint8>(released ? 205*(1-life) : 60+60*charge)),
                alpha({66,122,214,255},static_cast<Uint8>(released ? 175*(1-life) : 40)),alpha({16,30,70,255},static_cast<Uint8>(released ? 120*(1-life) : 40*charge))};
            cv.area(low-Vec{lane+3,lane+3},high+Vec{lane+3,lane+3},hues,[&](Vec p,int px,int py) {
                const Vec d=p-origin;
                const float x=along(d,dir), y=std::abs(across(d,dir));
                if (x<14 || x>reach || y>lane) return -1;
                if (!released) {
                    if (y>lane-line) return stripe(static_cast<int>(x/line),6,3) ? 1 : -1;
                    return x<reach*charge && stripe(px+py,8,1) ? 2 : -1;
                }
                if (x>front) return -1;
                // Rime creeps in from the banks and melts from the middle.
                const float thaw=random(px/2,py/2)*.55f+(1-y/lane)*.45f;
                if (thaw<life*1.25f-.12f) return -1;
                if (life<.35f && x>front-9) return 0;
                if (y>lane-line) return 1;
                return random(px,py/2+3)+y/lane*.5f>.92f ? 1 : random(px/3,py)>.45f ? 2 : 3;
            });
            return;
        }
        if (!released) return;
        const float face=player.facing.x<0 ? -1.f : 1.f;
        const Vec staff=player.position+Vec{40*face,-58};
        const float punch=1-ease(since/(strong ? .20f : .11f));
        if (!strong) {
            const int count=player.action==Action::Crosscut ? 15 : 10;
            std::array<std::pair<Vec,int>,15> shards;
            for (int i=0;i<count;++i) {
                const float x=34+(reach-40)*(i+.5f)/count, y=(random(i,641)-.5f)*lane*1.5f;
                shards[static_cast<std::size_t>(i)]={origin+dir*x+side*y,i};
            }
            std::sort(shards.begin(),shards.begin()+count,[](const auto& a,const auto& b) { return a.first.y<b.first.y; });
            for (int n=0;n<count;++n) {
                const auto& [base,i]=shards[static_cast<std::size_t>(n)];
                const float born=since+.035f-.05f*length(base-origin)/reach, up=ease(born/.045f)*(1-ease((born-.13f)/.12f));
                crystal(cv,base,(18+24*random(i,642))*up*(linked ? 1.2f : 1.f),4.5f+3*random(i,643),dir.x*(8+9*random(i,644)));
            }
            thrust(cv,staff,end+Vec{0,-30},frostAccent,punch);
        } else {
            const int beat=cv.reduceFlashes ? 0 : static_cast<int>(since*36);
            const Vec target=end+Vec{0,-24};
            bolt(cv,staff,target,linked ? 11.f : 9.f,lane*.62f,701+beat*13,punch);
            bolt(cv,staff,target+side*(lane*.6f),4,lane*.8f,731+beat*17,punch);
            if (linked) for (int i=0;i<3;++i) {
                // Thunder answers from the sky along the whole lane.
                const Vec foot=origin+dir*(reach*(.36f+.32f*i));
                bolt(cv,foot+Vec{(random(i+beat,751)-.5f)*90,-340},foot,9,20,761+i*31+beat*7,punch);
                cv.disk(foot,31*punch,13*punch,{20,38,96,255});
                cv.disk(foot,27*punch,11*punch,frostAccent);
                cv.disk(foot,17*punch,6*punch,cv.reduceFlashes ? Color{206,234,255,255} : Color{255,255,255,255});
            }
            for (int i=0;i<14;++i) {
                const float a=random(i,771)*2*pi, out=(12+70*random(i,772))*ease(life*1.4f);
                const Vec p=target+Vec{std::cos(a)*out,std::sin(a)*out*.7f};
                cv.segment(p,p+Vec{std::cos(a),std::sin(a)*.7f}*(12*(1-life)),i%3 ? 2.f : 4.f,i%2 ? frostAccent : Color{236,250,255,255});
            }
        }
        return;
    }

    const float half=attack->heavy ? pi : std::acos(attack->cone);
    const float cooling=1.5f*ease((since-.05f)/(attack->activeEnd-attack->impact+linger-.06f));
    if (!airborne) {
        // A wave of fire runs out to the rim and leaves the floor behind it scorched.
        const float wave=reach*(strong ? .36f : .62f);
        const std::array<Color,4> hues{Color{255,244,200,255},alpha(fireGold,released ? 240 : static_cast<Uint8>(70+90*charge)),
            alpha(fireRed,released ? 225 : static_cast<Uint8>(40+50*charge)),alpha({34,10,16,255},static_cast<Uint8>(released ? 176*(1-life*life) : 60*charge))};
        cv.area(origin-Vec{reach+2,reach+2},origin+Vec{reach+2,reach+2},hues,[&](Vec p,int px,int py) {
            const Vec d=p-origin;
            const float q=length(d);
            if (q>reach || q<10) return -1;
            const float turn=std::abs(std::atan2(across(d,dir),along(d,dir)));
            if (turn>half) return -1;
            const bool rim=q>reach-line || (half<pi && (half-turn)*q<line);
            if (!released) return rim ? (stripe(static_cast<int>((turn*q+q)/line),6,3) ? 1 : -1) : q<reach*charge && stripe(px-py,8,1) ? 2 : 3;
            if (q>front) return -1;
            const float grain=random(px/2,py/2), heat=1-(front-q)/wave-cooling+(grain-.5f)*.62f;
            if (heat<=.06f) return grain>.95f-.10f*(1-life) ? 2 : grain>life*.8f-.1f ? 3 : -1;
            return heat>.88f ? 0 : heat>.52f ? 1 : 2;
        });
        return;
    }
    if (!released) return;
    const int count=strong ? 30 : 15;
    std::array<std::pair<Vec,int>,30> fires;
    for (int i=0;i<count;++i) {
        const float golden=i*.618034f, spread=golden-std::floor(golden);
        const float q=reach*(strong ? .66f+.30f*random(i,650) : .34f+.62f*std::sqrt((i+.5f)/count)), a=half*(strong ? (2*i+1.f)/count-1 : 2*spread-1);
        fires[static_cast<std::size_t>(i)]={origin+(dir*std::cos(a)+side*std::sin(a))*q,i};
    }
    std::sort(fires.begin(),fires.begin()+count,[](const auto& a,const auto& b) { return a.first.y<b.first.y; });
    for (int n=0;n<count;++n) {
        const auto& [base,i]=fires[static_cast<std::size_t>(n)];
        const float out=length(base-origin)/reach, born=since+.035f-.05f*out;
        if (born<0) continue;
        const float up=ease(born/.04f)*(1-ease((born-.09f-.07f*out)/(.09f+.07f*random(i,651))));
        const float dance=std::sin(player.timer*(27+22*random(i,655))+i*2.1f);
        const Vec away=unit(base-origin);
        const float tall=(13+31*random(i,652)*random(i,656)+(i%4==0 ? 14.f : 0.f))*up*(strong ? 1.2f : 1.f), wide=7+7*random(i,653);
        // Every other flame splits in two, so no two of them share an outline.
        if (i%2) lick(cv,base+Vec{(i%4==1 ? 1.f : -1.f)*wide*.8f,1},tall*.62f,wide*.62f,away.x*4-7*dance,up);
        lick(cv,base,tall,wide,away.x*7+8*dance,1.15f*up+.1f*dance);
        const float fly=born*(150+90*random(i,654));
        if (i%2==0) cv.rect(base.x+away.x*fly*.4f,base.y-20-fly,cv.grid()*(i%4 ? 1.f : 2.f),cv.grid(),alpha(i%4 ? fireGold : fireCore,static_cast<Uint8>(255*(1-std::min(1.f,life)))));
    }
}

} // namespace tideward::drawing
