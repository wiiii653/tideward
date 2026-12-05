#include "view_draw.hpp"

// Hero executions. A combo finisher kill stores an execution id on the enemy; everything here
// is a pure function of that id and the body's fall clock (0 to 0.7 s), so a corpse keeps its
// final arrangement and replays, slow motion and captures all see the same frame.
//
// The dying figure is drawn upright into a scratch texture, then copied back as rotated, cut
// pieces. Fountains, chunks and pools follow closed-form arcs instead of simulated particles.
namespace tideward::drawing {

Stage stage;

namespace {

constexpr float footX=128, footY=224, scratchSize=256;
constexpr float gravity=1150;

enum Move { Headsman=1, WaistCleave, RoyalVerdict, CrownedSeverance, ArcRend, FrostShatter, AshPillar, PyreBurst };

float span(float t, float from, float to) { return std::clamp((t-from)/(to-from),0.f,1.f); }
float accelerate(float t) { return t*t; }

Vec turn(Vec v, float degrees) {
    const float a=degrees*pi/180, c=std::cos(a), s=std::sin(a);
    return {v.x*c-v.y*s,v.x*s+v.y*c};
}

Color tint(Color c, Uint8 a) { return alpha(c,static_cast<Uint8>(c.a*a/255)); }

struct Scene {
    const Canvas& cv;
    Vec feet;
    float t, away, s;
    bool gore, blood;
    int seed;
    Color drop, dark, pool;

