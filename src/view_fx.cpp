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

void warningArc(const Canvas& cv, const Fighter& actor) {
    if (actor.action!=Action::Windup || actor.health<=0) return;
    const float half=std::acos(actor.warningCone), reach=actor.warningReach;
    const float charge=ease(actor.windup);
    const Color warning=hazardColor(TerrainHazard::None,cv.accessible);
    const Color hot=blend(warning,cv.accessible ? cream : Color{255,226,153,255},charge);
    const Vec origin=actor.position, side{-actor.aim.y,actor.aim.x};
    const auto radial=[&](float a) { return actor.aim*std::cos(a)+side*std::sin(a); };
    const float sweep=reach*(.16f+.84f*charge);
    markerSparks(cv,origin+actor.aim*(reach-8),actor.timer,hot,9,10+12*charge);
    Vec prior=radial(-half);
    for (int i=1;i<=24;++i) {
        const Vec dir=radial(half*(i/12.f-1));
        const Vec left=origin+prior*reach, right=origin+dir*reach;
        cv.facet(origin,left,right,alpha(warning,11),alpha(warning,65),alpha(warning,65));
        cv.segment(left,right,4,alpha(ink,204));
        cv.segment(left,right,cv.accessible ? 2.8f : 1.8f,hot);
        cv.polygon({origin+prior*(sweep-5),origin+prior*sweep,origin+dir*sweep,origin+dir*(sweep-5)},
                   alpha(hot,static_cast<Uint8>(82+102*charge)));
        if (i%4==0 && i<24) cv.segment(right,origin+dir*(reach-(i==12 ? 10 : 5)),2,hot);
        prior=dir;
    }
    for (float a : {-half,half}) cv.segment(origin,origin+radial(a)*reach,1.7f,warning);
}

void attackCrest(const Canvas& cv, Vec p, float progress) {
    p.y=std::max(108.f,p.y);
    const Color rim=blend(coral,cream,ease(progress));
    cv.diamond(p,14,alpha(coral,46));
    cv.diamond(p,11,rim);
    cv.diamond(p,9,ink);
    cv.polygon({p+Vec{-2,-6},p+Vec{2,-6},p+Vec{1,2},p+Vec{-1,2}},cream);
    cv.diamond(p+Vec{0,5},1.6f,rim);
    for (float side : {-1.f,1.f}) {
        const Vec tip=p+Vec{side*(11+7*(1-progress)),0};
        cv.facet(tip,tip+Vec{side*5,-3},tip+Vec{side*5,3},cream,alpha(coral,50),alpha(coral,50));
    }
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

void fireLane(const Canvas& cv, const Surge& fire) {
    const bool lit=fire.age>=fire.warning();
    const float warning=std::min(fire.age/fire.warning(),1.f);
    const Vec side{-fire.aim.y,fire.aim.x};
    const auto at=[&](float x,float y) { return fire.position+fire.aim*x+side*y; };
    const float radius=fire.radius;
    const Color marking=hazardColor(TerrainHazard::Fire,cv.accessible);
    cv.polygon({at(0,-radius),at(1100,-radius),at(1100,radius),at(0,radius)},alpha(fireRed,lit ? 72 : 40));
    for (float edge : {-radius,radius}) {
        cv.segment(at(0,edge),at(1100,edge),5,alpha(ink,218));
        cv.segment(at(0,edge),at(1100,edge),lit || cv.accessible ? 3.f : 2.f,
                   lit ? (cv.accessible ? cream : fireCore) : marking);
    }
    markerSparks(cv,at(80,0),fire.age,marking,radius*.7f,25);
    if (lit) return;
    const float charge=ease(warning);
    for (float x=8+std::fmod(fire.age*95,56.f);x<1080;x+=56) {
        for (float sign : {-1.f,1.f}) {
            const float edge=sign*(radius-2);
            cv.facet(at(x,edge),at(x+24,edge),at(x+12,edge*(.68f-.36f*charge)),
                     alpha(fireRed,50),fireGold,alpha(fireCore,184));
        }
        cv.facet(at(x+7,-2),at(x+20,0),at(x+7,2),alpha(coral,55),fireCore,alpha(coral,55));
    }
}

void gazeLane(const Canvas& cv, const Surge& surge) {
    const Color jade=hazardColor(TerrainHazard::Gaze,cv.accessible);
    const Color gold=cv.accessible ? cream : Color{248,234,157,255};
    const bool live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning());
    const Vec side{-surge.aim.y,surge.aim.x};
    const auto at=[&](float x,float y) { return surge.position+surge.aim*x+side*y; };
    const float r=surge.radius;
    cv.polygon({at(0,-r),at(1100,-r),at(1100,r),at(0,r)},alpha(jade,live ? 94 : 39));
    for (float edge : {-r,r}) {
        cv.segment(at(0,edge),at(1100,edge),5,alpha(ink,218));
        cv.segment(at(0,edge),at(1100,edge),live || cv.accessible ? 3.f : 2.f,live ? gold : jade);
        cv.line(at(0,edge*.90f),at(1100,edge*.90f),alpha(gold,122));
    }
    markerSparks(cv,at(80,0),surge.age,jade,r*.7f,22);
    if (live) {
        cv.segment(at(0,0),at(1100,0),12,alpha(jade,161));
        cv.segment(at(0,0),at(1100,0),3,gold);
    }
    // The eyelids open along the beam as the gaze charges.
    for (float x=68;x<1080;x+=102) {
        const float h=4+charge*11;
        for (float sign : {-1.f,1.f}) {
            const Vec lid=at(x,sign*h);
            cv.facet(at(x-24,0),lid,at(x+24,0),alpha(jade,91),alpha(ink,222),alpha(jade,91));
            cv.segment(at(x-24,0),lid,1.8f,jade);
            cv.segment(lid,at(x+24,0),1.8f,jade);
        }
        cv.polygon({at(x,-h*.83f),at(x+3,0),at(x,h*.83f),at(x-3,0)},gold);
    }
}

