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

void debris(const Canvas& cv, const Battle& battle, bool gore, bool subdued, bool flying) {
    const int region=sites[battle.node].region;
    constexpr std::array<Color,4> dustTones{{{128,158,168,255},{196,148,110,255},{112,150,162,255},{214,206,178,255}}};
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
        case Debris::Dust: {
            // Puffs swell, then break up from the underside.
            const float progress=part.age/part.lifetime, thin=std::floor((1-progress)*4)/4;
            const float radius=r*(.9f+1.25f*progress);
            const Color tone=dustTones[static_cast<std::size_t>(region)];
            const Vec rise=p+Vec{0,-6*progress};
            cv.disk(rise,radius,radius*.62f,alpha(blend(tone,outline,.52f),static_cast<Uint8>(172*thin)));
            cv.disk(rise+Vec{-radius*.16f,-radius*.20f},radius*.70f,radius*.42f,alpha(blend(tone,outline,.18f),static_cast<Uint8>(150*thin)));
            if (progress<.55f) cv.disk(rise+Vec{-radius*.28f,-radius*.36f},radius*.34f,radius*.18f,alpha(blend(tone,cream,.5f),static_cast<Uint8>(190*thin)));
            break;
        }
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

// A blow that lands bursts: a hard white star, then shards thrown on along the blow.
static void burst(const Canvas& cv, Vec p, Vec along, float age, float size, Color hue, int salt) {
    if (age<0 || age>=1) return;
    const Vec axis=unit({along.x,along.y*.6f}), side{-axis.y,axis.x};
    const Color hot=cv.reduceFlashes ? blend(hue,cream,.6f) : Color{255,253,240,255};
    const float star=age<.30f ? .82f+.6f*age : 1-ease((age-.30f)/.42f);
    if (star>.05f) {
        const auto points=[&](float scale,float waist,Color c) {
            const auto spike=[&](Vec d,float back,float front) {
                const Vec n{-d.y,d.x};
                cv.polygon({p-d*back,p+n*waist,p+d*front,p-n*waist},c);
            };
            spike(axis,size*.78f*scale,size*1.34f*scale);
            spike(side,size*.86f*scale,size*.86f*scale);
            const Vec slant=unit(axis+side), other=unit(axis-side);
            spike(slant,size*.52f*scale,size*.62f*scale);
            spike(other,size*.52f*scale,size*.62f*scale);
        };
        points(star*1.08f+3/size,size*.27f*star+2,alpha(outline,170));
        points(star,size*.23f*star,hue);
        points(star*.72f,size*.15f*star,hot);
        cv.disk(p,size*.26f*star,size*.24f*star,hot);
    }
    if (age>.18f) {
        const float flight=ease((age-.18f)/.82f);
        for (int i=0;i<8;++i) {
            const float a=(i-3.5f)*.52f+(random(i,salt)-.5f)*.5f;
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
        const float size=(attack && attack->heavy ? 38.f : 27.f)*(enemy.body.health<=0 ? 1.25f : 1.f);
        const Vec body=staged(battle,enemy).position;
        const float height=(enemy.type==EnemyType::Drake ? 1.1f : figureScale(enemyStyle(enemy.type)))*40;
        burst(cv,body+Vec{-enemy.body.recoil.x*13,-height},enemy.body.recoil,age(enemy.body),size,hue,
              static_cast<int>(enemy.body.health*7)+static_cast<int>(i)*131);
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

// White heat, then flame, then smoke, each ring breaking up as it cools.
static void blast(const Canvas& cv, Vec center, float r, float burst) {
    const std::array<Color,4> hues{Color{255,250,224,255},fireCore,fireGold,fireRed};
    const float grow=std::min(1.f,burst*3.2f);
    for (int i=0;i<16;++i) {
        const float a=i*2*pi/16+random(i,831)*.4f, out=r*(.25f+.62f*random(i,832))*(.4f+.6f*grow);
        const float size=(11+13*random(i,833))*(1-burst*.72f)*(.5f+.5f*grow);
        const Vec p=center+Vec{std::cos(a)*out,std::sin(a)*out*.8f-34*burst*random(i,834)-6};
        const int cool=std::min(3,static_cast<int>(burst*4.6f+random(i,835)*1.1f));
        const auto fade=static_cast<Uint8>(245*(1-ease((burst-.45f)/.55f)));
        cv.disk(p,size+3,size*.86f+3,alpha({72,26,26,255},static_cast<Uint8>(fade*.7f)));
        cv.disk(p,size,size*.86f,alpha(hues[static_cast<std::size_t>(cool)],fade));
        cv.disk(p+Vec{0,size*.22f},size*.5f,size*.42f,alpha(hues[static_cast<std::size_t>(std::max(0,cool-1))],fade));
    }
    for (int i=0;i<12;++i) {
        const float a=i*2*pi/12+random(i,841), speed=r*(1.1f+1.1f*random(i,842));
        const Vec p=center+Vec{std::cos(a)*speed*burst,std::sin(a)*speed*burst*.7f-90*burst*(1-burst)};
        cv.rect(p.x,p.y,4,4,alpha(burst<.4f ? fireCore : fireGold,static_cast<Uint8>(255*(1-burst))));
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
        for (int i=9;i>0;--i) {
            const float t=i/9.f, size=11*(1-t)+3;
            const Vec p=head+Vec{30,-103}*(t*(.25f+.75f*height));
            cv.disk(p,size,size,alpha(t<.34f ? fireCore : t<.67f ? fireGold : fireRed,static_cast<Uint8>(235*(1-t)+20)));
        }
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
