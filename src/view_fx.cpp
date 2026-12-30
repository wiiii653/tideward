#include "view_draw.hpp"

namespace tideward::drawing {

void stains(const Canvas& cv, const Battle& battle) {
    for (const auto& stain : battle.stains) {
        const Vec p=stain.position;
        const float r=stain.size;
        cv.disk(p,r,r*.44f,alpha(bloodDark,205));
        cv.disk(p+Vec{1,-1},r*.77f,r*.28f,alpha(blood,124));
        for (int i=0;i<5 && r>7;i++) {
            const float u=random(i,static_cast<int>(stain.pattern & 0x7fffffffu));
            const Vec fleck=p+Vec{(u-.5f)*r*3, (random(i+7,static_cast<int>(stain.pattern & 0xffffu))-.5f)*r};
            cv.disk(fleck,1+u*3,1+u,alpha(bloodDark,185));
        }
    }
}

void debris(const Canvas& cv, const Battle& battle, bool gore, bool subdued) {
    // Draw the newest impact feedback first when the particle budget is full.
    int remaining=subdued ? 24 : 64;
    for (auto it=battle.particles.rbegin();it!=battle.particles.rend() && remaining>0;++it) {
        const auto& part=*it;
        if (subdued && (part.kind==Debris::Dust || part.kind==Debris::Brine || part.kind==Debris::Blood)) continue;
        if (!gore && (part.kind==Debris::Head || part.kind==Debris::Gore || part.kind==Debris::Blood)) continue;
        --remaining;
        const Vec ground=part.position;
        const Vec p=ground+Vec{0,-std::max(0.f,part.lift)};
        const float r=part.size;
        const float fade=std::min(1.f,(part.lifetime-part.age)*4);
        const Vec twist{std::cos(part.age*part.spin),std::sin(part.age*part.spin)};
        const Vec cross{-twist.y,twist.x};
        switch (part.kind) {
        case Debris::Head:
            cv.disk(ground,8,3,alpha(outline,145));
            cv.polygon({p+twist*r,p+cross*r,p-twist*r,p-cross*r},alpha(bloodDark,static_cast<Uint8>(255*fade)));
            cv.disk(p+twist*2,r*.76f,r*.65f,bone);
            cv.segment(p-cross*2,p+twist*5-cross*2,2,outline);
            cv.line(p-twist*4,p+cross*6,blood);
            break;
        case Debris::Gore:
            cv.polygon({p+twist*r,p+cross*r*.72f,p-twist*r*.66f,p-cross*r*.62f},bloodDark);
            cv.segment(p-twist*r*.42f,p+twist*r*.62f,2,blood);
            break;
        case Debris::Blood: {
            const Vec trail=unit(part.velocity+Vec{0,-part.rise*.62f});
            cv.segment(p-trail*r*2.7f,p,r,alpha(blood,static_cast<Uint8>(255*fade)));
            cv.rect(p.x-1,p.y-1,2,2,{230,60,74,255});
            break;
        }
        case Debris::Spark:
            cv.segment(p,p-unit(part.velocity)*r*3.5f,1.8f,alpha(amber,static_cast<Uint8>(235*fade)));
            cv.rect(p.x-1,p.y-1,2,2,alpha(cream,static_cast<Uint8>(255*fade)));
            break;
        case Debris::Brine:
            cv.diamond(p,r,alpha(teal,static_cast<Uint8>(180*fade)));
            break;
        case Debris::Shell:
            cv.polygon({p+twist*r,p+cross*r,p-twist*r},alpha(Color{215,192,137,255},static_cast<Uint8>(232*fade)));
            break;
        case Debris::Dust: {
            const float progress=part.age/part.lifetime;
            const float radius=r*(.70f+.95f*progress);
            const Color tint=sites[battle.node].region==1 ? amber : muted;
            cv.disk(p,radius,radius*.48f,alpha(tint,static_cast<Uint8>(99*(1-progress))));
            cv.disk(p+Vec{radius*.42f,-radius*.21f},radius*.57f,radius*.37f,
                    alpha(cream,static_cast<Uint8>(51*(1-progress))));
            break;
        }
        }
    }
}

void slash(const Canvas& cv, const Fighter& fighter, bool player) {
    const auto* attack=attackProfile(fighter.action);
    const bool heavy=attack && attack->heavy;
    const bool enemyStrike=fighter.action==Action::Strike;
    if (!attack && !enemyStrike) return;
    const float since=fighter.timer-(attack ? attack->impact : .014f);
    if (since<0 || since>.15f) return;
    const float length=(attack ? attack->reach-9.f : 82.f)+(fighter.charged ? 9.f : 0.f);
    const float angle=static_cast<float>(std::atan2(static_cast<double>(fighter.aim.y),fighter.aim.x));
    const auto at=[&](float a,float r) {
        return fighter.position+Vec{std::cos(a)*r,-32+std::sin(a)*r*.57f};
    };
    const float active=attack ? attack->activeEnd-attack->impact : .032f;
    const float fade=1-ease((since-active)/(.15f-active));
    const Color hue=fighter.charged ? teal : fighter.action==Action::Finisher ? amber : player ? cream : coral;
    const Vec tip=at(angle,length);
    cv.glow(tip,heavy ? 26 : 17,14,alpha(hue,static_cast<Uint8>(125*fade)));
    for (int i=0;i<6;++i) {
        const float a=angle+(random(i,611)-.5f)*2.8f;
        const Vec drift{std::cos(a),std::sin(a)-.45f};
        const Vec spark=tip+drift*(since*(75+85*random(i,614)));
        cv.segment(spark-drift*4,spark,1.5f,alpha(hue,static_cast<Uint8>(220*fade)));
    }
    if (fighter.action==Action::Lunge) {
        const Vec side{-std::sin(angle),std::cos(angle)*.57f};
        const float spread=10*fade;
        const Vec origin=at(angle,18);
        cv.polygon({origin+side*spread,tip,origin-side*spread},alpha(hue,static_cast<Uint8>(125*fade)));
        cv.segment(origin,tip,2,alpha(hue,static_cast<Uint8>(236*fade)));
        cv.segment(interpolate(origin,tip,.54f),tip,1,alpha(cream,static_cast<Uint8>(237*fade)));
        return;
    }
    const bool wide=fighter.action==Action::Crosscut || fighter.action==Action::Finisher;
    const float step=wide ? .18f : .133f;
    for (int i=0;i<14;i++) {
        const float a=angle-step*7+i*step;
        const float r=length-9.f*std::abs(i-7)/7;
        const float thickness=(heavy ? 16.f : 10.f)*std::sin((i+1)*pi/15)*fade;
        const auto edge=alpha(hue,static_cast<Uint8>(218*fade));
        if (heavy) {
            const float echoRadius=r-thickness-6.f;
            cv.line(at(a-.12f,echoRadius),at(a+step-.12f,echoRadius),
                    alpha(hue,static_cast<Uint8>(94*fade*std::sin((i+1)*pi/15))));
        }
        cv.polygon({at(a,r-thickness),at(a,r),at(a+step,r),at(a+step,r-thickness*.85f)},
                   alpha(hue,static_cast<Uint8>(83*fade)));
        cv.polygon({at(a,r-thickness*.46f),at(a,r),at(a+step,r),at(a+step,r-thickness*.40f)},
                   alpha(hue,static_cast<Uint8>(77*fade)));
        cv.segment(at(a,r),at(a+step,r),2.f,edge);
        const float shine=std::max(0.f,1-std::abs(i-(4+since*34))/4);
        cv.line(at(a,r-1),at(a+step,r-1),alpha(cream,static_cast<Uint8>(184*fade*shine)));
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

void fireReflection(const Canvas& cv, const Surge& surge) {
    const float elapsed=surge.age-surge.warning();
    if (elapsed<0 || (surge.kind!=TerrainHazard::Fire && surge.kind!=TerrainHazard::Cinders)) return;
    const float glow=1-ease(elapsed/Surge::afterglow);
    const auto warm=[&](float strength) { return alpha(fireGold,static_cast<Uint8>(strength*glow)); };
    if (surge.kind==TerrainHazard::Cinders) {
        const float reach=surge.radius*1.35f;
        const auto rim=[&](int i) {
            const float a=i*2*pi/32;
            return surge.position+Vec{std::cos(a),std::sin(a)}*reach;
        };
        for (int i=0;i<32;++i)
            cv.facet(surge.position,rim(i),rim(i+1),warm(92),warm(0),warm(0));
        return;
    }

    const Vec side{-surge.aim.y,surge.aim.x};
    const auto at=[&](float along,float across) { return surge.position+surge.aim*along+side*across; };
    const float spread=surge.radius+35.f;
    for (float distance=0;distance<1100;distance+=44) {
        const float next=distance+44;
        const auto shine=[&](float x) {
            const float shimmer=.85f+.15f*std::sin(x*.057f-elapsed*29);
            return warm(141*shimmer*ease((x+22)/95));
        };
        const auto front=shine(distance), back=shine(next);
        for (float edge : {-spread,spread}) {
            cv.facet(at(distance,0),at(next,0),at(next,edge),front,back,warm(0));
            cv.facet(at(distance,0),at(next,edge),at(distance,edge),front,warm(0),warm(0));
        }
    }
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
    const Color hue=threatColor(cv.accessible);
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

void fireBreath(const Canvas& cv, const Surge& fire, Vec mouth) {
    const Vec side{-fire.aim.y,fire.aim.x};
    if (fire.age<fire.warning()) {
        const float charge=ease(fire.age/fire.warning());
        cv.disk(mouth,9+charge*15,7+charge*11,alpha(fireRed,static_cast<Uint8>(126*charge)));
        cv.disk(mouth,4+charge*6,3+charge*4,alpha(fireGold,static_cast<Uint8>(225*charge)));
        for (int i=0;i<8;i++) {
            const float t=std::fmod(fire.age*(1+random(i,406))+random(i,410),1.f);
            const Vec spark=mouth+fire.aim*(10+22*t)+side*((random(i,422)-.5f)*13*t)+Vec{0,-12*t};
            cv.diamond(spark,1.4f+charge*1.6f,alpha(fireGold,static_cast<Uint8>(220*charge*(1-t))));
        }
        return;
    }
    const float time=fire.age-fire.warning();
    const float fade=1-ease((time-.17f)/(Surge::afterglow-.17f));
    const Vec fromGround=mouth-fire.position;
    const float lead=fromGround.x*fire.aim.x+fromGround.y*fire.aim.y;
    const Vec lift=fromGround-fire.aim*lead;
    const auto at=[&](float x,float y) {
        // The airborne jet bends into the lane marked on the ground.
        const float curl=std::sin(x*.029f-time*21)*5*ease(x/145)*fade;
        return fire.position+fire.aim*(lead+x)+side*(y+curl)+lift*(1-ease(x/182));
    };
    const auto plume=[&](float x) {
        const float swell=.85f+.15f*std::sin(x*.057f-time*29);
        return (5+fire.radius*.70f*ease(x/130)*swell)*(.55f+.45f*fade);
    };
    constexpr float step=20;
    for (float x=0;x<1100;x+=step) {
        const float a=plume(x), b=plume(x+step);
        cv.polygon({at(x,-a),at(x+step,-b),at(x+step,b),at(x,a)},alpha(fireRed,static_cast<Uint8>(189*fade)));
        cv.polygon({at(x,-a*.45f),at(x+step,-b*.45f),at(x+step,b*.45f),at(x,a*.45f)},
                   alpha(fireGold,static_cast<Uint8>(240*fade)));
        cv.polygon({at(x,-a*.26f),at(x+step*.45f,-b*.25f),at(x+step*1.8f,0),at(x+step*.26f,a*.24f)},
                   alpha(fireCore,static_cast<Uint8>(223*fade)));
    }
    for (int i=0;i<72;i++) {
        const float x=8+std::fmod(random(i,530)*1100+time*(620+random(i,531)*730),1100.f);
        const float y=(random(i,544)-.5f)*plume(x)*2.65f;
        const float length=14+random(i,550)*40;
        const Vec base=at(x,y);
        const Vec tip=at(x+length,y*.68f)+Vec{0,-random(i,551)*12};
        cv.polygon({base-side*4,base+side*5,tip},alpha(i%3==0 ? fireCore : fireGold,static_cast<Uint8>(222*fade)));
        if (i%2==0) cv.diamond(tip+Vec{0,-8*random(i,521)},1.4f+random(i,522)*2.5f,alpha(amber,static_cast<Uint8>(214*fade)));
    }
}

void spell(const Canvas& cv, const Battle& battle) {
    if (!castsSpells(battle.character)) return;
    const auto& player=battle.player;
    const auto* attack=attackProfile(player.action,battle.character);
    if (!attack || player.timer>=attack->activeEnd+.12f) return;
    const Vec origin=player.position, dir=player.aim, side{-dir.y,dir.x};
    const bool released=player.timer>=attack->impact;
    const float flare=released ? 1-ease((player.timer-attack->impact)/(attack->activeEnd+.12f-attack->impact)) : 0;
    const float charge=ease(player.timer/attack->impact);
    const auto opacity=[&](float strength) { return static_cast<Uint8>(strength*(released ? flare : charge)); };
    if (battle.character==Character::Wizard) {
        const auto color=frostAccent;
        const Vec end=origin+dir*attack->reach;
        cv.segment(origin,end,attack->laneWidth*2,alpha(color,opacity(released ? 55 : 26)));
        for (float edge : {-1.f,1.f}) {
            const Vec offset=side*(edge*attack->laneWidth);
            cv.line(origin+offset,end+offset,alpha(color,opacity(released ? 145 : 73)));
        }
        markerSparks(cv,end,player.timer*3,color,attack->laneWidth*.8f,16+flare*24);
        if (!released) return;

        const int strands=attack->heavy || player.action==Action::Crosscut ? 3 : 1;
        for (int j=0;j<strands;j++) {
            Vec previous=origin+Vec{0,-39};
            const float width=j==0 ? (attack->heavy ? 8.f : 5.f) : 2.f;
            for (int i=1;i<=9;i++) {
                const float t=i/9.f;
                const float zigzag=(i==9 ? 0.f : random(i+j*9,74)-.5f)*attack->laneWidth;
                const Vec next=origin+(end-origin)*t+Vec{0,-39}+side*(zigzag*(attack->heavy ? 1.f : .35f)+(j%2 ? -1 : 1)*j*4*t);
                cv.segment(previous,next,width+7,alpha(color,opacity(95)));
                cv.segment(previous,next,width,alpha(j==0 ? cream : color,opacity(242)));
                if (!attack->heavy) cv.diamond(next,3.8f*flare,alpha(color,opacity(231)));
                previous=next;
            }
        }
        return;
    }

    const auto color=flameAccent;
    const float halfArc=attack->heavy ? pi : std::acos(attack->cone);
    const int steps=attack->heavy ? 32 : 16;
    Vec previous=origin+dir*(std::cos(-halfArc)*attack->reach)+side*(std::sin(-halfArc)*attack->reach);
    for (int i=1;i<=steps;i++) {
        const float a=-halfArc+2*halfArc*i/steps;
        const Vec radial=dir*std::cos(a)+side*std::sin(a);
        const Vec edge=origin+radial*attack->reach;
        cv.facet(origin,previous,edge,alpha(color,0),alpha(color,opacity(released ? 90 : 30)),alpha(color,opacity(released ? 90 : 30)));
        cv.line(previous,edge,alpha(color,opacity(released ? 220 : 105)));
        if (i%4==0) markerSparks(cv,edge,player.timer*3+i,color,7,10+flare*17);
        if (released) {
            const Vec flame=origin+radial*(attack->reach*(.52f+.44f*random(i,63)));
            const Vec tip=flame+radial*(flare*12)+Vec{0,-flare*(20+42*random(i,52))};
            cv.facet(flame-side*8,tip,flame+side*7,alpha(coral,opacity(205)),alpha(color,0),alpha(color,opacity(222)));
            cv.facet(flame-side*3,tip+Vec{0,8},flame+side*3,alpha(color,opacity(235)),
                     alpha(amber,opacity(102)),alpha(cream,opacity(194)));
        }
        previous=edge;
    }
}

} // namespace tideward::drawing