void currentLane(const Canvas& cv, const Surge& surge) {
    const bool live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning()), r=surge.radius;
    const Color marking=hazardColor(TerrainHazard::Current,cv.accessible);
    const Color crest=blend(marking,cream,charge*.8f);
    const auto at=[&](float along,float across) {
        return surge.vertical ? Vec{surge.position.x+across,247+along} : Vec{106+along,surge.position.y+across};
    };
    const float span=surge.vertical ? 197.f : 748.f;
    cv.polygon({at(0,-r),at(span,-r),at(span,r),at(0,r)},alpha(teal,live ? 89 : 39));
    for (float sign : {-1.f,1.f}) {
        const float edge=sign*r;
        cv.segment(at(0,edge),at(span,edge),5,alpha(ink,218));
        cv.segment(at(0,edge),at(span,edge),live || cv.accessible ? 3.f : 2.f,live ? cream : marking);
        cv.line(at(0,edge*(.23f+.77f*charge)),at(span,edge*(.23f+.77f*charge)),alpha(cream,162));
    }
    markerSparks(cv,at(span*.5f,0),surge.age,crest,r*.8f,22);
    cv.line(at(0,-r),at(0,r),crest);
    cv.line(at(span,-r),at(span,r),crest);
    // Crests travel along the current while the outer banks stay fixed.
    for (float x=std::fmod(surge.age*72,44.f);x+17<span;x+=44) {
        for (float side : {-1.f,1.f}) {
            const float y=side*r*.50f;
            cv.facet(at(x,y-7),at(x+17,y),at(x+8,y+1),alpha(teal,61),crest,alpha(teal,149));
            cv.line(at(x+17,y),at(x+3,y+6),alpha(crest,195));
        }
    }
}

