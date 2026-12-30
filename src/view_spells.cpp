#include "view_paint.hpp"

// Spells mark the exact floor they strike. What stands up out of it is drawn behind or over the fighters,
// depending on where it stands.
namespace tideward::drawing {

namespace {

constexpr Color rime{226,248,255,255}, mist{186,216,238,255}, glare{255,250,214,255};

// A spell that is about to be let go or has been, and the floor it strikes as the rules measure it.
struct Cast {
    const Attack& attack;
    Action action;
    // Where the caster stood, which way it goes, where a blast goes off and where it leaves the hand.
    Vec origin, dir, side, mark, hand;
    float half;                 // of the angle that a fan or a ring covers
    float timer, since, span, life, charge;
    bool released, linked;

    bool lane() const { return attack.laneWidth>0; }
    bool spot() const { return attack.blast>0; }
    bool ring() const { return half>=pi; }
    float extent() const { return spot() ? attack.blast : attack.reach; }
    Vec heart() const { return spot() ? mark : origin; }
    Vec fan(float angle) const { return dir*std::cos(angle)+side*std::sin(angle); }
    float bearing(Vec d) const { return std::abs(std::atan2(across(d,dir),along(d,dir))); }

    // How far a point lies from where the spell breaks out, or less than nothing if it is spared.
    float spread(Vec p) const {
        const Vec d=p-heart();
        if (spot()) return length(d)<=attack.blast ? length(d) : -1;
        if (lane()) return along(d,dir)>=14 && along(d,dir)<=attack.reach && std::abs(across(d,dir))<=attack.laneWidth ? along(d,dir) : -1;
        const float q=length(d);
        return q>=10 && q<=attack.reach && bearing(d)<=half ? q : -1;
    }
    // How far it lies inside the edge.
    float inside(Vec p) const {
        const Vec d=p-heart();
        if (spot()) return attack.blast-length(d);
        if (lane()) return attack.laneWidth-std::abs(across(d,dir));
        const float q=length(d);
        return ring() ? attack.reach-q : std::min(attack.reach-q,(half-bearing(d))*q);
    }
    // The spot a spell will come down on has to be found at a glance, so its mark is twice as thick.
    float edge(const Canvas& cv) const { return std::max(2.f,cv.grid())*(spot() && !released ? 2.f : 1.f); }
    // Lightning jumps from one path to another. It holds still when flashes are reduced.
    int beat(const Canvas& cv) const { return cv.reduceFlashes || since<0 ? 0 : static_cast<int>(since*36); }
    // Runs along the edge, for the dashes that mark it while the spell gathers.
    float rim(Vec p, float q) const { return lane() ? q : bearing(p-heart())*q+q; }
};

// A shard of ice standing out of the floor, lit on one side.
void crystal(const Canvas& cv, Vec base, float height, float width, float lean) {
    if (height<3) return;
    const Vec tip=base+Vec{lean,-height}, left=base+Vec{-width,0}, right=base+Vec{width,0}, low=base+Vec{0,width*.55f};
    const Vec shoulder=base+Vec{lean*.55f-width*.72f,-height*.52f}, back=base+Vec{lean*.5f+width*.8f,-height*.44f};
    cv.polygon({left+Vec{-2,1},shoulder+Vec{-2,-1},tip+Vec{0,-4},back+Vec{2,-1},right+Vec{2,1},low+Vec{0,2}},{18,42,78,235});
    cv.polygon({left,shoulder,tip,low},rime);
    cv.polygon({low,tip,back,right},{84,158,226,255});
    cv.polygon({base+Vec{-width*.25f,0},base+Vec{lean*.5f-width*.2f,-height*.5f},tip,low},{160,216,250,255});
}

// A sliver of ice in flight.
void splinter(const Canvas& cv, Vec tail, Vec nose, float width) {
    const Vec axis=unit(nose-tail), n{-axis.y,axis.x}, wide=interpolate(tail,nose,.68f);
    cv.polygon({tail-axis*3,wide+n*(width+2),nose+axis*4,wide-n*(width+2)},{18,42,78,235});
    cv.polygon({tail,wide+n*width,nose,wide-n*width},{104,176,236,255});
    cv.polygon({tail,wide-n*width,nose,wide},rime);
}

// A forked bolt, drawn whole one layer at a time so its joints stay clean.
void bolt(const Canvas& cv, Vec from, Vec to, float width, float wander, int salt, float strength) {
    if (strength<=.04f) return;
    constexpr int count=11;
    const Vec axis=unit(to-from), side{-axis.y,axis.x};
    const float branches=std::min(1.f,length(to-from)/170);
    std::array<Vec,count+1> path;
    for (int i=0;i<=count;++i) {
        const float t=static_cast<float>(i)/count, loose=i==0 || i==count ? 0.f : (random(i,salt)-.5f)*2*wander;
        path[static_cast<std::size_t>(i)]=interpolate(from,to,t)+side*loose;
    }
    const auto pass=[&](float w,Color c) {
        for (std::size_t i=0;i<count;++i) cv.segment(path[i],path[i+1],w*(1-.35f*static_cast<float>(i)/count),c);
        for (int fork=0;fork<3;++fork) {
            const std::size_t at=static_cast<std::size_t>(2+fork*3);
            const Vec branch=path[at]+(axis*(16+16*random(fork,salt+3))+side*((fork%2 ? 1.f : -1.f)*(14+18*random(fork,salt+4))))*branches;
            cv.segment(path[at],branch,w*.5f,c);
        }
    };
    pass(width*strength+7,{20,38,96,200});
    pass(width*strength+2.5f,frostAccent);
    pass(std::max(cv.grid(),width*strength*.5f),cv.reduceFlashes ? Color{206,234,255,255} : Color{255,255,255,255});
}

// A flame that leaps out of the floor, dances and burns out.
void flame(const Canvas& cv, Vec base, int i, float born, float burns, float tall, float wide, Vec away, float time, float fading) {
    if (born<0) return;
    const float up=ease(born/.04f)*(1-ease((born-burns)/(.09f+.07f*random(i,651))));
    const float dance=std::sin(time*(27+22*random(i,655))+i*2.1f);
    tall*=up;
    // Every other flame splits in two, so no two of them share an outline.
    if (i%2) lick(cv,base+Vec{(i%4==1 ? 1.f : -1.f)*wide*.8f,1},tall*.62f,wide*.62f,away.x*4-7*dance,up);
    lick(cv,base,tall,wide,away.x*7+8*dance,1.15f*up+.1f*dance);
    const float fly=born*(150+90*random(i,654));
    if (i%2==0) cv.rect(base.x+away.x*fly*.4f,base.y-20-fly,cv.grid()*(i%4 ? 1.f : 2.f),cv.grid(),
                        alpha(i%4 ? fireGold : fireCore,static_cast<Uint8>(255*(1-std::min(1.f,fading)))));
}

// Whatever stands on the floor is drawn from the back to the front, the far part before the fighters.
template <std::size_t N, typename Draw>
void standing(std::array<std::pair<Vec,int>,N>& feet, int count, float middle, bool over, Draw draw) {
    std::sort(feet.begin(),feet.begin()+count,[](const auto& a,const auto& b) { return a.first.y<b.first.y; });
    for (int n=0;n<count;++n) {
        const auto& [foot,i]=feet[static_cast<std::size_t>(n)];
        if ((foot.y>middle)==over) draw(foot,i);
    }
}

// The front is already out when it connects, because the world holds still at that moment.
float frontOf(const Cast& cast) {
    // A scorching wave is the one that can be seen to roll.
    return cast.extent()*(cast.action==Action::Sweep && !cast.ring() ? .30f+.70f*ease((cast.since+.02f)/.15f) : ease((cast.since+.04f)/.05f));
}

void frostFloor(const Canvas& cv, const Cast& cast) {
    const float life=cast.life, charge=cast.charge, reach=cast.extent(), front=frontOf(cast), line=cast.edge(cv);
    const float deep=cast.lane() ? cast.attack.laneWidth : reach*(cast.spot() ? .7f : .45f);
    const float marked=cast.spot() ? 1.7f : cast.lane() ? 1.5f : 1.f;
    const std::array<Color,4> hues{Color{232,250,255,255},alpha(frostAccent,static_cast<Uint8>(cast.released ? 205*(1-life) : (60+60*charge)*marked)),
        alpha({66,122,214,255},static_cast<Uint8>(cast.released ? 175*(1-life) : 40*marked*marked)),alpha({16,30,70,255},static_cast<Uint8>(cast.released ? 120*(1-life) : 40*charge))};
    const Vec heart=cast.heart(), end=cast.lane() ? cast.origin+cast.dir*reach : heart;
    const float room=(cast.lane() ? cast.attack.laneWidth : reach)+3;
    const Vec low{std::min(heart.x,end.x)-room,std::min(heart.y,end.y)-room}, high{std::max(heart.x,end.x)+room,std::max(heart.y,end.y)+room};
    cv.area(low,high,hues,[&](Vec p,int px,int py) {
        const float q=cast.spread(p);
        if (q<0) return -1;
        const float edge=cast.inside(p);
        if (!cast.released) {
            if (edge<line) return stripe(static_cast<int>(cast.rim(p,q)/line),6,3) ? 1 : -1;
            return q<reach*charge && stripe(px+py,8,1) ? 2 : -1;
        }
        // A lane ends in splinters.
        const float grain=random(px/2,py/2), torn=cast.lane() ? 24*random(px/3,py) : 0;
        if (q>front-torn) return -1;
        // Rime creeps in from the edge and melts from the middle.
        const float middle=std::min(1.f,edge/deep), thaw=grain*.55f+middle*.45f;
        if (thaw<life*1.25f-.12f) return -1;
        if (life<.35f && q>front-torn-9) return 0;
        if (edge<line) return 1;
        return random(px,py/2+3)+(1-middle)*.5f>.92f ? 1 : random(px/3,py)>.45f ? 2 : 3;
    });
}

void frostAir(const Canvas& cv, const Cast& cast, bool over) {
    const Vec origin=cast.origin, dir=cast.dir, side=cast.side, mark=cast.mark, staff=cast.hand;
    const float since=cast.since, life=cast.life, reach=cast.attack.reach, blast=cast.attack.blast, lane=cast.attack.laneWidth;
    const Vec end=origin+dir*reach;
    const Color white=cv.reduceFlashes ? Color{206,234,255,255} : Color{255,255,255,255};
    const int beat=cast.beat(cv);
    std::array<std::pair<Vec,int>,24> feet;
    switch (cast.action) {
    case Action::Light:
    case Action::Crosscut: {
        if (!over) return;
        const int count=cast.linked ? 15 : 10;
        for (int i=0;i<count;++i) {
            const float x=34+(reach-40)*(i+.5f)/count, y=(random(i,641)-.5f)*lane*1.5f;
            feet[static_cast<std::size_t>(i)]={origin+dir*x+side*y,i};
        }
        standing(feet,count,-1000,true,[&](Vec base,int i) {
            const float born=since+.035f-.05f*length(base-origin)/reach, up=ease(born/.045f)*(1-ease((born-.13f)/.12f));
            crystal(cv,base,(18+24*random(i,642))*up*(cast.linked ? 1.2f : 1.f),4.5f+3*random(i,643),dir.x*(8+9*random(i,644)));
        });
        thrust(cv,staff,end+Vec{0,-30},frostAccent,1-ease(since/.11f));
        return;
    }
    case Action::Thrust: {
        // One long splinter that is gone almost before it is seen. The cold hangs where it passed.
        if (!over) return;
        const float gone=ease(since/.14f);
        const Vec nose=end+Vec{0,-40};
        thrust(cv,staff,nose,frostAccent,1-gone,.40f);
        if (gone<.95f) splinter(cv,interpolate(staff,nose,.56f+.30f*gone),nose,6.5f*(1-gone)+1);
        for (int i=0;i<13;++i) {
            const Vec p=interpolate(staff,nose,(i+.5f)/13)+Vec{0,(random(i,663)-.5f)*12+70*since*since*(1+random(i,664))};
            cv.diamond(p,(1.5f+2.5f*random(i,665))*(1-life),i%3 ? frostAccent : rime);
        }
        return;
    }
    case Action::Rise: {
        // A spire stands up out of the floor, with smaller ones shouldering out around it.
        const float up=ease((since+.03f)/.045f)*(1-ease((since-.19f)/.13f));
        for (int i=0;i<10;++i) {
            const float a=i*2*pi/9+random(i,667)*.5f, out=i==0 ? 0.f : blast*(.38f+.44f*random(i,668));
            feet[static_cast<std::size_t>(i)]={mark+Vec{std::cos(a)*out,std::sin(a)*out*.8f},i};
        }
        standing(feet,10,mark.y-9,over,[&](Vec base,int i) {
            if (i==0) crystal(cv,base+Vec{0,4},126*up,15,dir.x*9);
            else crystal(cv,base,(26+38*random(i,669))*up,5+4*random(i,670),(base.x-mark.x)*.55f);
        });
        if (over) for (int i=0;i<9;++i) {
            const float t=since*(2.2f+random(i,671));
            cv.diamond(mark+Vec{(random(i,672)-.5f)*62,-20-120*t*random(i,673)-20*t},2.6f*(1-life),i%2 ? frostAccent : rime);
        }
        return;
    }
    case Action::Sweep: {
        // Teeth of ice break out all around, low and leaning away.
        for (int i=0;i<24;++i) {
            const float a=i*2*pi/24+(random(i,675)-.5f)*.2f, out=reach*(i%3==1 ? .52f+.14f*random(i,676) : .78f+.16f*random(i,676));
            feet[static_cast<std::size_t>(i)]={origin+Vec{std::cos(a),std::sin(a)}*out,i};
        }
        standing(feet,24,origin.y-4,over,[&](Vec base,int i) {
            const float out=length(base-origin)/reach, born=since+.035f-.05f*out, up=ease(born/.04f)*(1-ease((born-.13f)/.12f));
            crystal(cv,base,(15+15*random(i,677))*up,5+3*random(i,678),(base.x-origin.x)/reach*19*up);
        });
        for (int i=0;i<12;++i) {
            const float a=(i+.5f)*2*pi/12;
            if ((std::sin(a)>0)==over) puff(cv,origin+Vec{std::cos(a),std::sin(a)}*(reach*(.50f+.40f*ease(since/.12f))),7+4*random(i,679),since/.26f,mist);
        }
        return;
    }
    case Action::Parting: {
        // A flurry covers the way out.
        if (!over) return;
        for (int i=0;i<7;++i)
            puff(cv,origin+dir*(4+30*random(i,681))+side*((random(i,682)-.5f)*34)+Vec{0,-6-34*random(i,683)},9+6*random(i,684),(since-.02f*i)/.36f,mist);
        for (int i=0;i<26;++i) {
            const float t=(since+.05f-.07f*random(i,685))/.24f;
            if (t<=0 || t>=1) continue;
            const Vec way=cast.fan(cast.half*(2*random(i,686)-1)*.94f);
            const Vec p=origin+way*(reach*(.14f+.86f*ease(t)))+Vec{0,-12-40*random(i,687)};
            if (i%2) splinter(cv,p-way*(20*(1-.5f*t)),p,3.2f*(1-.5f*t));
            else cv.diamond(p,3.4f*(1-t)+1,i%4 ? frostAccent : rime);
        }
        return;
    }
    case Action::Lunge: {
        // A wall of ice ploughs down the lane. It stands highest where it has got to and sinks behind.
        const float crest=reach*(.34f+.66f*ease((since+.05f)/.13f)), sunk=1-ease((since-.17f)/.13f);
        for (int i=0;i<21;++i) {
            const float out=(i/3+.3f+.4f*random(i,741))/7, y=(i%3-1)*.64f+(random(i,742)-.5f)*.34f;
            feet[static_cast<std::size_t>(i)]={origin+dir*(30+(reach-36)*out)+side*(lane*y),i};
        }
        standing(feet,21,origin.y-4,over,[&](Vec base,int i) {
            const float behind=crest-along(base-origin,dir);
            const float up=ease((behind+14)/24)*(.34f+.66f*std::exp(-std::max(0.f,behind-12)/40))*sunk;
            crystal(cv,base,(58+24*random(i,743))*up*(over ? .72f : 1.f),9+5*random(i,744),dir.x*(16+14*random(i,745))*up);
        });
        if (!over) return;
        for (int i=0;i<9;++i)
            puff(cv,origin+dir*(crest*(.30f+.70f*random(i,747)))+side*((random(i,748)-.5f)*lane*1.9f)+Vec{0,-4},8+6*random(i,749),(since-.012f*i)/.30f,mist);
        for (int i=0;i<13;++i) {
            const Vec v=dir*(150+190*random(i,751))+side*((random(i,752)-.5f)*130);
            const Vec p=origin+dir*(reach*(.45f+.35f*random(i,753)))+v*since+Vec{0,-30-(130+170*random(i,754))*since+470*since*since};
            splinter(cv,p-unit(v)*(9+8*random(i,755)),p,(2.6f+2*random(i,756))*(1-life));
        }
        return;
    }
    case Action::Upheaval:
    case Action::Hammerfall:
        return;
    case Action::Whirl: {
        // Lightning runs around the ring, fed from the staff.
        const float punch=1-ease((since-.04f)/.24f), rim=reach*.92f;
        constexpr int count=10;
        const auto post=[&](int i) {
            const float a=(i%count)*2*pi/count+beat*.21f;
            return origin+Vec{std::cos(a),std::sin(a)}*(rim*(.92f+.12f*random(i%count,731+beat)))+Vec{0,-10};
        };
        for (int i=0;i<count;++i) {
            const Vec from=post(i), to=post(i+1);
            if (((from.y+to.y)*.5f>origin.y-10)==over) bolt(cv,from,to,6,11,733+i*19+beat*7,punch);
        }
        if (over) for (int i=0;i<4;++i) bolt(cv,staff,post(i*3+beat%3),4.5f,20,739+i*23+beat*11,punch);
        return;
    }
    default: {
        if (!over) return;
        const float punch=1-ease(since/.20f);
        const Vec target=end+Vec{0,-24};
        bolt(cv,staff,target,cast.linked ? 11.f : 9.f,lane*.62f,701+beat*13,punch);
        bolt(cv,staff,target+side*(lane*.6f),4,lane*.8f,731+beat*17,punch);
        if (cast.linked) for (int i=0;i<3;++i) {
            // Thunder answers from the sky along the whole lane.
            const Vec foot=origin+dir*(reach*(.36f+.32f*i));
            bolt(cv,foot+Vec{(random(i+beat,751)-.5f)*90,-340},foot,9,20,761+i*31+beat*7,punch);
            cv.disk(foot,31*punch,13*punch,{20,38,96,255});
            cv.disk(foot,27*punch,11*punch,frostAccent);
            cv.disk(foot,17*punch,6*punch,white);
        }
        for (int i=0;i<14;++i) {
            const float a=random(i,771)*2*pi, out=(12+70*random(i,772))*ease(life*1.4f);
            const Vec p=target+Vec{std::cos(a)*out,std::sin(a)*out*.7f};
            cv.segment(p,p+Vec{std::cos(a),std::sin(a)*.7f}*(12*(1-life)),i%3 ? 2.f : 4.f,i%2 ? frostAccent : Color{236,250,255,255});
        }
    }
    }
}

// What comes down from the sky in one place.
void frostTower(const Canvas& cv, const Cast& cast) {
    const Vec mark=cast.mark;
    const float since=cast.since, blast=cast.attack.blast;
    const Color white=cv.reduceFlashes ? Color{206,234,255,255} : Color{255,255,255,255};
    if (cast.action==Action::Upheaval) {
        const int beat=cast.beat(cv);
        const float punch=1-ease((since-.06f)/.22f);
        if (punch<=.03f) return;
        cv.disk(mark,blast*1.02f*punch,blast*.96f*punch,alpha({20,38,96,255},210));
        cv.disk(mark,blast*.86f*punch,blast*.80f*punch,frostAccent);
        cv.disk(mark,blast*.52f*punch,blast*.46f*punch,white);
        for (int i=0;i<7;++i) {
            const float a=i*2*pi/7+beat*.5f;
            bolt(cv,mark,mark+Vec{std::cos(a),std::sin(a)}*blast*(.8f+.25f*random(i,691)),3.5f,7,693+i*17+beat*5,punch);
        }
        bolt(cv,mark+Vec{(random(beat,695)-.5f)*80,-420},mark,18,30,697+beat*13,punch);
        bolt(cv,mark+Vec{(random(beat,701)-.5f)*160,-420},mark+Vec{0,-30},7,44,703+beat*17,punch);
        for (int i=0;i<16;++i) {
            const float a=random(i,705)*2*pi, out=blast*random(i,706), rise=(90+240*random(i,707))*since;
            const Vec p=mark+Vec{std::cos(a)*out,std::sin(a)*out-rise};
            cv.segment(p,p+Vec{0,-13*punch},i%3 ? 2.f : 4.f,i%2 ? frostAccent : rime);
        }
        return;
    }
    if (cast.action!=Action::Hammerfall) return;
    // The block can be seen coming down for as long as it falls, and flies apart when it lands.
    constexpr float drop=.27f;
    const float fallen=1+since/drop;
    if (!cast.released) {
        if (fallen<=0) return;
        const Vec tip=mark+Vec{0,-370*(1-fallen*fallen)+6};
        const auto facet=[&](std::initializer_list<Vec> points,Color c) {
            std::array<Vec,8> p; std::size_t n=0;
            for (Vec v : points) p[n++]=tip+v;
            for (std::size_t i=1;i+1<n;++i) cv.polygon({p[0],p[i],p[i+1]},c);
        };
        facet({{0,6},{-17,-26},{-27,-60},{-15,-91},{3,-100},{20,-89},{28,-56},{15,-22}},{18,42,78,245});
        facet({{0,0},{-13,-26},{-22,-59},{-12,-86},{-2,-60}},{160,216,250,255});
        facet({{0,0},{-2,-60},{-12,-86},{3,-95},{8,-58}},rime);
        facet({{0,0},{8,-58},{3,-95},{17,-85},{23,-55},{12,-22}},{84,158,226,255});
        for (int i=0;i<6;++i) {
            const Vec wake=tip+Vec{(i-2.5f)*9,-108-16*random(i,711)};
            cv.segment(wake,wake+Vec{0,-26-40*random(i,712)},2,alpha(frostAccent,200));
        }
        return;
    }
    for (int i=0;i<9;++i)
        puff(cv,mark+Vec{(random(i,713)-.5f)*blast*1.7f,(random(i,714)-.5f)*blast-8},11+7*random(i,715),(since-.02f*random(i,716))/.42f,mist);
    for (int i=0;i<17;++i) {
        const float a=pi*(1.06f+.88f*(i+.5f)/17)+(random(i,717)-.5f)*.2f, speed=170+230*random(i,718);
        const Vec v{std::cos(a)*speed,std::sin(a)*speed*1.15f}, p=mark+Vec{0,-24}+v*since+Vec{0,430*since*since};
        const Vec way=unit(v+Vec{0,860*since});
        if (p.y<mark.y+14) splinter(cv,p-way*(8+13*random(i,719)),p+way*4,3+3.4f*random(i,720));
    }
}

// A wave of fire runs out to the edge and leaves the floor behind it scorched.
void fireFloor(const Canvas& cv, const Cast& cast) {
    const float life=cast.life, charge=cast.charge, reach=cast.extent(), front=frontOf(cast), line=cast.edge(cv);
    const float wave=reach*(cast.attack.heavy ? .36f : cast.action==Action::Sweep ? .40f : .62f);
    const float cooling=1.5f*ease((cast.since-.05f)/(cast.span-.06f));
    const float marked=cast.spot() ? 1.5f : 1.f;
    const std::array<Color,4> hues{Color{255,244,200,255},alpha(fireGold,cast.released ? 240 : static_cast<Uint8>((70+90*charge)*marked)),
        alpha(fireRed,cast.released ? 225 : static_cast<Uint8>((40+50*charge)*marked)),alpha({34,10,16,255},static_cast<Uint8>(cast.released ? 176*(1-life*life) : 60*charge))};
    const Vec heart=cast.heart(), end=cast.lane() ? cast.origin+cast.dir*reach : heart;
    const float room=(cast.lane() ? cast.attack.laneWidth : reach)+2;
    const Vec low{std::min(heart.x,end.x)-room,std::min(heart.y,end.y)-room}, high{std::max(heart.x,end.x)+room,std::max(heart.y,end.y)+room};
    cv.area(low,high,hues,[&](Vec p,int px,int py) {
        const float q=cast.spread(p);
        if (q<0) return -1;
        const bool rim=cast.inside(p)<line;
        if (!cast.released) return rim ? (stripe(static_cast<int>(cast.rim(p,q)/line),6,3) ? 1 : -1) : q<reach*charge && stripe(px-py,8,1) ? 2 : 3;
        const float grain=random(px/2,py/2);
        if (q>front-(cast.lane() ? 24*random(px/3,py) : 0)) return -1;
        const float heat=1-(front-q)/wave-cooling+(grain-.5f)*.62f;
        if (heat<=.06f) return grain>.95f-.10f*(1-life) ? 2 : grain>life*.8f-.1f ? 3 : -1;
        return heat>.88f ? 0 : heat>.52f ? 1 : 2;
    });
}

// Embers thrown up out of one place.
void embers(const Canvas& cv, const Cast& cast, Vec from, float spread, float force, int count, int salt) {
    const float since=cast.since, grid=cv.grid();
    for (int i=0;i<count;++i) {
        const float a=random(i,salt)*2*pi, out=spread*(.3f+.7f*random(i,salt+1)), up=force*(.4f+.6f*random(i,salt+2)), size=grid*(i%3 ? 1.f : 2.f);
        const Vec p=from+Vec{std::cos(a)*out*(.4f+3.4f*since),std::sin(a)*out*.4f-up*since+260*since*since};
        cv.rect(p.x,p.y,size,size,alpha(i%2 ? fireCore : fireGold,static_cast<Uint8>(255*(1-std::min(1.f,cast.life)))));
    }
}

// A bird of fire climbs out of the floor and beats its wings once.
void phoenix(const Canvas& cv, Vec foot, float age) {
    const float climb=ease((age+.05f)/.34f), fade=1-ease((age-.23f)/.17f);
    if (fade<=.24f) return;
    const Vec heart=foot+Vec{0,-26-104*climb};
    const float open=.45f+.55f*ease((age+.05f)/.10f), beat=std::sin((age+.02f)*17), sway=std::sin(age*31);
    const auto layer=[&](float k,float grow,Color c) {
        const float w=k*fade;
        grow*=fade;
        for (const float s : {-1.f,1.f}) {
            const Vec shoulder=heart+Vec{s*5,-3}, wrist=heart+Vec{s*40*open,-24-19*beat};
            cv.segment(shoulder,wrist,15*w+grow,c);
            for (int i=0;i<7;++i) {
                // The inner feathers hang and the outer ones reach out past the wrist.
                const float t=i/6.f, a=1.42f-1.72f*t-.40f*beat, length=(25+27*t)*open*(.62f+.38f*k)*fade+grow;
                const Vec root=interpolate(shoulder,wrist,.12f+.88f*t);
                cv.polygon({root+Vec{-6*w*s,2},root+Vec{s*std::cos(a),std::sin(a)}*length,root+Vec{6*w*s,-4}},c);
            }
        }
        // Three streamers trail back to the floor it rose from.
        for (int i=-1;i<=1;++i) {
            const float x=i*6.f, drop=(52+70*climb-std::abs(i)*16)*(.55f+.45f*k)*fade;
            cv.polygon({heart+Vec{x-5*w,6},heart+Vec{x*2.4f-3*w+5*sway,drop*.55f},heart+Vec{x*3.4f-7*sway,drop+grow},
                        heart+Vec{x*2.4f+3*w+5*sway,drop*.5f},heart+Vec{x+5*w,6}},c);
        }
        cv.polygon({heart+Vec{0,-26*k-grow},heart+Vec{10*w+grow,-6},heart+Vec{6*w+grow,17},heart+Vec{-6*w-grow,17},heart+Vec{-10*w-grow,-6}},c);
        cv.diamond(heart+Vec{2,-30},8*w+grow,c);
        cv.polygon({heart+Vec{6,-35},heart+Vec{6+13*w+grow,-29},heart+Vec{6,-26}},c);
        for (int i=0;i<3;++i) cv.segment(heart+Vec{0,-35},heart+Vec{-5.f-6*i,-46.f-4*(2-i)},3*w+grow*.6f,c);
    };
    layer(1,3,{74,18,26,190});
    layer(1,0,fireRed);
    layer(.66f,0,fireGold);
    layer(.32f,0,cv.reduceFlashes ? fireCore : glare);
}

// What burns high over one place.
void fireTower(const Canvas& cv, const Cast& cast) {
    const Vec mark=cast.mark;
    const float since=cast.since, radius=cast.attack.blast, grid=cv.grid();
    switch (cast.action) {
    case Action::Upheaval:
        phoenix(cv,mark,since);
        embers(cv,cast,mark+Vec{0,-60},40,260,12,845);
        // Its feathers go up in sparks as it burns out.
        for (int i=0;i<26;++i) {
            const float t=(since-.20f-.10f*random(i,848))/.20f, wing=2*random(i,849)-1, size=grid*(i%3 ? 1.f : 2.f);
            if (t<=0 || t>=1) continue;
            const Vec p=mark+Vec{wing*(74+16*t),-150+34*std::abs(wing)-46*t*(.4f+random(i,850))};
            cv.rect(p.x,p.y,size,size,alpha(i%2 ? fireCore : fireGold,static_cast<Uint8>(255*(1-t))));
        }
        return;
    case Action::Hammerfall: {
        // It comes over the caster's shoulder, burning all the way down.
        constexpr float drop=.30f;
        const float fallen=1+since/drop, from=cast.dir.x<0 ? 1.f : -1.f;
        if (cast.released) {
            blast(cv,mark,radius*1.12f,std::min(1.f,(since+.03f)/.42f));
            embers(cv,cast,mark+Vec{0,-14},54,430,18,855);
        } else if (fallen>0) {
            const float up=1-fallen*fallen;
            const Vec head=mark+Vec{from*150*up,-390*up-10};
            comet(cv,head,unit(Vec{from*150,-390-60*(1-up)}),70+96*up,27,cast.timer);
            cv.polygon({head+Vec{-19,-4},head+Vec{-9,-19},head+Vec{9,-18},head+Vec{20,-3},head+Vec{12,15},head+Vec{-8,18}},{44,16,22,255});
            cv.polygon({head+Vec{-13,-3},head+Vec{-6,-13},head+Vec{4,-12},head+Vec{-2,3}},{128,58,44,255});
            for (const Vec crack : {Vec{8,-8},Vec{12,6},Vec{-5,10}}) cv.segment(head+Vec{1,1},head+crack,3,fireCore);
        }
        return;
    }
    case Action::Whirl:
        // The blast that throws the caster back goes up where they stood.
        blast(cv,cast.origin+Vec{0,-6},cast.attack.reach*.62f,std::min(1.f,(since+.03f)/.36f));
        return;
    default:
        return;
    }
}

void fireAir(const Canvas& cv, const Cast& cast, bool over) {
    const Vec origin=cast.origin, dir=cast.dir, side=cast.side, mark=cast.mark, hand=cast.hand;
    const float since=cast.since, life=cast.life, reach=cast.attack.reach, radius=cast.attack.blast;
    std::array<std::pair<Vec,int>,30> feet;
    switch (cast.action) {
    case Action::Thrust: {
        // A dart with a burning head. What it passed catches fire.
        if (!over) return;
        const float gone=ease(since/.15f);
        const Vec nose=origin+dir*reach+Vec{0,-38};
        thrust(cv,hand,nose,flameAccent,1-gone,.46f);
        if (gone<.9f) comet(cv,nose-dir*6,dir*-1,58*(1-.5f*gone),11*(1-gone)+1,cast.timer);
        for (int i=0;i<8;++i)
            flame(cv,origin+dir*(36+(reach-44)*(i+.5f)/8)+side*((random(i,801)-.5f)*18),i,since+.02f-.05f*i/8,.10f,9+11*random(i,802),5+3*random(i,803),dir,cast.timer,life);
        embers(cv,cast,nose,14,120,9,805);
        return;
    }
    case Action::Rise: {
        // Fire stands up in one roaring column.
        for (int i=0;i<13;++i) {
            const float a=i*2*pi/9+random(i,811)*.5f, out=i<4 ? 8.f*i*random(i,812) : radius*(.42f+.44f*random(i,812));
            feet[static_cast<std::size_t>(i)]={mark+Vec{std::cos(a)*out,std::sin(a)*out*.8f},i};
        }
        standing(feet,13,mark.y-8,over,[&](Vec base,int i) {
            const bool core=i<4;
            flame(cv,base,i,since+.035f-.008f*i,core ? .17f : .12f,core ? 128-13.f*i : 24+30*random(i,813),core ? 17-1.5f*i : 8+5*random(i,814),
                  core ? Vec{} : unit(base-mark),cast.timer,life);
        });
        if (over) embers(cv,cast,mark+Vec{0,-30},24,420,16,815);
        return;
    }
    case Action::Sweep: {
        // A low wave rolls out along the floor.
        const float front=frontOf(cast);
        for (int i=0;i<26;++i) {
            const bool crest=i<17;
            const float a=cast.half*(crest ? (2*i+1)/17.f-1 : 2*random(i,821)-1)*.97f, q=front*(crest ? .90f+.08f*random(i,822) : .38f+.42f*random(i,822));
            feet[static_cast<std::size_t>(i)]={origin+cast.fan(a)*q,i};
        }
        standing(feet,26,origin.y-4,over,[&](Vec base,int i) {
            const Vec away=unit(base-origin);
            flame(cv,base,i,since+.035f,i<17 ? .15f : .09f,i<17 ? 15+9*random(i,823) : 7+7*random(i,823),i<17 ? 11+4*random(i,824) : 7.f,away*1.8f,cast.timer,life);
        });
        return;
    }
    case Action::Parting: {
        // Smoke and cinders hang between the caster and whoever would follow.
        if (!over) return;
        for (int i=0;i<15;++i) {
            const Vec way=cast.fan(cast.half*(2*random(i,831)-1)*.8f);
            const Vec p=origin+way*(reach*(.16f+.66f*random(i,832))*(.6f+.4f*ease(since/.12f)))+Vec{0,-8-46*random(i,833)};
            puff(cv,p,12+7*random(i,834),(since-.03f*random(i,835))/.38f,i%3 ? Color{94,62,64,255} : Color{150,78,58,255});
        }
        for (int i=0;i<9;++i) {
            const Vec way=cast.fan(cast.half*((2*i+1)/9.f-1)*.8f);
            flame(cv,origin+way*(reach*(.45f+.4f*random(i,836))),i,since+.03f,.08f,16+18*random(i,837),7+4*random(i,838),way,cast.timer,life);
        }
        embers(cv,cast,origin+dir*(reach*.5f)+Vec{0,-24},46,110,20,839);
        return;
    }
    case Action::Lunge: {
        // The breath of a wyrm goes out from both hands. The lane it licks stays alight for a moment.
        for (int i=0;i<14;++i)
            feet[static_cast<std::size_t>(i)]={origin+dir*(54+(reach-66)*(i+.5f)/14)+side*((i%2 ? 1.f : -1.f)*cast.attack.laneWidth*(.60f+.32f*random(i,861))),i};
        standing(feet,14,origin.y-4,over,[&](Vec base,int i) {
            flame(cv,base,i,since+.02f-.05f*i/14,.15f,15+15*random(i,862),7+4*random(i,863),dir,cast.timer,life);
        });
        if (!over) return;
        // It sinks to the floor slowly, but finds its line at once if the foe is above or below.
        flameJet(cv,{origin,dir,hand,cast.attack.laneWidth,reach-along(hand-origin,dir),reach*(.95f-.60f*std::abs(dir.y))},since,
                 1-ease((since-.11f)/(cast.span-.11f)));
        embers(cv,cast,origin+dir*(reach-10)+Vec{0,-12},26,150,12,865);
        return;
    }
    case Action::Upheaval: {
        for (int i=0;i<16;++i) {
            const float a=(i+.5f*random(i,841))*2*pi/16, out=radius*(.60f+.32f*random(i,842));
            feet[static_cast<std::size_t>(i)]={mark+Vec{std::cos(a),std::sin(a)}*out,i};
        }
        standing(feet,16,mark.y-6,over,[&](Vec base,int i) {
            flame(cv,base,i,since+.035f,.11f,17+20*random(i,843),8+4*random(i,844),unit(base-mark),cast.timer,life);
        });
        return;
    }
    case Action::Hammerfall:
        return;
    default:
        break;
    }

    // Flames along the whole fan, or around the ring.
    const bool ring=cast.ring();
    const int count=ring ? 30 : 15;
    for (int i=0;i<count;++i) {
        const float golden=i*.618034f, spread=golden-std::floor(golden);
        const float q=reach*(ring ? .66f+.30f*random(i,650) : .34f+.62f*std::sqrt((i+.5f)/count)), a=cast.half*(ring ? (2*i+1.f)/count-1 : 2*spread-1);
        feet[static_cast<std::size_t>(i)]={origin+cast.fan(a)*q,i};
    }
    standing(feet,count,origin.y-4,over,[&](Vec base,int i) {
        const float out=length(base-origin)/reach;
        const float tall=(13+31*random(i,652)*random(i,656)+(i%4==0 ? 14.f : 0.f))*(ring ? 1.2f : 1.f);
        flame(cv,base,i,since+.035f-.05f*out,.09f+.07f*out,tall,7+7*random(i,653),unit(base-origin),cast.timer,life);
    });
}

} // namespace

void spell(const Canvas& cv, const Battle& battle, Turn turn) {
    if (!castsSpells(battle.character)) return;
    const auto& player=battle.player;
    const auto* attack=attackProfile(player.action,battle.character);
    if (!attack) return;
    // What towers takes longer to fall.
    const float linger=player.action==Action::Rise || attack->blow==Blow::Slam || player.action==Action::Upheaval ? .32f : .20f;
    if (player.timer>=attack->activeEnd+linger) return;
    const bool wizard=battle.character==Character::Wizard;
    const float face=player.facing.x<0 ? -1.f : 1.f, since=player.timer-attack->impact, span=attack->activeEnd+linger-attack->impact;
    // Where the staff or the fingers point as each spell leaves them.
    Vec hand=wizard ? Vec{90,-88} : Vec{60,-64};
    switch (player.action) {
    case Action::Heavy: hand=wizard ? Vec{109,-57} : Vec{54,-78}; break;
    case Action::Lunge: if (!wizard) hand={56,-50}; break;
    case Action::Crosscut: hand=wizard ? Vec{96,-65} : Vec{62,-52}; break;
    case Action::Finisher: hand=wizard ? Vec{103,-51} : Vec{64,-44}; break;
    case Action::Thrust: hand=wizard ? Vec{110,-61} : Vec{68,-67}; break;
    case Action::Parting: hand=wizard ? Vec{84,-88} : Vec{52,-66}; break;
    case Action::Whirl: hand=wizard ? Vec{78,-108} : Vec{50,-72}; break;
    default: break;
    }
    const Vec origin=player.position-player.aim*std::min(0.f,swingTravel(*attack,player.timer));
    const Cast cast{*attack,player.action,origin,player.aim,{-player.aim.y,player.aim.x},battle.mark,player.position+Vec{hand.x*face,hand.y},
        attack->cone<=-1 ? pi : std::acos(attack->cone),player.timer,since,span,since/span,
        ease(player.timer/attack->impact),player.timer>=attack->impact,player.action==Action::Crosscut || player.action==Action::Finisher};
    if (turn==Turn::Floor) wizard ? frostFloor(cv,cast) : fireFloor(cv,cast);
    // What towers hides the foe it strikes but never the caster, unless it stands well in front of them.
    // Only what falls from the sky is seen before it lands.
    const bool nearer=cast.heart().y>player.position.y+14;
    if (turn==(nearer ? Turn::Front : Turn::Behind) && (cast.released || attack->blow==Blow::Slam)) wizard ? frostTower(cv,cast) : fireTower(cv,cast);
    if (cast.released && turn!=Turn::Behind) wizard ? frostAir(cv,cast,turn==Turn::Front) : fireAir(cv,cast,turn==Turn::Front);
}

} // namespace tideward::drawing