    float neck() const { return 60*s; }
    float waist() const { return 38*s; }
    float crown() const { return 112*s; }
};

// Height above the launch point is vz*a - g*a*a/2; the arc ends when it has dropped `drop`.
float landing(float vz, float drop) { return (vz+std::sqrt(vz*vz+2*gravity*drop))/gravity; }

Vec flight(float age, Vec drift, float vz, float drop) {
    const float a=std::clamp(age,0.f,landing(vz,drop));
    return drift*a+Vec{0,-(vz*a-.5f*gravity*a*a)};
}

bool drawPosed(const Canvas& cv, const Fighter& actor, int style, bool gore, float size) {
    if (!stage.target || !stage.scratch || SDL_SetRenderTarget(cv.r,stage.scratch)!=0) return false;
    SDL_RenderSetScale(cv.r,stage.scale,stage.scale);
    SDL_SetRenderDrawColor(cv.r,0,0,0,0);
    SDL_RenderClear(cv.r);
    Fighter posed=actor;
    posed.health=1;
    posed.action=Action::Stagger;
    posed.previousAction=Action::Idle;
    posed.timer=0;
    posed.flash=posed.impactFlash=posed.fall=posed.pace=0;
    posed.charged=false;
    posed.execution=0;
    Canvas paper{cv.r,Vec{footX,footY}-actor.position,cv.accessible,cv.reduceFlashes};
    paper.posing=true;
    figure(paper,posed,style,gore,size,false);
    SDL_SetRenderTarget(cv.r,stage.target);
    SDL_RenderSetScale(cv.r,stage.scale,stage.scale);
    return true;
}

// Copy a rectangle of the posed figure (scratch units, feet at footX/footY) back to the arena.
void piece(const Scene& sc, SDL_FRect from, Vec offset, float angle, Vec pivot,
           Color mod={255,255,255,255}, float grow=1, Color sheen={0,0,0,0}) {
    const float k=stage.scale;
    const SDL_Rect source{static_cast<int>(std::round(from.x*k)),static_cast<int>(std::round(from.y*k)),
                          static_cast<int>(std::round(from.w*k)),static_cast<int>(std::round(from.h*k))};
    if (source.w<=0 || source.h<=0 || mod.a==0) return;
    const SDL_FRect to{sc.feet.x+offset.x+(from.x-footX)*grow+sc.cv.shift.x,
                       sc.feet.y+offset.y+(from.y-footY)*grow+sc.cv.shift.y,from.w*grow,from.h*grow};
    const SDL_FPoint center{(pivot.x-from.x)*grow,(pivot.y-from.y)*grow};
    SDL_SetTextureColorMod(stage.scratch,mod.r,mod.g,mod.b);
    SDL_SetTextureAlphaMod(stage.scratch,mod.a);
    SDL_RenderCopyExF(sc.cv.r,stage.scratch,&source,&to,angle,&center,SDL_FLIP_NONE);
    if (sheen.a>0) {
        // An additive pass brightens the piece toward the sheen color: ice, heat or lightning.
        SDL_SetTextureBlendMode(stage.scratch,SDL_BLENDMODE_ADD);
        SDL_SetTextureColorMod(stage.scratch,sheen.r,sheen.g,sheen.b);
        SDL_SetTextureAlphaMod(stage.scratch,sheen.a);
        SDL_RenderCopyExF(sc.cv.r,stage.scratch,&source,&to,angle,&center,SDL_FLIP_NONE);
        SDL_SetTextureBlendMode(stage.scratch,SDL_BLENDMODE_BLEND);
    }
    SDL_SetTextureColorMod(stage.scratch,255,255,255);
    SDL_SetTextureAlphaMod(stage.scratch,255);
}

SDL_FRect whole() { return {0,0,scratchSize,scratchSize}; }
SDL_FRect above(float y) { return {0,0,scratchSize,footY-y}; }
SDL_FRect below(float y) { return {0,footY-y,scratchSize,scratchSize-(footY-y)}; }

// A pumping stream of droplets that stops where it meets the floor.
void stream(const Scene& sc, Vec origin, Vec direction, float from, float to, int count, float speed, float lift,
            int salt, float size=4) {
    for (int i=0;i<count;++i) {
        const float emit=from+(to-from)*(i+random(i,salt)*.7f)/count;
        const float age=sc.t-emit;
        if (age<0) continue;
        const float push=speed*(.45f+.95f*random(i,salt+1));
        const Vec v=direction*push+Vec{(random(i,salt+2)-.5f)*speed*.55f,0};
        const float rise=lift*(.55f+.9f*random(i,salt+3));
        const float r=size*(.6f+.8f*random(i,salt+5));
        const float floor=sc.feet.y+4+random(i,salt+4)*14;
        // Solve origin.y + (v.y-rise)*a + g'*a*a/2 = floor for the landing time.
        const float g=gravity*.55f, b=v.y-rise, c=origin.y-floor;
        const float land=(-b+std::sqrt(std::max(0.f,b*b-2*g*c)))/g;
        if (age>=land) {
            if (!sc.gore && sc.blood) continue;
            const float x=origin.x+v.x*land;
            sc.cv.disk({x,floor},r*1.1f,r*.42f,i%3 ? sc.pool : sc.dark);
            continue;
        }
        const Vec p=origin+Vec{v.x*age,b*age+.5f*g*age*age};
        sc.cv.rect(std::round(p.x-r*.5f),std::round(p.y-r*.5f),r,r,i%3 ? sc.drop : sc.dark);
    }
}

void shadow(const Scene& sc, Vec at, float width) {
    sc.cv.disk(at+Vec{0,3},width*sc.s,9*sc.s,alpha(outline,120));
}

void pool(const Scene& sc, Vec at, float radius, float growth) {
    if (growth<=0) return;
    // Overlapping lobes make an irregular stain; a darker core and a small glint read as wet.
    const float r=radius*1.4f*growth;
    for (int i=0;i<7;++i) {
        const float a=(i+random(i,sc.seed))*(2*pi/7);
        const float d=r*(.45f+.55f*random(i,sc.seed+1));
        const float lobe=r*(.18f+.3f*random(i,sc.seed+2));
        sc.cv.disk(at+Vec{std::cos(a)*d,std::sin(a)*d*.36f},lobe,lobe*.4f,tint(sc.pool,225));
    }
    sc.cv.disk(at,r*.58f,r*.22f,tint(sc.pool,235));
    sc.cv.disk(at+Vec{-r*.12f,0},r*.36f,r*.12f,tint(sc.dark,210));
    if (sc.gore && sc.blood) sc.cv.rect(std::round(at.x+r*.2f),std::round(at.y-2),4,2,alpha(Color{226,92,104,255},170));
}

// Tumbling chunks that land and stay.
void chunks(const Scene& sc, Vec origin, float height, float start, int count, float speed, int salt,
            Color fill, Color edge, float size) {
    const float age=sc.t-start;
    if (age<0) return;
    for (int i=0;i<count;++i) {
        const float a=random(i,salt)*2*pi;
        const Vec drift=Vec{std::cos(a)*speed*(.4f+random(i,salt+1)),std::sin(a)*speed*.35f*(.4f+random(i,salt+2))}
                        +Vec{sc.away*speed*.45f,0};
        const float vz=140+170*random(i,salt+3);
        const float lift=height*(.7f+.3f*random(i,salt+6));
        const Vec p=origin+Vec{0,-lift}+flight(age,drift,vz,lift);
        const float landed=std::min(age,landing(vz,lift));
        const float spin=landed*(random(i,salt+4)-.5f)*22;
        const float r=size*(.6f+.7f*random(i,salt+5));
        const Vec u{std::cos(spin),std::sin(spin)}, w{-u.y,u.x};
        sc.cv.polygon({p+u*r,p+w*(r*.7f),p-u*(r*.8f),p-w*(r*.6f)},edge);
        sc.cv.polygon({p+u*(r*.7f),p+w*(r*.45f),p-u*(r*.55f),p-w*(r*.35f)},fill);
    }
}

void puffs(const Scene& sc, Vec origin, float from, int count, Color c, float rise, int salt) {
    for (int i=0;i<count;++i) {
        const float age=sc.t-from-i*.04f;
        if (age<0) continue;
        const float f=std::min(1.f,age/.5f);
        const Vec p=origin+Vec{(random(i,salt)-.5f)*40*sc.s+sc.away*10*f,-rise*f-random(i,salt+1)*20};
        const float r=(5+9*f)*sc.s;
        sc.cv.disk(p,r,r*.8f,tint(c,static_cast<Uint8>(150*(1-f))));
    }
}

void embers(const Scene& sc, Vec origin, float from, float to, int count, int salt) {
    for (int i=0;i<count;++i) {
        const float age=sc.t-from-(to-from)*random(i,salt);
        if (age<0 || age>.45f) continue;
        const Vec p=origin+Vec{(random(i,salt+1)-.5f)*44*sc.s+std::sin(age*14+i)*5,-age*(70+90*random(i,salt+2))};
        sc.cv.rect(std::round(p.x),std::round(p.y),2,2,i%2 ? fireCore : fireGold);
    }
}

void bolt(const Scene& sc, Vec target, float strength, int salt) {
    if (strength<=0) return;
    const int flicker=static_cast<int>(sc.t*40);
    const float glow=sc.cv.reduceFlashes ? .45f : 1.f;
    Vec previous=target+Vec{(random(flicker,salt)-.5f)*30,-300};
    sc.cv.glow(target,60*strength,30*strength,alpha(frostAccent,static_cast<Uint8>(140*strength*glow)));
    for (int i=1;i<=9;++i) {
        const float f=i/9.f;
        const Vec next=interpolate(target+Vec{0,-300},target,f)
            +Vec{i<9 ? (random(i+flicker*13,salt+1)-.5f)*34 : 0,0};
        sc.cv.segment(previous,next,5*strength,alpha(frostAccent,static_cast<Uint8>(200*strength*glow)));
        sc.cv.segment(previous,next,2,alpha(cream,static_cast<Uint8>(255*strength)));
        previous=next;
    }
}

void skeleton(const Scene& sc, float strength) {
    if (strength<=0) return;
    const Color b=alpha(bone,static_cast<Uint8>(235*strength));
    const auto at=[&](float x,float y) { return sc.feet+Vec{x*sc.s,y*sc.s}; };
    sc.cv.disk(at(0,-74),9*sc.s,10*sc.s,b);
    sc.cv.rect(at(-5,-77).x,at(-5,-77).y,3*sc.s,3*sc.s,outline);
    sc.cv.rect(at(2,-77).x,at(2,-77).y,3*sc.s,3*sc.s,outline);
    sc.cv.segment(at(0,-64),at(0,-30),3*sc.s,b);
    for (int i=0;i<4;++i) {
        const float y=-58+i*6.f;
        sc.cv.segment(at(-10+i,y),at(10-i,y),1.8f*sc.s,b);
    }
    sc.cv.segment(at(-8,-30),at(8,-30),3*sc.s,b);
    for (float side : {-1.f,1.f}) {
        sc.cv.segment(at(6*side,-30),at(8*side,-1),2.4f*sc.s,b);
        sc.cv.segment(at(11*side,-60),at(17*side,-38),2.2f*sc.s,b);
    }
}

void goldCross(const Scene& sc, Vec center, float strength) {
    if (strength<=0) return;
    const Color gold{255,199,105,255};
    for (float side : {-1.f,1.f}) {
        const Vec d=Vec{side*.75f,-.66f}*46.f;
        sc.cv.segment(center-d,center+d,7*strength,alpha(gold,static_cast<Uint8>(190*strength)));
        sc.cv.segment(center-d*.9f,center+d*.9f,2,alpha(cream,static_cast<Uint8>(255*strength)));
    }
    const float ring=30+60*(1-strength);
    sc.cv.disk(center+Vec{0,30*sc.s},ring,ring*.4f,alpha(gold,static_cast<Uint8>(200*strength)),false);
}

void flameTongues(const Scene& sc, float strength) {
    if (strength<=0) return;
    for (int i=0;i<5;++i) {
        const float x=sc.feet.x+(i-2)*9*sc.s;
        const float lick=(40+30*random(i,sc.seed+7))*sc.s*(.7f+.3f*std::sin(sc.t*50+i*1.7f));
        const float sway=std::sin(sc.t*36+i)*6;
        sc.cv.polygon({{x-7*sc.s,sc.feet.y},{x+sway,sc.feet.y-lick},{x+7*sc.s,sc.feet.y}},alpha(fireGold,static_cast<Uint8>(170*strength)));
        sc.cv.polygon({{x-3*sc.s,sc.feet.y},{x+sway*.6f,sc.feet.y-lick*.6f},{x+3*sc.s,sc.feet.y}},alpha(fireCore,static_cast<Uint8>(210*strength)));
    }
}

void flamePillar(const Scene& sc, float strength, float height) {
    if (strength<=0) return;
    const float wave=std::sin(sc.t*70)*.12f+1;
    const float w=24*sc.s*wave, top=sc.feet.y-height;
    sc.cv.glow(sc.feet+Vec{0,-height*.4f},60*sc.s,height*.6f,alpha(fireGold,static_cast<Uint8>(110*strength)));
    sc.cv.polygon({{sc.feet.x-w,sc.feet.y},{sc.feet.x-w*.55f,top},{sc.feet.x+w*.55f,top},{sc.feet.x+w,sc.feet.y}},
                  alpha(fireRed,static_cast<Uint8>(150*strength)));
    sc.cv.polygon({{sc.feet.x-w*.55f,sc.feet.y},{sc.feet.x-w*.2f,top+20},{sc.feet.x+w*.2f,top+20},{sc.feet.x+w*.55f,sc.feet.y}},
                  alpha(fireGold,static_cast<Uint8>(190*strength)));
    sc.cv.polygon({{sc.feet.x-w*.22f,sc.feet.y},{sc.feet.x,top+46},{sc.feet.x+w*.22f,sc.feet.y}},
                  alpha(fireCore,static_cast<Uint8>(230*strength)));
}

void iceCrust(const Scene& sc, float growth) {
    if (growth<=0) return;
    const Vec middle=sc.feet+Vec{0,-48*sc.s};
    for (int i=0;i<11;++i) {
        const float a=i*(2*pi/11)+random(i,sc.seed)*.3f;
        const Vec d{std::cos(a)*.62f,std::sin(a)};
        const Vec root=middle+d*(30*sc.s);
        const Vec tip=middle+d*((30+(10+12*random(i,sc.seed+1))*growth)*sc.s);
        const Vec side=Vec{-d.y,d.x}*(5*sc.s);
        sc.cv.polygon({root-side,tip,root+side},Color{214,240,255,220});
        sc.cv.line(root,tip,cream);
    }
}

void bloodlessSparks(const Scene& sc, Vec origin, float from, float to, Color hue, int salt) {
    Scene sparks=sc;
    sparks.drop=hue;
    sparks.dark=cream;
    stream(sparks,origin,{sc.away,-.4f},from,to,22,150,120,salt,2);
}

void headsman(const Scene& sc, bool severed) {
    const float t=sc.t;
    const float kneel=8*sc.s*ease(span(t,.06,.3));
    const float topple=sc.away*88*ease(span(t,.32,.62));
    const Vec feetPivot{footX,footY};
    const Vec neck=sc.feet+Vec{0,kneel}+turn({0,-sc.neck()},topple);
    shadow(sc,sc.feet+Vec{sc.away*30*ease(span(t,.32,.62)),0},30+20*ease(span(t,.32,.62)));
    if (!severed) {
        piece(sc,whole(),{0,kneel},topple,feetPivot);
        bloodlessSparks(sc,neck,0,.3f,amber,301);
        return;
    }
    pool(sc,sc.feet+Vec{sc.away*44*ease(span(t,.32,.62)),3},26*sc.s,ease(span(t,.18,.7)));
    const float vz=230, drop=sc.neck()-6;
    const float land=landing(vz,drop);
    const Vec headOffset=flight(t,{sc.away*150,0},vz,drop)+Vec{sc.away*14*std::max(0.f,t-land),0};
    pool(sc,sc.feet+Vec{headOffset.x,4},10*sc.s,span(t,land,land+.15f));
    piece(sc,below(sc.neck()),{0,kneel},topple,feetPivot);
    piece(sc,above(sc.neck()),headOffset,sc.away*760*std::min(t,land)+sc.away*60*std::max(0.f,t-land),
          {footX,footY-sc.neck()-14*sc.s});
    stream(sc,neck,turn({0,-1},topple)+Vec{sc.away*.25f,0},0,.6f,64,80,220,311,5);
    stream(sc,neck,{-sc.away*.4f,-.2f},.02f,.45f,30,70,110,313,3);
    stream(sc,sc.feet+Vec{headOffset.x,headOffset.y-sc.neck()},{sc.away,0},0,std::min(t,land),16,20,10,315,3);
    chunks(sc,sc.feet,sc.neck(),0,5,80,317,Color{168,58,74,255},sc.dark,4*sc.s);
}

void waistCleave(const Scene& sc, bool severed) {
    const float t=sc.t;
    const float slash=1-span(t,0,.1f);
    if (slash>0) {
        const Vec y=sc.feet+Vec{0,-sc.waist()};
        sc.cv.segment(y-Vec{56,6},y+Vec{56,-2},4*slash,alpha(cream,static_cast<Uint8>(255*slash)));
    }
    if (!severed) {
        const float fold=ease(span(t,.04,.3));
        const float fall=accelerate(span(t,.3,.58));
        piece(sc,whole(),{sc.away*16*fold,0},sc.away*(18*fold+70*fall),{footX,footY});
        bloodlessSparks(sc,sc.feet+Vec{0,-sc.waist()},0,.25f,cream,331);
        return;
    }
    const float slide=ease(span(t,.02,.28));
    const float drop=accelerate(span(t,.26,.52));
    const Vec upper{sc.away*30*slide,-5*std::sin(pi*slide)+sc.waist()*.86f*drop};
    const float upperAngle=sc.away*82*drop;
    const float fold=ease(span(t,.42,.66));
    const float lowerAngle=-sc.away*84*fold;
    shadow(sc,sc.feet,30);
    pool(sc,sc.feet+Vec{-sc.away*14*fold,3},22*sc.s,ease(span(t,.1,.7)));
    pool(sc,sc.feet+Vec{sc.away*44,4},20*sc.s,ease(span(t,.45,.7)));
    piece(sc,below(sc.waist()),{0,0},lowerAngle,{footX,footY});
    piece(sc,above(sc.waist()),upper,upperAngle,{footX,footY-sc.waist()});
    const Vec stump=sc.feet+turn({0,-sc.waist()},lowerAngle);
    stream(sc,stump,turn({0,-1},lowerAngle),.03f,.6f,56,60,200,341,5);
    stream(sc,sc.feet+Vec{0,-sc.waist()}+upper,{sc.away,-.25f},.02f,.3f,40,180,50,343);
    stream(sc,sc.feet+Vec{0,-sc.waist()},{-sc.away,-.25f},.02f,.22f,24,140,50,345);
    chunks(sc,sc.feet+Vec{sc.away*18,0},sc.waist(),.08f,9,80,347,Color{168,58,74,255},sc.dark,5.5f*sc.s);
}

void royalVerdict(const Scene& sc, bool gore) {
    const float t=sc.t;
    const Color gold{255,199,105,255};
    const float lift=ease(span(t,0,.16));
    const float fling=span(t,.22,.6);
    const Vec offset{sc.away*92*ease(fling),-16*sc.s*lift*(1-fling)-30*std::sin(pi*fling)+14*sc.s*ease(fling)};
    const float angle=-sc.away*8*lift*(1-fling)+sc.away*96*ease(fling);
    const Vec chest=sc.feet+offset+Vec{0,-44*sc.s};
    const float streak=1-span(t,.18,.32);
    if (streak>0) {
        sc.cv.segment(chest-Vec{sc.away*64,-6},chest+Vec{sc.away*58,-2},7*streak,alpha(gold,static_cast<Uint8>(200*streak)));
        sc.cv.segment(chest-Vec{sc.away*64,-6},chest+Vec{sc.away*58,-2},2,alpha(cream,static_cast<Uint8>(255*streak)));
    }
    shadow(sc,sc.feet+Vec{offset.x,0},30+16*ease(fling));
    if (gore) pool(sc,sc.feet+Vec{sc.away*96,4},25*sc.s,ease(span(t,.5,.7)));
    piece(sc,whole(),offset,angle,{footX,footY-40*sc.s});
    if (gore) {
        stream(sc,chest+Vec{sc.away*10,0},{sc.away,-.35f},0,.26f,50,190,80,351,5);
        stream(sc,chest,{sc.away*.3f,.1f},.22f,.6f,30,30,10,353,3);
        chunks(sc,sc.feet,44*sc.s,.04f,4,110,357,Color{168,58,74,255},sc.dark,4*sc.s);
    } else {
        Scene sparks=sc;
        sparks.drop=gold;
        sparks.dark=cream;
        stream(sparks,chest+Vec{sc.away*10,0},{sc.away,-.35f},0,.24f,24,170,70,351,2);
    }
}

void crownedSeverance(const Scene& sc, bool severed) {
    const float t=sc.t;
    goldCross(sc,sc.feet+Vec{0,-58*sc.s},1-span(t,0,.32));
    const float kneel=11*sc.s*ease(span(t,.04,.25));
    const float fall=-sc.away*86*accelerate(span(t,.34,.6));
    shadow(sc,sc.feet+Vec{-sc.away*30*accelerate(span(t,.34,.6)),0},30+18*accelerate(span(t,.34,.6)));
    if (!severed) {
        piece(sc,whole(),{0,kneel},fall,{footX,footY});
        Scene sparks=sc;
        sparks.drop=Color{255,199,105,255};
        sparks.dark=cream;
        stream(sparks,sc.feet+Vec{0,-sc.neck()},{0,-1},0,.3f,24,40,220,361,2);
        return;
    }
    const float vz=300, drop=sc.neck()-6;
    const float land=landing(vz,drop);
    const Vec head=flight(t,{-sc.away*26,0},vz,drop);
    pool(sc,sc.feet+Vec{-sc.away*40*accelerate(span(t,.34,.6)),3},25*sc.s,ease(span(t,.12,.7)));
    pool(sc,sc.feet+Vec{head.x,4},9*sc.s,span(t,land,land+.12f));
    piece(sc,below(sc.neck()),{0,kneel},fall,{footX,footY});
    piece(sc,above(sc.neck()),head,-sc.away*1080*std::min(t,land),{footX,footY-sc.neck()-14*sc.s});
    const Vec neck=sc.feet+Vec{0,kneel}+turn({0,-sc.neck()},fall);
    stream(sc,neck,turn({-.35f,-1},fall),0,.55f,44,70,240,371,5);
    stream(sc,neck,turn({.35f,-1},fall),.04f,.55f,44,70,240,373,5);
    chunks(sc,sc.feet,sc.neck(),0,4,60,375,Color{168,58,74,255},sc.dark,4*sc.s);
}

void arcRend(const Scene& sc, bool severed) {
    const float t=sc.t;
    bolt(sc,sc.feet+Vec{0,-sc.crown()*.7f},1-span(t,.06,.22),381);
    const float char_=ease(span(t,0,.16));
    const Color burnt=blend(Color{255,255,255,255},Color{78,68,82,255},char_);
    const Color crackle=alpha(Color{150,210,255,255},static_cast<Uint8>(255*(1-span(t,.04,.2))*(sc.cv.reduceFlashes ? .4f : 1.f)));
    const float fall=accelerate(span(t,.12,.58));
    shadow(sc,sc.feet,30+24*fall);
    if (!severed) {
        piece(sc,whole(),{0,0},sc.away*86*fall,{footX,footY},burnt,1,crackle);
    } else {
        piece(sc,{0,0,footX,scratchSize},{-6*fall,0},-82*fall,{footX,footY},burnt,1,crackle);
        piece(sc,{footX,0,footX,scratchSize},{6*fall,0},82*fall,{footX,footY},burnt,1,crackle);
        if (sc.blood) {
            pool(sc,sc.feet+Vec{0,3},20*sc.s,ease(span(t,.2,.7)));
            chunks(sc,sc.feet,40*sc.s,.16f,6,60,387,Color{150,52,62,255},sc.dark,4.5f*sc.s);
            stream(sc,sc.feet+Vec{0,-30*sc.s},{0,-1},.12f,.5f,40,90,150,385,4);
        }
    }
    const float seam=1-span(t,.12,.46);
    if (seam>0) {
        const int flicker=static_cast<int>(t*45);
        Vec previous=sc.feet;
        for (int i=1;i<=7;++i) {
            const Vec next=sc.feet+Vec{(random(i+flicker*7,389)-.5f)*16*(severed ? 1+fall*3 : 1),-sc.crown()*i/7.f};
            sc.cv.segment(previous,next,2,alpha(i%2 ? frostAccent : cream,static_cast<Uint8>(255*seam)));
            previous=next;
        }
    }
    puffs(sc,sc.feet+Vec{0,-30*sc.s},.1f,6,Color{96,96,104,255},70,391);
}

void frostShatter(const Scene& sc, bool gore) {
    const float t=sc.t;
    constexpr float burst=.24f;
    const Color ice{158,212,255,255};
    if (t<burst) {
        shadow(sc,sc.feet,30);
        const float freeze=ease(span(t,0,.16));
        piece(sc,whole(),{0,0},0,{footX,footY},blend(Color{255,255,255,255},ice,freeze),1,
              alpha(Color{120,190,255,255},static_cast<Uint8>(200*freeze)));
        iceCrust(sc,freeze);
        sc.cv.glow(sc.feet+Vec{0,-48*sc.s},60*sc.s,50*sc.s,alpha(frostAccent,static_cast<Uint8>(90*freeze)));
        return;
    }
    const float age=t-burst;
    const float ring=span(age,0,.2);
    if (ring<1) {
        sc.cv.disk(sc.feet+Vec{0,-40*sc.s},20+90*ring,(20+90*ring)*.6f,alpha(cream,static_cast<Uint8>(220*(1-ring))),false);
        if (!sc.cv.reduceFlashes) sc.cv.glow(sc.feet+Vec{0,-48*sc.s},80*(1-ring),60*(1-ring),alpha(cream,static_cast<Uint8>(200*(1-ring))));
    }
    constexpr int columns=3, rows=4;
    const float cellW=26*sc.s, cellH=28*sc.s;
    const float left=footX-cellW*columns*.5f, top=footY-cellH*rows;
    for (int row=0;row<rows;++row) {
        for (int column=0;column<columns;++column) {
            const int i=row*columns+column;
            const SDL_FRect cell{left+column*cellW,top+row*cellH,cellW,cellH};
            const Vec middle{cell.x+cellW*.5f,cell.y+cellH*.5f};
            const Vec out=unit(middle-Vec{footX,footY-50*sc.s}+Vec{.01f,0});
            const float height=footY-middle.y;
            const Vec drift=Vec{out.x*(70+90*random(i,401)),out.y*20}+Vec{sc.away*55,0};
            const float vz=120+150*random(i,403)-out.y*60;
            const float land=landing(vz,height-4);
            const float spin=(random(i,405)-.5f)*1400*std::min(age,land);
            piece(sc,cell,flight(age,drift,vz,height-4),spin,middle,ice,1,Color{110,170,230,190});
        }
    }
    Scene shards=sc;
    shards.dark=Color{214,240,255,255};
    chunks(shards,sc.feet,50*sc.s,burst,8,90,409,Color{214,240,255,255},Color{120,170,220,255},3.5f*sc.s);
    if (gore && sc.blood) {
        chunks(sc,sc.feet,44*sc.s,burst,6,80,411,Color{204,92,112,255},bloodDark,3.5f*sc.s);
        pool(sc,sc.feet+Vec{sc.away*20,3},14*sc.s,ease(span(t,.35,.7)));
    }
}

void ashPillar(const Scene& sc) {
    const float t=sc.t;
    const float rise=ease(span(t,0,.06))*(1-span(t,.44,.58));
    const float scorch=ease(span(t,.04,.26));
    sc.cv.disk(sc.feet+Vec{0,3},30*sc.s*scorch,10*sc.s*scorch,alpha(outline,150));
    const Color ash{58,44,40,255};
    const Color burnt=blend(Color{255,255,255,255},ash,scorch);
    flamePillar(sc,rise,170*sc.s);
    if (t<.38f) {
        shadow(sc,sc.feet,30);
        piece(sc,whole(),{0,0},0,{footX,footY},burnt,1,alpha(Color{255,120,40,255},static_cast<Uint8>(200*rise*(1-scorch*.6f))));
    } else {
        constexpr int strips=7;
        const float top=footY-sc.crown(), h=(footY-top)/strips;
        for (int k=0;k<strips;++k) {
            const float start=.38f+k*.026f;
            const float f=ease(span(t,start,start+.2f));
            const float y=top+k*h;
            const float sink=(footY-y-h)*f*.9f;
            piece(sc,{0,y,scratchSize,h+1},{(random(k,421)-.5f)*10*f,sink},0,{footX,y},
                  Color{ash.r,ash.g,ash.b,static_cast<Uint8>(255*(1-f))});
        }
    }
    const float pile=ease(span(t,.4,.7));
    sc.cv.disk(sc.feet+Vec{0,1},24*sc.s*pile,8*sc.s*pile,Color{74,64,60,255});
    sc.cv.disk(sc.feet+Vec{-3,-1},14*sc.s*pile,4*sc.s*pile,Color{112,98,88,255});
    flameTongues(sc,rise);
    const float xray=span(t,.14,.2)*(1-span(t,.38,.44));
    if (xray>0 && (static_cast<int>(t*40)%3!=0 || sc.cv.reduceFlashes)) skeleton(sc,xray);
    embers(sc,sc.feet+Vec{0,-20*sc.s},.05f,.7f,26,431);
    puffs(sc,sc.feet+Vec{0,-60*sc.s},.3f,5,Color{70,62,60,255},60,433);
}

void pyreBurst(const Scene& sc, bool gore) {
    const float t=sc.t;
    constexpr float burst=.22f;
    if (t<burst) {
        const float swell=ease(span(t,.02,burst));
        const float jitter=std::sin(t*95)*1.5f*swell;
        const float heat=.5f+.5f*std::sin(t*60);
        const Color glow=blend(Color{255,255,255,255},blend(Color{255,170,110,255},fireCore,heat),swell);
        shadow(sc,sc.feet,30+6*swell);
        piece(sc,whole(),{jitter,0},0,{footX,footY},glow,1+.2f*swell,
              alpha(Color{255,140,60,255},static_cast<Uint8>(230*swell*(.6f+.4f*heat))));
        for (int i=0;i<6;++i) {
            const float a=random(i,441)*2*pi;
            const Vec from=sc.feet+Vec{0,-50*sc.s};
            sc.cv.segment(from,from+Vec{std::cos(a),std::sin(a)*1.4f}*(30*sc.s*swell),2,alpha(fireCore,static_cast<Uint8>(255*swell)));
        }
        sc.cv.glow(sc.feet+Vec{0,-50*sc.s},70*sc.s*swell,60*sc.s*swell,alpha(fireGold,static_cast<Uint8>(140*swell)));
        return;
    }
    const float age=t-burst;
    const float ring=span(age,0,.3);
    sc.cv.disk(sc.feet+Vec{0,3},34*sc.s,11*sc.s,alpha(outline,static_cast<Uint8>(170*std::min(1.f,age*8))));
    if (ring<1) {
        const float r=26+120*ease(ring);
        sc.cv.disk(sc.feet,r,r*.38f,alpha(fireGold,static_cast<Uint8>(240*(1-ring))),false);
        sc.cv.disk(sc.feet,r*.86f,r*.32f,alpha(fireRed,static_cast<Uint8>(200*(1-ring))),false);
        if (!sc.cv.reduceFlashes) sc.cv.glow(sc.feet+Vec{0,-40*sc.s},120*(1-ring),70*(1-ring),alpha(fireCore,static_cast<Uint8>(220*(1-ring))));
    }
    const Color flesh=gore && sc.blood ? Color{214,104,86,255} : Color{70,52,46,255};
    constexpr int columns=3, rows=3;
    const float cellW=28*sc.s, cellH=36*sc.s;
    const float left=footX-cellW*columns*.5f, top=footY-cellH*rows;
    for (int row=0;row<rows;++row) {
        for (int column=0;column<columns;++column) {
            const int i=row*columns+column;
            const SDL_FRect cell{left+column*cellW,top+row*cellH,cellW,cellH};
            const Vec middle{cell.x+cellW*.5f,cell.y+cellH*.5f};
            const Vec out=unit(middle-Vec{footX,footY-50*sc.s}+Vec{.01f,0});
            const float height=footY-middle.y;
            const Vec drift=Vec{out.x*(150+120*random(i,451)),out.y*40};
            const float vz=200+140*random(i,453);
            const float land=landing(vz,height-4);
            const Vec offset=flight(age,drift,vz,height-4);
            const Vec at=sc.feet+offset+Vec{middle.x-footX,middle.y-footY};
            const float burn=1-span(age,land,land+.3f)*.6f;
            sc.cv.glow(at,16*sc.s*burn,12*sc.s*burn,alpha(fireGold,static_cast<Uint8>(150*burn)));
            piece(sc,cell,offset,(random(i,455)-.5f)*1600*std::min(age,land),middle,flesh);
        }
    }
    embers(sc,sc.feet+Vec{0,-10},burst,.7f,30,457);
    if (gore && sc.blood) {
        stream(sc,sc.feet+Vec{0,-50*sc.s},{0,-.3f},burst,burst+.08f,60,230,170,459,5);
        chunks(sc,sc.feet,50*sc.s,burst,12,160,461,Color{168,58,74,255},sc.dark,5.5f*sc.s);
        pool(sc,sc.feet+Vec{0,3},26*sc.s,ease(span(t,.3,.7)));
    } else {
        chunks(sc,sc.feet,50*sc.s,burst,8,150,461,Color{60,48,44,255},outline,4*sc.s);
    }
}

bool boss(int style) {
    return style==5 || style==6 || style==7 || style==wardenStyle || style==drakeStyle;
}

Scene scene(const Canvas& cv, const Fighter& actor, int style, bool gore, float size, float t) {
    const float away=std::abs(actor.recoil.x)>.05f ? std::copysign(1.f,actor.recoil.x) : (actor.facing.x<0 ? 1.f : -1.f);
    const bool bleeding=bleeds(style);
    const bool red=gore && bleeding;
    const Color brine{126,224,214,255};
    return {cv,actor.position,t,away,figureScale(style)*size,gore,bleeding,
            static_cast<int>(actor.position.x*7+actor.position.y*13),
            red ? drawing::blood : brine, red ? bloodDark : Color{70,140,150,255},
            red ? Color{120,16,34,255} : Color{60,92,100,150}};
}

// Bosses keep their own death pose; the hero's element and a boss-specific burst play over it.
void bossExecution(const Scene& sc, int move, int style) {
    const float t=sc.t;
    const Vec chest=sc.feet+Vec{0,-60*sc.s};
    const int hero=(move-1)/2;
    if (hero==0 || hero==1) {
        if (hero==1) goldCross(sc,chest,1-span(t,0,.32));
        const float slash=1-span(t,0,.14);
        if (slash>0) sc.cv.segment(chest+Vec{-sc.away*70,-40},chest+Vec{sc.away*70,40},6*slash,alpha(cream,static_cast<Uint8>(255*slash)));
    } else if (hero==2) {
        bolt(sc,chest,1-span(t,.06,.26),501);
        if (move==FrostShatter) iceCrust(sc,1-span(t,.2,.5));
    } else {
        flamePillar(sc,ease(span(t,0,.06))*(1-span(t,.36,.5)),220*sc.s);
        embers(sc,sc.feet+Vec{0,-30*sc.s},0,.7f,24,503);
    }
    if (style==5 || style==wardenStyle) {
        // Armor bursts off the Regent and the Warden.
        chunks(sc,sc.feet,70*sc.s,.02f,10,120,511,Color{176,186,196,255},outline,6*sc.s);
        if (sc.gore) stream(sc,chest,{sc.away,-.5f},0,.4f,26,120,140,513);
    } else if (style==7) {
        // Medusa's snakes burst apart.
        chunks(sc,sc.feet,90*sc.s,.02f,12,130,521,Color{140,190,96,255},Color{37,52,42,255},7*sc.s);
        if (sc.gore) {
            stream(sc,sc.feet+Vec{0,-90*sc.s},{0,-1},0,.5f,36,60,220,523);
            pool(sc,sc.feet+Vec{sc.away*20,3},34*sc.s,ease(span(t,.15,.7)));
        }
    } else if (style==6) {
        // The Tideheart erupts in a brine geyser.
        Scene geyser=sc;
        geyser.drop=Color{126,224,214,255};
        geyser.dark=Color{220,250,246,255};
        stream(geyser,sc.feet+Vec{0,-70*sc.s},{0,-1},0,.6f,60,50,330,531,4);
        sc.cv.disk(sc.feet+Vec{0,3},40*sc.s*ease(span(t,0,.4)),12*sc.s*ease(span(t,0,.4)),Color{60,120,130,150});
    } else {
        // The Drake loses a wing.
        chunks(sc,sc.feet+Vec{-sc.away*30,0},70,.02f,9,140,541,Color{88,92,150,255},Color{30,30,60,255},9);
        if (sc.gore) {
            stream(sc,sc.feet+Vec{-sc.away*20,-70},{-sc.away,-.6f},0,.5f,30,110,160,543);
            pool(sc,sc.feet+Vec{0,4},40,ease(span(t,.15,.7)));
        }
    }
}

} // namespace

bool execution(const Canvas& cv, const Fighter& actor, int style, bool gore, float size) {
    const int move=actor.execution;
    if (move<Headsman || move>PyreBurst) return false;
    const Scene sc=scene(cv,actor,style,gore,size,actor.fall);
    if (boss(style)) {
        Fighter body=actor;
        body.execution=0;
        figure(cv,body,style,gore,size,false);
        bossExecution(sc,move,style);
        return true;
    }
    if (!drawPosed(cv,actor,style,gore,size)) return false;
    // Gore off keeps bodies whole; the elements still play in full.
    const bool severed=gore;
    switch (move) {
    case Headsman: headsman(sc,severed); break;
    case WaistCleave: waistCleave(sc,severed); break;
    case RoyalVerdict: royalVerdict(sc,gore && sc.blood); break;
    case CrownedSeverance: crownedSeverance(sc,severed); break;
    case ArcRend: arcRend(sc,severed); break;
    case FrostShatter: frostShatter(sc,gore); break;
    case AshPillar: ashPillar(sc); break;
    case PyreBurst: pyreBurst(sc,gore); break;
    default: break;
    }
    return true;
}

void executionAftermath(const Canvas& cv, const Fighter& actor, int style, bool gore) {
    if (actor.execution<Headsman || actor.execution>PyreBurst || cv.silhouette) return;
    bossExecution(scene(cv,actor,style,gore,1,actor.fall),actor.execution,style);
}

} // namespace tideward::drawing