void surgeRing(const Canvas& cv, const Surge& surge) {
    const bool cinders=surge.kind==TerrainHazard::Cinders;
    const bool live=surge.age>=surge.warning();
    const float progress=ease(surge.age/surge.warning());
    const float burst=ease((surge.age-surge.warning())/Surge::afterglow);
    const float r=surge.radius;
    const Color hue=hazardColor(surge.kind,cv.accessible);
    const Color rim=blend(hue,cream,.72f*progress);
    const Vec center=surge.position;
    cv.disk(center,r,r,alpha(hue,live ? 67 : 28));
    markerSparks(cv,center,surge.age*2,hue,r*.4f,14+progress*15);
    cv.disk(center,r+1,r+1,alpha(ink,209),false);
    cv.disk(center,r,r,live ? cream : rim,false);
    cv.disk(center,r-1,r-1,live ? rim : hue,false);
    cv.disk(center,r-3,r-3,alpha(hue,148),false);
    if (!cinders) {
        const float echo=r*(.52f+.42f*progress);
        cv.disk(center,echo,echo,alpha(hue,86),false);
    }
    const float sweep=r*(live ? 1-.67f*burst : .12f+.88f*progress);
    cv.disk(center,sweep,sweep,alpha(rim,static_cast<Uint8>(190-130*burst)),false);
    for (int i=0;i<8;++i) {
        const float a=i*pi/4;
        const Vec dir{std::cos(a),std::sin(a)}, side{-dir.y,dir.x};
        const Vec tip=center+dir*(r-8);
        if (cinders) cv.facet(tip,center+dir*(r-1)+side*3,center+dir*(r-1)-side*3,cream,hue,alpha(hue,75));
        else cv.segment(center+dir*(r-4)-side*4,center+dir*(r-4)+side*4,1.5f,rim);
    }
    if (cinders) {
        if (!live) {
            const Vec head=center+Vec{20,-80}*(1-progress);
            const Vec tail=head+Vec{11,-33}*(.45f+.55f*progress);
            cv.facet(tail,head+Vec{-5,1},head+Vec{5,0},alpha(coral,0),fireGold,fireRed);
            cv.facet(interpolate(tail,head,.36f),head+Vec{-2,1},head+Vec{2,2},alpha(fireGold,72),cream,fireCore);
            cv.diamond(head,3.8f,fireCore);
        }
        for (int i=0;i<7;++i) {
            const float a=i*2*pi/7+.32f;
            const Vec dir{std::cos(a),std::sin(a)};
            const Vec target=center+dir*(r*(live ? .16f+.64f*burst : .49f-.27f*progress));
            const Vec ember=target+Vec{8,-27}*(1-progress);
            cv.facet(ember+Vec{-2,1},ember+Vec{2,1},ember+Vec{6,-14},hue,cream,alpha(coral,8));
            cv.diamond(ember,2+progress,fireCore);
        }
    } else {
        for (int i=0;i<3;++i) {
            Vec previous=center;
            for (int j=0;j<=10;++j) {
                const float t=j/10.f, a=i*(2*pi/3)+progress*1.6f+t*1.8f;
                const Vec end=center+Vec{std::cos(a),std::sin(a)}*(r*(.16f+.53f*t));
                if (j>0) cv.segment(previous,end,1+2*t,alpha(rim,static_cast<Uint8>(60+140*t)));
                previous=end;
            }
        }
        if (live) {
            const float height=std::sin(pi*burst);
            for (int i=0;i<9;++i) {
                const Vec dir{std::cos(i*2*pi/9),std::sin(i*2*pi/9)};
                const Vec base=center+dir*r*(.30f+burst*.42f);
                const Vec tip=base+dir*(10*height)+Vec{0,-height*(16+14*random(i,813))};
                cv.facet(base+Vec{-4,0},base+Vec{4,0},tip,alpha(hue,25),alpha(hue,97),alpha(cream,219));
                cv.diamond(tip+Vec{0,-3}*height,2*height,rim);
            }
        }
    }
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
