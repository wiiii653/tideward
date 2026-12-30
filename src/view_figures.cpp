#include "view_draw.hpp"

#include <optional>

namespace tideward::drawing {

struct FigureIndicators {
    std::optional<Vec> crest;
    bool health = false;
};

template <typename Draw>
static FigureIndicators drawCharacter(const Canvas& cv, Draw draw) {
    if (!characterStage.target || SDL_SetRenderTarget(cv.r,characterStage.target)!=0) {
        return draw();
    }
    const Stage world=stage;
    stage=characterStage;
    characterStage={};
    SDL_RenderSetScale(cv.r,stage.scale,stage.scale);
    SDL_SetRenderDrawColor(cv.r,0,0,0,0);
    SDL_RenderClear(cv.r);
    const auto indicators=draw();
    characterStage=stage;
    stage=world;
    SDL_SetRenderTarget(cv.r,stage.target);
    SDL_RenderSetScale(cv.r,stage.scale,stage.scale);

    // Drawing onto transparency premultiplies the figure colors. Use the standard
    // blend as a fallback on renderers that cannot composite premultiplied textures.
    const auto premultiplied=SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE,SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
        SDL_BLENDOPERATION_ADD,SDL_BLENDFACTOR_ONE,SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,SDL_BLENDOPERATION_ADD);
    auto* texture=characterStage.target;
    if (SDL_SetTextureBlendMode(texture,premultiplied)!=0) SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
    const SDL_FRect bounds{0,0,width,height};
    SDL_RenderCopyF(cv.r,texture,nullptr,&bounds);
    SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE);
    return indicators;
}

// Stands a figure in the light of its scene. Its outline is drawn on its own first, then used to
// throw a shadow, to ring the figure in a color and to catch the light on its edges.
class Relief {
public:
    template <typename Draw>
    Relief(const Canvas& canvas, Vec feet, Draw draw) : cv(canvas), ink(characterStage.target ? characterStage : stage) {
        if (cv.silhouette || cv.posing || mood.strength<=0 || !ink.shape || !ink.edge) return;
        const float grid=1/ink.scale;
        const auto whole=[&](float v) { return std::floor(v*ink.scale+.5f)*grid; };
        const Vec corner=feet+cv.shift-figureFeet;
        origin={whole(corner.x),whole(corner.y)};
        const Stage world=stage;
        if (!open(ink.shape)) return;
        stage={ink.shape,nullptr,ink.scale};
        Canvas cut{cv.r,cv.shift-origin,cv.accessible,cv.reduceFlashes};
        cut.silhouette=cut.posing=true;
        Bounds drawn;
        cut.bounds=&drawn;
        draw(cut);
        stage=world;
        close();
        // Only the part that was drawn on is ever copied, with a pixel to spare around it.
        const auto cell=[&](float v,float room,int most) { return std::clamp(static_cast<int>(std::floor(v*ink.scale+room)),0,most); };
        const int across=static_cast<int>(figureWidth*ink.scale), down=static_cast<int>(figureHeight*ink.scale);
        const int left=cell(drawn.low.x,-1,across), top=cell(drawn.low.y,-1,down);
        used={left,top,cell(drawn.high.x,2,across)-left,cell(drawn.high.y,2,down)-top};
        ready=used.w>0 && used.h>0;
    }

    void shadow(float strength) const {
        if (!ready) return;
        const float x=origin.x+figureFeet.x-cv.shift.x;
        const float lean=std::clamp((x-mood.source.x)/430,-.95f,.95f)*mood.slant, depth=.40f*mood.slant;
        const Vec feet=origin+figureFeet;
        const Color tint=alpha(mood.shade,static_cast<Uint8>(168*strength));
        const auto corner=[&](float u,float v) {
            const float rise=figureFeet.y-v;
            return SDL_Vertex{{feet.x+u-figureFeet.x+lean*rise,feet.y+depth*rise},tint,{u/figureWidth,v/figureHeight}};
        };
        // The outline is white, so tinting it gives a shadow of any color.
        const float g=1/ink.scale, left=used.x*g, right=(used.x+used.w)*g, top=used.y*g, foot=std::min((used.y+used.h)*g,figureFeet.y);
        if (foot<=top) return;
        const SDL_Vertex corners[]{corner(left,top),corner(right,top),corner(right,foot),corner(left,foot)};
        constexpr int indices[]{0,1,2, 0,2,3};
        SDL_RenderGeometry(cv.r,ink.shape,corners,4,indices,6);
    }

    void halo(Color c) const {
        if (!ready || c.a==0) return;
        SDL_SetTextureColorMod(ink.shape,c.r,c.g,c.b);
        SDL_SetTextureAlphaMod(ink.shape,c.a);
        const float g=1/ink.scale;
        for (const Vec d : {Vec{-g,0},Vec{g,0},Vec{0,-g},Vec{0,g}}) copy(ink.shape,origin+d);
        plain();
    }

    void rim(float strength) const {
        if (!ready || strength<=0 || !open(ink.edge)) return;
        const float g=1/ink.scale;
        const float side=mood.source.x-(origin.x+figureFeet.x-cv.shift.x);
        SDL_SetTextureColorMod(ink.shape,mood.key.r,mood.key.g,mood.key.b);
        copy(ink.shape,{});
        SDL_SetTextureColorMod(ink.shape,0,0,0);
        copy(ink.shape,{side>50 ? -g : side<-50 ? g : 0,g});
        plain();
        close();
        SDL_SetTextureAlphaMod(ink.edge,static_cast<Uint8>(255*std::min(1.f,strength)));
        copy(ink.edge,origin);
    }

private:
    bool open(SDL_Texture* texture) const {
        if (SDL_SetRenderTarget(cv.r,texture)!=0) return false;
        SDL_RenderSetScale(cv.r,ink.scale,ink.scale);
        SDL_SetRenderDrawColor(cv.r,0,0,0,0);
        SDL_RenderClear(cv.r);
        return true;
    }
    void close() const {
        SDL_SetRenderTarget(cv.r,stage.target);
        SDL_RenderSetScale(cv.r,stage.scale,stage.scale);
    }
    void copy(SDL_Texture* texture, Vec at) const {
        const float g=1/ink.scale;
        const SDL_FRect to{at.x+used.x*g,at.y+used.y*g,used.w*g,used.h*g};
        SDL_RenderCopyF(cv.r,texture,&used,&to);
    }
    void plain() const {
        SDL_SetTextureColorMod(ink.shape,255,255,255);
        SDL_SetTextureAlphaMod(ink.shape,255);
    }

    const Canvas& cv;
    Stage ink;
    Vec origin{};
    SDL_Rect used{};
    bool ready = false;
};

const char* enemyName(EnemyType value) {
    constexpr std::array names{
        "RIFT RAKER", "SHELL BULWARK", "SALT WISP", "DROWNED KEEPER", "IRON REGENT", "THE TIDEHEART", "MEDUSA", "STORM DRAKE",
        "SHELL CHARGER", "REEF STALKER", "BRINE CALLER"
    };
    return names[static_cast<int>(value)];
}

struct Costume {
    Color cloth, shade, plate, edge, accent;
    float scale;
};

constexpr std::array<Costume,8> costumes{{
    {{45,115,119,255},{26,58,70,255},{119,147,145,255},{202,218,191,255},{248,177,91,255},1.13f},
    {{135,65,68,255},{73,38,54,255},{162,108,102,255},{227,169,135,255},{242,117,91,255},1.06f},
    {{94,87,68,255},{56,49,44,255},{150,135,103,255},{215,192,137,255},{231,133,83,255},1.22f},
    {{66,96,116,255},{38,55,80,255},{99,151,154,255},{176,236,217,255},{103,233,206,255},1.02f},
    {{96,53,76,255},{48,35,55,255},{131,114,112,255},{209,177,151,255},{244,105,107,255},1.39f},
    {{103,55,35,255},{50,33,29,255},{121,91,64,255},{232,157,94,255},{255,109,66,255},1.53f},
    {{48,87,115,255},{32,35,68,255},{97,146,153,255},{184,227,217,255},{94,248,199,255},1.48f},
    {{77,113,67,255},{37,52,42,255},{140,151,98,255},{218,204,147,255},{215,246,112,255},1.38f},
}};
constexpr int princessStyle=drakeStyle+1;
constexpr int wizardStyle=wardenStyle+1;
constexpr int sorceressStyle=wizardStyle+1;
constexpr int chargerStyle=sorceressStyle+1;
constexpr int stalkerStyle=chargerStyle+1;
constexpr int callerStyle=stalkerStyle+1;
constexpr Costume princessCostume{
    {166,51,85,255}, {65,34,65,255}, {181,147,177,255}, {244,218,217,255}, {255,199,105,255}, 1.10f
};
constexpr Costume wardenCostume{
    {43,73,112,255}, {29,36,64,255}, {137,167,196,255}, {216,244,249,255}, {157,216,253,255}, 1.53f
};

constexpr Costume wizardCostume{
    {57,83,128,255}, {31,39,73,255}, {120,154,180,255}, {191,221,219,255}, frostAccent, 1.12f
};
constexpr Costume sorceressCostume{
    {145,47,63,255}, {65,26,47,255}, {196,117,91,255}, {246,180,140,255}, flameAccent, 1.08f
};
constexpr Color brass{228,172,92,255};
constexpr Costume chargerCostume{
    {111,66,50,255},{57,33,40,255},{163,122,89,255},{229,191,131,255},coral,1.22f
};
constexpr Costume stalkerCostume{
    {68,102,79,255},{34,53,54,255},{111,158,96,255},{187,216,141,255},amber,1.03f
};
constexpr Costume callerCostume{
    {65,80,129,255},{40,37,77,255},{134,135,203,255},{191,208,250,255},warpstoneColor,1.05f
};
constexpr std::array playerStyles{0,princessStyle,wizardStyle,sorceressStyle};

int playerStyle(Character character) { return playerStyles[static_cast<std::size_t>(character)]; }

// The color a hero leaves behind when moving fast.
Color heroHue(int style) {
    return style==princessStyle ? Color{255,158,150,255} : style==wizardStyle ? frostAccent
        : style==sorceressStyle ? flameAccent : Color{126,214,220,255};
}

int enemyStyle(EnemyType type) {
    if (type==EnemyType::Charger) return chargerStyle;
    if (type==EnemyType::Stalker) return stalkerStyle;
    if (type==EnemyType::Caller) return callerStyle;
    return 1+static_cast<int>(type);
}

struct WalkCycle {
    WalkCycle(float phase, float pace) : stride(pace*std::cos(phase)), swing(-pace*std::sin(phase)) {}

    // Lift on the forward swing of the cosine stride. Playing the cycle in reverse backpedals.
    float lift(float leg) const { return std::max(0.f,swing*leg); }

    float stride, swing;
};

// Tucks in fast, stays small and opens out on landing.
struct Roll {
    explicit Roll(const Fighter& actor) {
        if (actor.health<=0 || actor.action!=Action::Dodge) return;
        const float t=std::clamp(actor.timer/.25f,0.f,1.f);
        spin=ease(t);
        tuck=ease(std::min(t/.24f,(1-t)/.30f));
        hop=std::sin(pi*std::min(1.f,t*1.35f));
    }
    float spin=0, tuck=0, hop=0;
};

struct Pose {
    Vec hand{20,-39};
    float bend=0, drop=0, blade=-.83f;
    float step=0;               // how far the leading foot is thrown ahead of the other
    float plane=1;              // 1 for a swing seen from the side, less for one that runs flat around the body
    float air=0;                // how high the feet have left the floor
    float spin=0;               // how far the body has turned on its heel
};

Pose blendPose(const Pose& a, const Pose& b, float t) {
    const auto mix=[t](float from,float to) { return from+(to-from)*t; };
    return {interpolate(a.hand,b.hand,t),mix(a.bend,b.bend),mix(a.drop,b.drop),mix(a.blade,b.blade),mix(a.step,b.step),
            mix(a.plane,b.plane),mix(a.air,b.air),mix(a.spin,b.spin)};
}

// Swings an attack up or down toward whoever it is meant for. One that goes over the head turns less.
Pose aimed(Pose p, Vec aim, float share=1) {
    const float tilt=share*std::clamp(std::atan2(aim.y*.62f,std::max(std::abs(aim.x),.3f)),-.85f,.85f);
    const float cs=std::cos(tilt), sn=std::sin(tilt);
    const Vec shoulder{8,-50}, reach=p.hand-shoulder;
    p.hand=shoulder+Vec{reach.x*cs-reach.y*sn,reach.x*sn+reach.y*cs};
    p.blade+=tilt;
    return p;
}

// Swings gather first. The blade starts to move here and lands at the impact.
float swingStart(const Attack& attack) {
    return attack.impact*(attack.cone>.8f ? .64f : attack.heavy ? .69f : .49f);
}

float swingGlide(const Attack& attack, float timer) {
    const float start=swingStart(attack);
    return ease((timer-start)/(attack.impact-start));
}

// How far a swing has carried the body along its aim. Some spring back once they have landed.
float swingTravel(const Attack& attack, float timer) {
    return attack.advance*(attack.advance<0 ? std::clamp((timer-attack.impact)/(attack.follow-attack.impact),0.f,1.f)
        : swingGlide(attack,timer));
}

Fighter staged(const Battle& battle) {
    Fighter hero=battle.player;
    const auto* attack=attackProfile(hero.action,battle.character);
    if (attack && hero.timer<attack->impact)
        hero.position=interpolate(hero.position,battle.strikePoint(*attack),swingGlide(*attack,hero.timer));
    hero.position+=hero.slide;
    return hero;
}

Fighter staged(const Battle& battle, const Enemy& enemy) {
    constexpr float leap=.075f;
    Fighter body=enemy.body;
    if (body.health>0 && body.action==Action::Windup && body.windup>0) {
        const float left=body.timer/body.windup-body.timer;
        if (left<leap) body.position=interpolate(body.position,battle.strikePoint(enemy),ease(1-left/leap));
    }
    body.position+=body.slide;
    return body;
}

// Gathers, strikes, stays with the blow for as long as it is held and comes to rest.
static Pose swung(const Pose& rest, const Pose& coil, const Pose& contact, const Attack& attack, float timer,
                  float reached, float gather=1, float hold=0) {
    const float start=swingStart(attack), still=attack.activeEnd+hold*(attack.recovery-attack.activeEnd);
    if (timer<start) return blendPose(rest,coil,ease(timer/(start*gather)));
    if (timer<still) return blendPose(coil,contact,ease((timer-start)/(attack.impact+reached-start)));
    return blendPose(contact,rest,ease((timer-still)/(attack.recovery-still)));
}

Pose pose(const Fighter& fighter, float stride, int style) {
    Pose p;
    p.hand.x-=stride*.37f;
    p.hand.y+=stride*.1f;
    p.bend=fighter.pace*4;
    const Pose enemyCoil=aimed(style==1 ? Pose{{-22,-30},-15,16,-2.62f,-5}
        : style==3 ? Pose{{-10,-49},-7,-11,-1.62f}
        : style==7 ? Pose{{-23,-65},-16,-5,-2.91f}
        : Pose{{-18,-71},-15,9,-2.78f,-5},fighter.aim);
    const Pose enemyHit=aimed(style==1 ? Pose{{46,-34},24,14,.08f,17}
        : style==3 ? Pose{{44,-51},13,4,.02f}
        : style==7 ? Pose{{44,-43},19,8,.44f}
        : Pose{{38,-35},19,10,.64f,15},fighter.aim);
    if (fighter.action==Action::Idle && fighter.shieldRaise>0) {
        const float rebound=fighter.shieldImpact;
        return blendPose(p,{{10-6*rebound,-47},-5-8*rebound,5+5*rebound,-1.32f},ease(fighter.shieldRaise));
    }
    switch (fighter.action) {
    case Action::Light:
    case Action::Heavy:
    case Action::Crosscut:
    case Action::Finisher: {
        const auto& attack=*attackProfile(fighter.action);
        const bool reverse=fighter.action==Action::Crosscut;
        const bool finisher=fighter.action==Action::Finisher;
        const Vec coil=reverse ? Vec{-9,-27} : Vec{-13,finisher ? -85.f : attack.heavy ? -70.f : -49.f};
        const Vec end=reverse ? Vec{41,-54} : Vec{finisher ? 53.f : attack.heavy ? 48.f : 34.f,attack.heavy ? -33.f : -43.f};
        const Pose anticipation=aimed({coil,-(attack.heavy ? 17.f : 10.f),attack.heavy ? 9.f : 4.f,reverse ? 2.65f : -2.83f,
                                       attack.heavy ? -6.f : -3.f},fighter.aim);
        const Pose contact=aimed({end,attack.heavy ? 22.f : 15.f,attack.heavy ? 13.f : 6.f,
                                  reverse ? -1.32f : finisher ? .91f : .42f,attack.heavy ? 20.f : 13.f},fighter.aim);
        return swung(p,anticipation,contact,attack,fighter.timer,.018f);
    }
    case Action::Lunge:
        return swung(p,aimed({{-4,-42},-13,11,-.15f,-6},fighter.aim),aimed({{57,-47},28,13,-.04f,27},fighter.aim),
                     *attackProfile(fighter.action),fighter.timer,.014f);
    case Action::Thrust:
        // The arm alone shoots out, straight from the shoulder.
        return swung(p,aimed({{-8,-52},-7,2,-.10f,-3},fighter.aim),aimed({{52,-54},11,1,-.05f,14},fighter.aim),
                     *attackProfile(fighter.action),fighter.timer,.012f);
    case Action::Rise:
        // Up from behind the heel until the blade stands overhead.
        return swung(p,aimed({{-12,-38},15,17,2.55f,8},fighter.aim,.3f),aimed({{28,-86},-13,-8,-1.30f,6},fighter.aim,.3f),
                     *attackProfile(fighter.action),fighter.timer,.022f);
    case Action::Sweep:
        // Down on one knee, and the blade goes around just above the floor.
        return swung(p,{{-25,-36},8,21,2.95f,6,.34f},{{32,-34},19,25,.10f,23,.34f},*attackProfile(fighter.action),
                     fighter.timer,.050f,1,.12f);
    case Action::Parting: {
        const auto& attack=*attackProfile(fighter.action);
        Pose back=swung(p,aimed({{4,-64},7,8,-2.55f,5},fighter.aim),aimed({{38,-42},-16,5,.35f,-15},fighter.aim),attack,
                        fighter.timer,.016f,1,.25f);
        back.air=14*std::sin(pi*std::clamp((fighter.timer-attack.impact)/(attack.follow-attack.impact),0.f,1.f));
        return back;
    }
    case Action::Upheaval: {
        const auto& attack=*attackProfile(fighter.action);
        const float start=swingStart(attack);
        Pose up=swung(p,aimed({{-17,-40},22,24,2.60f,9},fighter.aim,.3f),aimed({{23,-92},-11,-10,-1.42f,4},fighter.aim,.3f),
                      attack,fighter.timer,.030f,.72f,.22f);
        up.air=36*std::sin(pi*std::clamp((fighter.timer-start)/(attack.follow-start),0.f,1.f));
        return up;
    }
    case Action::Hammerfall: {
        const auto& attack=*attackProfile(fighter.action);
        const float start=swingStart(attack), landing=attack.impact-.012f, leap=.05f;
        Pose down=swung(p,aimed({{-7,-90},-16,-9,-2.35f,-4},fighter.aim,.4f),aimed({{43,-41},34,24,.60f,25},fighter.aim,.4f),
                        attack,fighter.timer,.006f,.86f,.42f);
        // It rises all through the wind-up, slower and slower, and drops at once.
        down.air=37*std::sin(pi*.5f*std::clamp((fighter.timer-leap)/(start-leap),0.f,1.f))
            *(1-ease((fighter.timer-start)/(landing-start)));
        return down;
    }
    case Action::Whirl: {
        // Once around on the heel with the blade held out flat.
        const auto& attack=*attackProfile(fighter.action);
        const float start=swingStart(attack), around=ease((fighter.timer-start)/(attack.activeEnd+.02f-start))*2*pi;
        const auto wound=[](float turn) {
            const float blade=2.95f-turn;
            return Pose{{28*std::cos(blade),-47+9*std::sin(blade)},-13*std::cos(turn*.5f),13,blade,4,.40f,0,turn};
        };
        if (fighter.timer<start) return blendPose(p,wound(0),ease(fighter.timer/(start*.8f)));
        if (fighter.timer<attack.activeEnd+.02f) return wound(around);
        Pose rest=p;
        rest.spin=2*pi;
        return blendPose(wound(2*pi),rest,ease((fighter.timer-attack.activeEnd-.02f)/(attack.recovery-attack.activeEnd-.02f)));
    }
    case Action::Windup: {
        return blendPose(p,enemyCoil,ease(fighter.windup));
    }
    case Action::Strike: {
        return blendPose(enemyCoil,enemyHit,ease(.64f+fighter.timer/.14f));
    }
    case Action::Recover: {
        return fighter.previousAction==Action::Strike
            ? blendPose(enemyHit,p,ease(fighter.timer/.36f)) : p;
    }
    case Action::Dodge: {
        return blendPose(p,{{6,-22},18,27,2.75f},Roll(fighter).tuck);
    }
    case Action::Stagger: {
        const float recovering=ease((fighter.timer/fighter.stun-.62f)/.38f);
        switch (fighter.blow) {
        case Blow::Launch: return blendPose({{-2,-80},-15,-4,-2.35f},p,recovering);
        case Blow::Trip: return blendPose({{25,-70},9,3,-.95f},p,recovering);
        case Blow::Slam: return blendPose({{27,-17},19,15,.55f},p,recovering);
        default: return blendPose({{8,-27},-23,13,-1.65f},p,ease(fighter.timer/.29f));
        }
    }
    default:
        return p;
    }
}

// How a body goes down: the knees give, the trunk whips over and it bounces once where it lands.
// Frozen ones topple like a plank.
struct Collapse {
    explicit Collapse(const Fighter& actor) {
        if (actor.health>0) return;
        const float t=actor.fall;
        down=std::pow(std::clamp((t-.05f)/.34f,0.f,1.f),1.9f);
        bounce=t>.39f ? std::sin(pi*std::clamp((t-.39f)/.15f,0.f,1.f)) : 0;
        if (actor.death==Death::Freeze) return;
        buckle=std::sin(pi*std::clamp(t/.27f,0.f,1.f));
        curl=.46f*std::sin(pi*std::clamp(t/.39f,0.f,1.f));
    }
    float down=0, buckle=0, curl=0, bounce=0;
};

// What a blow does to a body that outlives it. A small foe is thrown into the air, tripped or driven flat,
// and has to pick itself up. A big one rears up or sinks to its knees.
struct Reaction {
    Reaction(const Fighter& actor, bool small) {
        if (actor.health<=0 || actor.action!=Action::Stagger) return;
        const float t=std::clamp(actor.timer/actor.stun,0.f,1.f);
        // Lies there until then, and is back on its feet when the stagger ends.
        const auto until=[&](float moment) { return 1-ease((t-moment)/(1-moment)); };
        const auto hop=[&](float from,float span) { return std::sin(pi*std::clamp((t-from)/span,0.f,1.f)); };
        switch (actor.blow) {
        case Blow::Launch: {
            const float flight=std::min(1.f,t/Fighter::airtime), arc=4*flight*(1-flight);
            if (!small) {
                rear=std::sin(pi*t);
                air=7*hop(0,.45f);
                break;
            }
            air=125*actor.stun*actor.stun*arc+5*hop(Fighter::airtime,.11f);
            down=std::pow(flight,1.25f)*until(.73f);
            curl=.42f*std::sin(pi*flight);
            break;
        }
        case Blow::Trip:
            // The legs are gone from under it before the rest has moved.
            air=13*hop(0,.27f)+3*hop(.30f,.11f);
            down=std::pow(std::min(1.f,t/.30f),1.4f)*until(.60f);
            kick=hop(0,.42f);
            break;
        case Blow::Slam:
            if (!small) {
                kneel=ease(t/.12f)*until(.52f);
                break;
            }
            down=ease(t/.10f)*until(.70f);
            flat=1-ease(t/.17f);
            break;
        default:
            break;
        }
    }
    float air=0, down=0, curl=0, kick=0, rear=0, kneel=0, flat=0;
};

static FigureIndicators drawDrake(const Canvas& cv, const Fighter& actor, const Surge* fire) {
    const bool dead=actor.health<=0;
    const float fall=dead ? ease(actor.fall/.43f) : 0;
    const float face=actor.facing.x<0 ? -1.f : 1.f;
    const float pulse=std::sin(actor.gait*.74f)*(1-fall);
    const WalkCycle walk(actor.walkPhase,actor.pace*(1-fall));
    const float charge=fire ? ease(fire->age/fire->warning()) : 0;
    const bool flying=airborne(actor.action);
    const float liftOff=actor.action==Action::Takeoff ? ease(actor.timer/DrakeDive::tracking) : 0;
    const float descent=actor.action==Action::Dive ? ease((actor.timer/DrakeDive::warning-.55f)/.45f) : 0;
    const float bound=actor.action==Action::Landed ? std::clamp((actor.timer-DrakeDive::recovery
        +DrakeDive::leapBack)/DrakeDive::leapBack,0.f,1.f) : 0;
    const float altitude=62*(actor.action==Action::Dive ? 1-descent : liftOff)+21*std::sin(pi*bound);
    const float wingbeat=flying ? 29*std::sin(actor.timer*15)*altitude/62 : 0;
    const float flap=wingbeat+(1-fall)*(pulse*(5+14*actor.pace)+13*charge);
    float lean=0, lift=0, jaw=2;
    if (flying) {
        lean=descent*17;
        lift=-8*liftOff+13*descent;
        jaw=4+6*descent;
    } else if (actor.action==Action::Landed) {
        lift=9*(1-ease(actor.timer/DrakeDive::recovery));
        lean=12;
    } else if (fire) {
        const float shot=ease((fire->age-fire->warning()+.035f)/.075f);
        const float falloff=ease((fire->age-fire->warning()-.18f)/.27f);
        lean=(-11*charge+27*shot)*(1-falloff);
        lift=(-9*charge+8*shot)*(1-falloff);
        jaw=2+(8*charge+9*shot)*(1-falloff);
    } else if (actor.action==Action::Strike) {
        const float hit=ease(.45f+actor.timer/.085f);
        lean=-10+26*hit;
        jaw=3+9*hit;
    } else if (actor.action==Action::Windup) {
        lean=-10*ease(actor.windup);
        lift=-6*ease(actor.windup);
    } else if (actor.action==Action::Recover && actor.previousAction==Action::Strike) {
        const float remaining=1-ease(actor.timer/.38f);
        lean=16*remaining;
        jaw=2+10*remaining;
    }
    if (actor.burst>0 && !dead) {
        // Nothing moves the body of the Drake, so its head shows where the blow went.
        const float snap=actor.burst/Fighter::burstDuration, jerk=snap*snap;
        if (actor.blow==Blow::Launch) lift-=17*jerk;
        else if (actor.blow==Blow::Slam || actor.blow==Blow::Trip) lift+=15*jerk;
        else lean+=std::copysign(12.f,actor.recoil.x*face)*jerk;
        jaw+=6*jerk;
    }
    const float bob=-3.7f*std::abs(walk.swing)+1.6f*pulse;
    const auto joint=[&](float x,float y) {
        const float weight=std::clamp((-y-8)/55,0.f,1.f);
        return actor.position+Vec{(x+17*fall)*face,y*(1-fall*.77f)+bob*weight-altitude};
    };
    const auto head=[&](float x,float y) { return joint(x+lean,y+lift); };
    const auto lit=[&](Color color) { return impactLight(blend(color,cream,std::min(.28f,actor.flash)),actor,cv.reduceFlashes); };
    const Color hide=lit({45,83,98,255}), scale=lit({68,117,131,255}), edge{141,187,172,255};
    const Color shadow{27,49,65,255}, bone{177,180,143,255};

    const Vec groundShadow=joint(-11,3)+Vec{0,altitude};
    if (!cv.posing) {
        cv.disk(groundShadow,88-altitude*.53f,17,alpha(outline,62));
        cv.disk(groundShadow,70-altitude*.53f,10,alpha(outline,96));
    }
    Vec tail=joint(-29,-40);
    for (int i=1;i<=7;++i) {
        const float t=i/7.f;
        const float curl=std::sin(actor.gait*.74f-i*.61f)*(1-fall);
        const Vec tip=joint(-29-14.4f*i,-39+24*t-19*t*t*t+curl*(3+11*t));
        const float thickness=17-13*t;
        cv.segment(tail,tip,thickness+3,outline);
        cv.segment(tail,tip,thickness,hide);
        cv.segment(interpolate(tail,tip,.23f)+Vec{0,-2},tip+Vec{0,-2},thickness*.42f,scale);
        if (i>1) cv.polygon({tail+Vec{-3*face,1},tail+Vec{-8*face,-10+t*3},tip+Vec{4*face,2}},edge);
        tail=tip;
    }
    cv.polygon({tail+Vec{7*face,1},tail+Vec{-12*face,-12},tail+Vec{-6*face,2},tail+Vec{-14*face,8}},outline);
    cv.polygon({tail+Vec{4*face,0},tail+Vec{-9*face,-8},tail+Vec{-6*face,3}},edge);
    for (int i=0;i<4;i++) {
        const float x=-74-i*11.f, y=-34+i*2.f+5*pulse;
        cv.polygon({joint(x+6,y),joint(x-3,y-9+i),joint(x-7,y+3)},edge);
    }

    const auto wing=[&](Vec root, Vec wrist, const std::array<Vec,4>& tips, Color membrane, Color rib) {
        cv.polygon({root,wrist,tips.front()},membrane);
        for (std::size_t i=0;i+1<tips.size();i++) {
            const Vec notch=interpolate(tips[i],tips[i+1],.53f)+Vec{11*face,-11}*(1-fall);
            const Color tint=blend(membrane,shadow,static_cast<float>(i)*.16f);
            const auto inner=blend(tint,Color{144,181,165,255},.56f);
            cv.facet(wrist,tips[i],notch,inner,tint,blend(tint,shadow,.45f));
            cv.facet(wrist,notch,tips[i+1],inner,blend(tint,shadow,.45f),blend(tint,rib,.42f));
            const Vec marking=interpolate(wrist,notch,.67f);
            cv.facet(interpolate(wrist,tips[i],.58f),marking,interpolate(wrist,tips[i+1],.58f),
                     alpha(edge,36),alpha(edge,163),alpha(edge,22));
            cv.line(tips[i],notch,outline);
            cv.line(notch,tips[i+1],outline);
        }
        cv.polygon({wrist,tips.back(),root},blend(membrane,shadow,.4f));
        for (std::size_t i=0;i<tips.size();++i) {
            const Vec tip=tips[i];
            const Vec knuckle=interpolate(wrist,tip,.53f)+Vec{2*face,-3*(1-fall)};
            cv.segment(wrist,knuckle,3.8f,outline);
            cv.segment(wrist,knuckle,2.4f,rib);
            cv.segment(knuckle,tip,1.8f,rib);
            if (i+1<tips.size()) {
                const Vec next=tips[i+1];
                cv.segment(knuckle,interpolate(tip,next,.29f),1.2f,alpha(rib,130));
                cv.line(interpolate(wrist,tip,.36f),interpolate(tip,next,.5f),alpha(rib,78));
            }
        }
        cv.segment(root,wrist,11,outline);
        cv.segment(root,wrist,6,rib);
    };
    wing(joint(10,-54),joint(40,-103+flap*.55f),
         {joint(39,-142+flap*.55f),joint(14,-119+flap*.45f),joint(-11,-102+flap*.28f),joint(-21,-77)},
         {43,57,79,255},{82,111,126,255});

    const auto leg=[&](float x,float side,float reach,bool far) {
        const float step=walk.stride*side*reach, lift=walk.lift(side)*9;
        const float z=far ? -7.f : 0.f;
        const Vec shoulder=joint(x,-42+z), knee=joint(x-13+step*.4f,-20+z-lift*.4f);
        const Vec foot=joint(x+9+step,-3+z-lift);
        cv.segment(shoulder,knee,19,outline);
        cv.segment(knee,foot,14,outline);
        cv.segment(shoulder,knee,14,far ? shadow : hide);
        cv.segment(knee,foot,9,far ? hide : scale);
        for (int i=0;i<3;i++) {
            const Vec toe=foot+Vec{-3*face,i*2.f};
            cv.polygon({toe+Vec{0,-2},toe+Vec{(16-i*3.f)*face,2},toe+Vec{2*face,5}},far ? scale : bone);
        }
    };
    leg(-31,1,16,true);
    leg(16,-1,18,true);
    cv.polygon({joint(-55,-43),joint(-40,-63),joint(-10,-72),joint(25,-63),head(53,-51),
                joint(26,-28),joint(-7,-22),joint(-46,-27)},outline);
    cv.polygon({joint(-50,-43),joint(-35,-60),joint(-10,-67),joint(23,-59),head(47,-49),
                joint(23,-33),joint(-8,-27),joint(-42,-30)},hide);
    cv.polygon({joint(-47,-38),joint(-14,-50),joint(29,-55),joint(22,-34),joint(-8,-27),joint(-39,-30)},scale);
    for (int i=0;i<6;i++) {
        const float x=-47+i*12.f, y=-59-8*std::sin(i*.57f);
        cv.polygon({joint(x,y),joint(x-9,y-12+i*.6f),joint(x+8,y+2)},edge);
        cv.segment(joint(x+4,-48),joint(x-3,-31+i*.25f),3,hide);
    }
    for (int i=0;i<7;++i) {
        const float x=-36+i*8.f, y=-34-3*std::sin(i*.67f);
        cv.polygon({joint(x-5,y-5),joint(x+1,y-7),joint(x+5,y-2),joint(x+1,y+1)},hide);
        cv.line(joint(x-4,y-5),joint(x+1,y-7),edge);
    }
    leg(-35,-1,18,false);
    leg(20,1,21,false);
    wing(joint(17,-60),joint(-23,-109-flap),
         {joint(-101,-130-flap),joint(-105,-83-flap*.76f),joint(-70,-55-flap*.40f),joint(-27,-50)},
         {87,71,109,255},scale);
    cv.polygon({joint(-23,-110-flap),joint(-33,-122-flap),joint(-13,-107-flap)},edge);

    cv.polygon({joint(15,-35),joint(21,-62),head(42,-83),head(65,-77),head(61,-57),joint(31,-32)},outline);
    cv.polygon({joint(20,-40),joint(26,-61),head(44,-79),head(60,-75),head(56,-58),joint(30,-37)},scale);
    for (int i=0;i<3;i++) cv.segment(head(42+i*5.f,-72-i*4.f),joint(30+i*4.f,-52+i*3.f),3,hide);
    if (fire && fire->age>=fire->warning()) fireBreath(cv,*fire,head(87,-65));
    cv.polygon({head(52,-80),head(40,-102),head(61,-92),head(69,-82)},outline);
    cv.polygon({head(53,-83),head(43,-100),head(65,-87)},bone);
    cv.polygon({head(46,-74),head(60,-91),head(80,-83),head(98,-73),head(95,-64),head(73,-62),head(53,-59)},outline);
    cv.polygon({head(51,-74),head(61,-86),head(77,-79),head(93,-73),head(91,-68),head(72,-66),head(55,-64)},hide);
    cv.polygon({head(57,-76),head(67,-84),head(84,-77),head(69,-74)},scale);
    cv.polygon({head(53,-66),head(69,-63+jaw),head(86,-65+jaw),head(91,-68+jaw),
                head(84,-59+jaw),head(65,-56+jaw)},outline);
    cv.segment(head(62,-59+jaw),head(85,-62+jaw),3,scale);
    cv.polygon({head(74,-66),head(79,-67),head(77,-62+std::min(jaw,6.f))},bone);
    cv.polygon({head(86,-68),head(91,-69),head(88,-65+std::min(jaw,5.f))},bone);
    cv.segment(head(66,-77),head(76,-77),3,fire ? fireCore : amber);
    cv.line(head(70,-81),head(81,-78),edge);
    cv.line(head(77,-75),head(87,-73),scale);
    cv.disk(head(72,-77),1.35f,1.35f,fire ? cream : outline);
    cv.disk(head(88,-73),2,2,outline);
    if (fire && fire->age<fire->warning()) fireBreath(cv,*fire,head(95,-67));
    if (actor.action==Action::Strike && !dead && !cv.posing) {
        // The snap of the jaws tears the air three times over.
        Canvas bare=cv;
        bare.form=nullptr;
        const Vec neck=joint(44,-54);
        std::array<Swipe,21> path;
        for (int tooth=0;tooth<3;++tooth) {
            for (std::size_t i=0;i<path.size();++i) {
                const float q=ease(.80f+(actor.timer-.085f*static_cast<float>(i)/20)/.085f), a=-2.f+2.6f*q, r=92.f-tooth*19;
                path[i]={neck+Vec{std::cos(a)*r*face,std::sin(a)*r*.86f},neck};
            }
            smear(bare,path.data(),static_cast<int>(path.size()),threatColor(cv.accessible),.17f);
        }
    }
    return {!dead && actor.action==Action::Windup ? std::optional{head(63,-111)} : std::nullopt,!dead};
}

// How a caster holds out a hand, with the staff in it, and what the body does meanwhile.
struct Gesture {
    Vec hand{23,-41}, staff{.02f,-1};
    float bend=0, drop=0, air=0;
};

static Gesture gestureOf(const Fighter& actor, const Attack* attack, bool wizard) {
    const float guard=ease(actor.shieldRaise);
    const Gesture rest{{23-10*guard,-41-13*guard}};
    if (!attack) return rest;
    // Every strike gathers one way and lets go in another. The staff points where the spell will come from.
    Gesture gather{{15,-53},{.02f,-1},-5}, cast{{36,-49},{.78f,-.62f},9};
    switch (actor.action) {
    // The heavy spells take the whole body: a lunge behind the lance, and arms flung wide as the ring goes out.
    case Action::Heavy: gather=wizard ? Gesture{{4,-60},{-.42f,-.9f},-12,3} : Gesture{{3,-62},{.02f,-1},-6,8};
        cast=wizard ? Gesture{{38,-50},{.97f,-.24f},19,9} : Gesture{{34,-68},{.02f,-1},-8,-3,4}; break;
    // The staff is planted a stride ahead with the whole weight behind it, and fire is thrown out from the hip.
    case Action::Lunge: gather=wizard ? Gesture{{6,-66},{-.22f,-.97f},-11,-3} : Gesture{{-2,-45},{.02f,-1},-12,8};
        cast=wizard ? Gesture{{42,-44},{.16f,-1},22,8} : Gesture{{29,-51},{.02f,-1},22,11}; break;
    case Action::Crosscut: gather={{25,-68},{-.30f,-.95f},4}; cast={{35,-41},{.90f,-.44f},12,3}; break;
    case Action::Finisher: gather={{12,-84},{-.20f,-.98f},-10,-5,9}; cast={{36,-40},{.93f,-.36f},20,11}; break;
    case Action::Thrust: gather={{8,-50},{.45f,-.9f},-9}; cast={{39,-52},{1,-.06f},13}; break;
    case Action::Rise: gather={{19,-27},{.45f,-.9f},9,9}; cast={{21,-82},{.10f,-1},-9,-5,5}; break;
    case Action::Sweep: gather={{19,-70},{-.12f,-1},-7,-4}; cast=wizard ? Gesture{{25,-40},{.04f,-1},8,9} : Gesture{{33,-24},{1,0},21,14}; break;
    case Action::Parting: gather={{17,-52},{.2f,-1},5,5}; cast={{37,-50},{.86f,-.5f},-10,0}; break;
    case Action::Upheaval: gather={{13,-24},{.55f,-.85f},14,14}; cast={{17,-90},{.03f,-1},-12,-7,19}; break;
    case Action::Hammerfall: gather={{7,-92},{-.38f,-.92f},-13,-6,21}; cast={{37,-31},{.92f,.30f},25,17}; break;
    case Action::Whirl: gather={{18,-58},{-.25f,-1},-8,6}; cast={{31,-60},{.72f,-.7f},4,4}; break;
    default: break;
    }
    const auto mix=[](const Gesture& a, const Gesture& b, float t) {
        return Gesture{interpolate(a.hand,b.hand,t),interpolate(a.staff,b.staff,t),a.bend+(b.bend-a.bend)*t,
                       a.drop+(b.drop-a.drop)*t,a.air+(b.air-a.air)*t};
    };
    // The arm is thrown out just ahead of the spell and stays with it for a moment.
    const float throwing=std::min(.05f,attack->impact*.4f), held=attack->activeEnd+.12f*(attack->recovery-attack->activeEnd);
    if (actor.timer<attack->impact) return mix(mix(rest,gather,ease(actor.timer/(attack->impact*.7f))),cast,ease((actor.timer-attack->impact+throwing)/throwing));
    return mix(cast,rest,ease((actor.timer-held)/(attack->recovery-held)));
}

void caster(const Canvas& cv, const Fighter& actor, Character character, float size) {
    const bool wizard=character==Character::Wizard;
    const auto& c=wizard ? wizardCostume : sorceressCostume;
    const float scale=c.scale*size;
    const auto* attack=attackProfile(actor.action,character);
    const Gesture g=gestureOf(actor,attack,wizard);
    // A ring is cast by turning once on the heel. Some strikes carry the caster back out of reach.
    const float turned=attack && actor.action==Action::Whirl
        ? 2*pi*ease((actor.timer-attack->impact*.62f)/(attack->activeEnd+.06f-attack->impact*.62f)) : 0;
    const float girth=std::max(.55f,std::abs(std::cos(turned)));
    const float side=(actor.facing.x<0 ? -1.f : 1.f)*(std::cos(turned)<0 ? -1.f : 1.f);
    const float leaping=attack && attack->advance<0 ? std::sin(pi*swingTravel(*attack,actor.timer)/attack->advance) : 0;
    const float air=g.air+12*leaping;
    const Collapse fall(actor);
    const float collapse=fall.down;
    // A caster does not tumble. The robe leans into the step and streams out behind it.
    const Roll glide(actor);
    const float travel=std::abs(actor.aim.x)>.1f ? std::copysign(1.f,actor.aim.x) : side;
    const float turn=travel*glide.tuck*.42f-side*(collapse*1.52f-.10f*fall.bounce), whip=-side*fall.curl;
    const float cs=std::cos(turn), sn=std::sin(turn);
    const WalkCycle walk(actor.walkPhase,actor.pace*(1-collapse));
    const float bob=2*std::sin(actor.gait*.63f)-2*std::abs(walk.swing);
    const float charge=attack ? ease(actor.timer/attack->impact) : 0;
    const float release=attack && actor.timer>=attack->impact
        ? 1-ease((actor.timer-attack->impact)/(attack->recovery-attack->impact)) : 0;
    const float guard=ease(actor.shieldRaise);
    // The magic goes out with whoever held it.
    const float spark=actor.health>0 ? 1.f : 1-ease(actor.fall/.55f);
    const float bend=actor.flash*actor.recoil.x*side*29+actor.pace*5+g.bend;
    const Vec base=actor.position+Vec{-side*25*collapse,scale*(-29+17*collapse-4*fall.bounce)-6*glide.hop-air*scale};
    const auto at=[&](float x,float y) {
        const float u=side*(x+bend*std::clamp(-y/85.f,0.f,1.f))*scale*girth;
        const float v=(y*(1-.10f*glide.tuck)+29+g.drop*std::clamp((-y-14)/26,0.f,1.f)+bob*std::clamp((-y-12)/17,0.f,1.f)+10*fall.buckle*std::clamp((-y-10)/30,0.f,1.f))*scale;
        if (whip==0) return base+Vec{u*cs-v*sn,u*sn+v*cs};
        const float a=turn+whip*std::clamp((-y-26)/44,-.4f,1.1f);
        return base+Vec{u*std::cos(a)-v*std::sin(a),u*std::sin(a)+v*std::cos(a)};
    };
    const auto lit=[&](Color color) { return impactLight(blend(color,cream,actor.flash*(cv.reduceFlashes ? .35f : 1.55f)),actor,cv.reduceFlashes); };
    const auto seam=[&](Vec a,Vec b,float width,Color color) { cv.segment(a,b,width*scale,lit(color)); };
    // The robe streams out behind a glide, stays behind on a leap and flares in a turn.
    const float hem=std::sin(actor.gait*.83f)*3+walk.stride*7+15*glide.tuck*travel*side-21*leaping+13*std::abs(std::sin(turned*.5f));
    if (!cv.posing) {
        const float high=1-std::min(.4f,air/70);
        cv.disk(actor.position+Vec{0,3},31*scale*high,8*scale*high,alpha(outline,58));
        cv.disk(actor.position+Vec{0,3},23*scale*high,5*scale*high,alpha(outline,104));
    }
    for (float foot : {-1.f,1.f}) {
        const Vec ankle=at(foot*(10+walk.stride*19),-3-walk.lift(foot)*8);
        cv.segment(at(foot*8,-29),ankle,9*scale,outline);
        cv.segment(ankle,ankle+Vec{side*7*scale,0},7*scale,lit(c.shade));
    }

    // Separate the silhouettes even when the casting hand is hidden.
    const float train=hem+release*8;
    if (wizard) {
        cv.polygon({at(-9,-70),at(-23,-62),at(-26,-39),at(-39-train,-21),
                    at(-22-train,-23),at(-12,-37)},outline);
        cv.facet(at(-19,-62),at(-35-train,-24),at(-18,-31),lit(c.plate),lit(c.shade),lit(c.cloth));
    } else {
        for (int i=0;i<3;++i) {
            const float length=i*8+train;
            const Vec root=at(-10-i*3,-66+i*3), tip=at(-28-length,-18-i*7);
            cv.facet(root,at(-15-length,-28-i*6),tip,lit(c.shade),lit(c.cloth),lit(c.edge));
        }
    }
    const Vec leftHem=at(-32-hem,-15), rightHem=at(21-hem,-13);
    cv.polygon({at(-20,-69),at(15,-67),at(11,-44),rightHem,at(-1-hem,-6),leftHem,at(-18,-45)},outline);
    cv.polygon({at(-18,-67),at(13,-65),at(8,-43),at(17-hem,-15),at(-1-hem,-9),at(-28-hem,-16),at(-15,-45)},lit(c.cloth));
    const Color fold=blend(c.cloth,c.shade,.62f), ridge=blend(c.cloth,c.plate,.34f);
    const Color skin=wizard ? Color{222,176,142,255} : Color{240,202,172,255}, dusk=wizard ? Color{152,100,92,255} : Color{188,120,112,255};
    const Color hoar=blend(c.edge,c.plate,.55f);
    const float trail=hem*.6f;
    // The back of the robe falls into shadow. The front opens on a lining, and folds gather at the belt.
    cv.polygon({at(-18,-67),at(-9,-66),at(-9,-44),at(-18-hem,-13),at(-28-hem,-16),at(-15,-45)},lit(fold));
    cv.polygon({at(-4,-43),at(-10-hem,-11),at(-5-hem,-10)},lit(fold));
    cv.polygon({at(-1,-43),at(-4-hem,-10),at(1-hem,-10)},lit(ridge));
    cv.polygon({at(5,-43),at(9,-43),at(17-hem,-15),at(5-hem,-11)},lit(wizard ? c.plate : c.shade));
    seam(at(5,-43),at(5-hem,-11),1.8f,wizard ? brass : c.plate);
    if (wizard) seam(at(10,-39),at(12-hem,-15),1.6f,blend(c.plate,c.shade,.5f));
    seam(at(-28-hem,-17),at(-1-hem,-10),3,wizard ? brass : c.plate);
    seam(at(-1-hem,-10),at(17-hem,-16),3,wizard ? brass : c.edge);

    if (wizard) {
        // Star chart embroidered down the indigo stole.
        cv.polygon({at(-14,-63),at(-6,-62),at(-9-hem,-18),at(-18-hem,-21)},lit(c.shade));
        const Vec starA=at(-11,-55), starB=at(-10,-41), starC=at(-14-hem,-28);
        seam(starA,starB,1,c.plate);
        seam(starB,starC,1,c.plate);
        for (Vec star : {starA,starB,starC}) cv.diamond(star,2.1f*scale,lit(c.edge));
        seam(at(-15,-44),at(9,-43),4,Color{98,62,48,255});
        cv.diamond(at(1,-44),5*scale,lit(brass));
        cv.diamond(at(1,-44),3*scale,c.accent);
        // A short mantle squares the shoulders.
        cv.polygon({at(-20,-68),at(-8,-73),at(12,-69),at(16,-62),at(8,-56),at(-4,-54),at(-16,-57),at(-23,-61)},lit(c.shade));
        seam(at(-22,-61),at(-15,-57),2,c.plate);
        seam(at(-15,-57),at(-4,-54.5f),2,c.plate);
        seam(at(-4,-54.5f),at(9,-57),2,c.plate);

        cv.polygon({at(-14,-92),at(12,-94),at(14,-86),at(20,-80),at(14,-72),at(-6,-64),at(-15,-67)},outline);
        cv.polygon({at(-12,-90),at(-3,-90),at(-3,-74),at(-7,-67),at(-13,-70)},lit(hoar));
        seam(at(-10,-89),at(-11,-71),1.8f,c.edge);
        seam(at(-6,-88),at(-7,-70),1.6f,c.plate);
        cv.polygon({at(-5,-91),at(11,-92),at(13,-85),at(13,-76),at(-5,-76)},lit(skin));
        cv.polygon({at(-5,-91),at(-1,-91),at(0,-76),at(-5,-76)},lit(dusk));
        seam(at(-1,-88),at(12,-89),2.6f,dusk);
        seam(at(5.5f,-82.6f),at(10.4f,-83),2.8f,cream);
        seam(at(8.8f,-82.7f),at(10.5f,-83),2.8f,Color{30,46,92,255});
        seam(at(3.5f,-86),at(12.5f,-86.6f),2.8f,c.edge);

        // The crown of the hat folds over, and its tip lags behind.
        cv.polygon({at(-15,-93),at(-13,-108),at(-8,-120),at(6,-123),at(9,-110),at(15,-94)},outline);
        cv.polygon({at(0,-114),at(-9,-115),at(-20-trail,-113),at(-20-trail,-120),at(-7,-127),at(6,-122)},outline);
        cv.polygon({at(-12.5f,-94),at(-10.5f,-108),at(-6,-118),at(4,-120),at(6.5f,-109),at(12,-94)},lit(c.cloth));
        cv.polygon({at(-12.5f,-94),at(-10.5f,-108),at(-6,-118),at(-3,-108),at(-4,-94)},lit(fold));
        cv.polygon({at(3,-119),at(4,-120),at(6.5f,-109),at(12,-94),at(5,-94)},lit(c.plate));
        cv.polygon({at(-1,-117),at(-8,-117.5f),at(-18-trail,-115),at(-18-trail,-118.5f),at(-6,-124.5f),at(4,-120.5f)},lit(ridge));
        cv.polygon({at(-1,-117),at(-8,-117.5f),at(-18-trail,-115),at(-8,-119.5f)},lit(c.shade));
        cv.diamond(at(1,-107),3.4f*scale,lit(c.edge));
        cv.polygon({at(-28,-88),at(-14,-97),at(15,-98),at(30,-92),at(15,-87),at(-12,-85.5f)},outline);
        cv.polygon({at(-25,-88.5f),at(-13,-94.5f),at(14,-96),at(27,-92),at(14,-90),at(-12,-88.5f)},lit(c.plate));
        cv.polygon({at(-25,-88.5f),at(-12,-90),at(14,-91.5f),at(27,-92),at(14,-88.5f),at(-12,-87)},lit(c.shade));
        cv.polygon({at(-12.8f,-94),at(-12,-99.5f),at(10.5f,-101),at(12.4f,-95.5f)},lit(Color{98,62,48,255}));
        cv.diamond(at(5,-97.5f),4.2f*scale,lit(brass));
        cv.diamond(at(5,-97.5f),2.2f*scale,c.accent);
    } else {
        cv.polygon({at(-13,-62),at(9,-62),at(9,-44),at(-14,-44)},lit(c.shade));
        for (int i=0;i<3;++i) {
            seam(at(-1,-58+i*5.f),at(6,-55+i*5.f),1.3f,brass);
            seam(at(6,-58+i*5.f),at(-1,-55+i*5.f),1.3f,brass);
        }
        // Overlapping copper petals open into a split overskirt.
        for (int i=0;i<3;++i) {
            const float x=-13+i*8.f;
            const Vec root=at(x,-46), crease=at(x+5,-36), tip=at(x-9-hem,-18-i*2);
            cv.facet(root,crease,tip,lit(c.plate),lit(c.cloth),lit(c.shade));
            seam(root,tip,1,c.plate);
        }
        seam(at(-15,-44),at(9,-43),3.4f,c.plate);
        cv.diamond(at(2,-43.5f),4.6f*scale,lit(brass));
        cv.diamond(at(2,-43.5f),2.8f*scale,c.accent);
        // Two copper scales cover the shoulder.
        cv.polygon({at(-22,-62),at(-12,-66),at(1,-60),at(-5,-51),at(-17,-52)},outline);
        cv.polygon({at(-20,-61.5f),at(-12,-64),at(-1,-59),at(-6,-53),at(-16,-54)},lit(blend(c.plate,c.shade,.42f)));
        seam(at(-16,-54),at(-6,-53),1.8f,brass);
        cv.polygon({at(-20,-67),at(-11,-71),at(4,-64),at(-3,-57),at(-16,-59)},lit(c.plate));
        seam(at(-16,-59),at(-3,-57),1.8f,c.edge);
        cv.polygon({at(-16,-83),at(-10,-99),at(6,-105),at(21,-90),at(17,-75),
                    at(21,-62),at(6,-67),at(-12,-64),at(-22,-59)},outline);
        cv.polygon({at(-14,-83),at(-7,-97),at(5,-101),at(18,-89),at(13,-76),
                    at(17,-66),at(5,-70),at(-9,-67),at(-18,-64)},lit(c.shade));
        cv.facet(at(-9,-89),at(-18,-67),at(-3,-73),lit(c.plate),lit(c.cloth),lit(c.shade));
        const Color hair{54,24,42,255};
        cv.polygon({at(-4,-90),at(11,-92),at(12.5f,-86),at(16.5f,-81.5f),at(13,-80),at(13.6f,-77.5f),at(11,-73.5f),at(4,-72),at(-4,-77)},lit(skin));
        cv.polygon({at(-4,-90),at(2,-91),at(1.5f,-80),at(7,-73.5f),at(4,-72),at(-4,-77)},lit(dusk));
        seam(at(6.5f,-84),at(11,-84.2f),2.4f,cream);
        seam(at(8.8f,-84),at(10.6f,-84.1f),2.4f,Color{204,88,40,255});
        seam(at(4.5f,-85.8f),at(11.6f,-86.2f),1.7f,outline);
        seam(at(5,-89),at(11.5f,-89.6f),1.4f,hair);
        seam(at(9.6f,-77.4f),at(13,-78),2.1f,Color{190,50,66,255});
        // Dark hair escapes the hood and falls over the shoulder.
        cv.polygon({at(-5,-92),at(4,-92),at(0,-85),at(-1,-76),at(-3,-66),at(-8-hem*.4f,-56),at(-11,-66),at(-8,-78)},lit(hair));
        seam(at(-2,-89),at(-4.5f,-77),1.6f,Color{132,48,66,255});
        seam(at(-4.5f,-77),at(-7,-64),1.6f,Color{132,48,66,255});
        // Each point of the crown has a lit side and a dark one, and an ember at its tip.
        const Color bronze=blend(c.plate,c.shade,.42f);
        cv.polygon({at(-16,-86),at(-15,-93),at(13,-97),at(17,-91),at(3,-90)},lit(c.plate));
        cv.polygon({at(-15.5f,-90),at(-21,-99),at(-7,-93)},lit(bronze));
        cv.polygon({at(-8,-93),at(-4,-109),at(-2,-94)},lit(c.edge));
        cv.polygon({at(-2,-94),at(-4,-109),at(4,-95)},lit(bronze));
        cv.polygon({at(3,-95),at(13,-107),at(8,-94.5f)},lit(c.edge));
        cv.polygon({at(8,-94.5f),at(13,-107),at(13,-94)},lit(bronze));
        for (Vec tip : {at(-21,-99),at(-4,-109),at(13,-107)}) cv.diamond(tip,2.2f*scale,c.accent);
        seam(at(-15,-87),at(14,-92),2.4f,brass);
        cv.diamond(at(4,-92.5f),4.4f*scale,lit(c.shade));
        cv.diamond(at(4,-92.5f),3*scale,c.accent);
        cv.diamond(at(-3,-75),2.3f*scale,c.accent);
    }

    const float reach=g.hand.x, raise=g.hand.y;
    const Vec hand=at(reach,raise);
    // The elbow stays between the shoulder and the hand, and the sleeve hangs from both.
    const float bent=8+(reach-8)*.47f, low=-58+(raise+63)*.55f;
    const Vec elbow=at(bent,low);
    seam(at(8,-63),elbow,13,outline);
    seam(elbow,hand,11,outline);
    cv.polygon({at(bent-4,low-7),at(reach-2,raise-7),at(reach-1,raise+12),at(bent-3,low+9)},outline);
    seam(at(8,-62),elbow,9,c.cloth);
    cv.polygon({at(bent-4,low-5),at(reach-4,raise-5),at(reach-3,raise+9),at(bent-3,low+7)},lit(c.cloth));
    cv.polygon({at(bent-3,low),at(reach-4,raise+3),at(reach-3,raise+9),at(bent-3,low+7)},lit(fold));
    seam(at(reach-4,raise-5),at(reach-3.4f,raise+8.5f),2.4f,brass);
    if (wizard) {
        // The beard hangs over the sleeve in locks and swings a little behind the step.
        cv.polygon({at(-6,-76),at(-10,-70),at(-6,-61),at(2,-55),at(8-trail,-46),at(13,-58),at(17.5f,-69),at(16,-76)},outline);
        cv.polygon({at(3,-79),at(-5,-77),at(-8,-70),at(-4,-62),at(3,-57),at(8-trail,-50),at(11.5f,-60),at(15.5f,-70),at(14,-78)},lit(c.edge));
        cv.polygon({at(-5,-77),at(-8,-70),at(-4,-62),at(3,-57),at(5,-60),at(0,-68),at(0,-77)},lit(hoar));
        seam(at(5,-72),at(6.5f-trail*.6f,-56),1.7f,hoar);
        seam(at(10.5f,-72),at(9.5f-trail*.6f,-58),1.7f,hoar);
        seam(at(8,-75),at(12.5f,-75.4f),1.8f,Color{112,62,66,255});
        seam(at(11,-79),at(3,-75.5f),2.8f,cream);
        seam(at(11,-79),at(16,-75.5f),2.8f,cream);
        cv.polygon({at(11.5f,-86),at(18.5f,-80.5f),at(16.5f,-78.5f),at(11,-79.5f)},lit(blend(skin,cream,.25f)));
        seam(at(12,-79),at(16.5f,-78.6f),1.3f,dusk);
    }
    cv.disk(hand,4.4f*scale,4.4f*scale,outline);
    cv.disk(hand,3.6f*scale,3.6f*scale,lit(skin));
    Vec focus;
    if (wizard) {
        const Vec axis=unit(at(16+g.staff.x*58,-42+g.staff.y*58)-at(16,-42));
        focus=hand+axis*(53*scale);
        const Vec end=hand-axis*(36*scale);
        seam(end,focus,6,outline);
        seam(end,focus,3,c.plate);
        const Vec across{-axis.y,axis.x};
        cv.glow(focus,(17+charge*6)*scale,(20+charge*6)*scale,alpha(c.accent,static_cast<Uint8>(98*spark)));
        for (float sign : {-1.f,1.f}) {
            const Vec joint=focus-axis*(6*scale)+across*(9*scale*sign);
            seam(focus-axis*(15*scale),joint,2.8f,c.plate);
            seam(joint,focus+axis*(5*scale)+across*(8*scale*sign),1.6f,c.edge);
        }
        cv.diamond(focus,9*scale,outline);
        cv.diamond(focus,6.6f*scale,blend(lit(c.cloth),c.accent,spark));
        cv.diamond(focus+Vec{-side*1.5f,-2}*scale,2.4f*scale,blend(lit(c.plate),cream,spark));
    } else if (spark>.04f) {
        focus=hand+(at(14,-10)-at(0,0));
        // The fire leaves with the spell, and only an ember is left in the hand until it has caught again.
        const float thrown=attack ? ease((actor.timer-attack->impact+.04f)/.06f) : 0;
        const float caught=attack ? ease((actor.timer-attack->activeEnd)/(attack->recovery-attack->activeEnd)) : 0;
        const float r=(5+charge*5*(1-thrown)-2.7f*thrown*(1-caught))*scale*spark;
        cv.glow(focus,r*2.5f,r*2.7f,alpha(flameAccent,130));
        const float sway=std::sin(actor.gait*1.7f);
        lick(cv,focus+Vec{-r*.5f,r*.5f},r*1.9f,r*.55f,-sway*r*.7f,.8f);
        lick(cv,focus+Vec{0,r*.6f},r*(3+.5f*std::sin(actor.gait*2.9f)),r*.9f,sway*r*.6f,1);
        for (int i=0;i<3;i++) {
            const float a=actor.gait+i*2*pi/3;
            cv.diamond(focus+Vec{std::cos(a),std::sin(a)}*(r+5),1.5f*scale,c.accent);
        }
    }
    if (guard>0) {
        const Vec ward=at(28,-44);
        const float radius=(13+guard*14)*scale;
        const Uint8 glow=static_cast<Uint8>(guard*(actor.guard==1 || actor.shieldImpact>0 ? 245 : 155));
        cv.disk(ward,radius*.7f,radius,alpha(c.accent,glow/4));
        cv.disk(ward,radius*.7f,radius,alpha(c.accent,glow),false);
        for (int i=0;i<6;i++) {
            const float a=i*pi/3;
            cv.diamond(ward+Vec{std::cos(a)*.7f,std::sin(a)}*radius,2.2f*scale,alpha(c.edge,glow));
        }
    }
    if (attack && actor.timer<attack->impact)
        cv.disk(focus,10+charge*8,10+charge*8,alpha(c.accent,static_cast<Uint8>(80+charge*100)),false);
}

float figureScale(int style) {
    if (style==princessStyle) return princessCostume.scale;
    if (style==wardenStyle) return wardenCostume.scale;
    if (style==wizardStyle) return wizardCostume.scale;
    if (style==sorceressStyle) return sorceressCostume.scale;
    if (style==chargerStyle) return chargerCostume.scale;
    if (style==stalkerStyle) return stalkerCostume.scale;
    if (style==callerStyle) return callerCostume.scale;
    return style>=0 && style<static_cast<int>(costumes.size()) ? costumes[style].scale : 1.f;
}

bool bleeds(int style) { return style!=3 && style!=callerStyle; }

// The mark a strike leaves in the air: how long it hangs there, how far it outreaches the blade and how broad it is.
struct Cut { float span, stretch, breadth; };

static Cut cutOf(Action action) {
    switch (action) {
    case Action::Thrust: return {.070f,1.06f,.5f};
    case Action::Rise: return {.100f,1.04f,.62f};
    case Action::Sweep: return {.125f,1.12f,.72f};
    case Action::Parting: return {.105f,1.04f,.58f};
    case Action::Upheaval: return {.150f,1.12f,.94f};
    case Action::Hammerfall: return {.110f,1.10f,.96f};
    case Action::Whirl: return {.165f,1.30f,.56f};
    case Action::Light: case Action::Crosscut: return {.085f,1,.78f};
    default: return {.115f,1,.78f};
    }
}

static FigureIndicators drawFigure(const Canvas& cv, const Fighter& actor, int style, bool gore, float size) {
    if (actor.health<=0 && actor.execution && !cv.silhouette && execution(cv,actor,style,gore,size)) return {};
    if (style==wizardStyle || style==sorceressStyle) {
        caster(cv,actor,style==wizardStyle ? Character::Wizard : Character::Sorceress,size);
        return {};
    }
    const bool princess=style==princessStyle;
    const bool charger=style==chargerStyle, stalker=style==stalkerStyle, caller=style==callerStyle;
    const bool knight=style==0, raker=style==1 || stalker, bulwark=style==2 || charger, wisp=style==3 || caller;
    const bool drowned=style==4, regent=style==5, tideheart=style==6, warden=style==wardenStyle;
    const bool keeper=drowned || tideheart, shell=bulwark || regent || warden, player=knight || princess;
    const bool gorgon=style==7;
    const bool dead=actor.health<=0;
    const bool warning=actor.action==Action::Windup && !dead;
    const Collapse fall(actor);
    const Roll dodge(actor);
    const Reaction hurt(actor,raker || wisp);
    const float collapse=std::max(fall.down,hurt.down);
    const auto& c=princess ? princessCostume : warden ? wardenCostume : charger ? chargerCostume
        : stalker ? stalkerCostume : caller ? callerCostume : costumes[style];
    const float scale=c.scale*size;
    const float way=actor.facing.x<0 ? -1.f : 1.f;
    const float pace=actor.pace*(1-collapse);
    const WalkCycle walk(actor.walkPhase,pace);
    const float stride=walk.stride;
    const float floatHeight=wisp ? 15+6*std::sin(actor.gait*.66f) : 0;
    const int poseStyle=stalker ? 1 : charger ? 2 : caller ? 3 : style;
    Pose p=pose(actor,stride*25,poseStyle);
    // Turning on its heel, a body narrows as it passes edge on and then shows its other side.
    const float front=std::cos(p.spin)<0 ? -way : way, girth=std::max(.55f,std::abs(std::cos(p.spin)));
    const float fallSide=std::abs(actor.recoil.x)>.1f ? std::copysign(1.f,actor.recoil.x) : -front;
    p.drop+=27*hurt.kneel;
    p.bend+=21*hurt.kneel+24*hurt.rear*(fallSide*front<0 ? -1.f : 1.f);
    p.hand=interpolate(p.hand,{30,-24},.8f*hurt.kneel);
    p.air+=hurt.air;
    if (actor.burst>0 && actor.blow==Blow::Jolt && !dead) {
        // A quick thrust snaps the body back around the spot it struck.
        const float snap=actor.burst/Fighter::burstDuration;
        p.bend+=std::copysign(19.f,actor.recoil.x*front)*snap*snap;
        p.hand.x-=9*snap*snap;
    }
    if (dead) {
        p.drop+=9*fall.buckle;
        p.bend+=fallSide*front*(9*fall.buckle+16*fall.curl);
        p.hand=interpolate(p.hand,{fallSide*front*14,-68},.55f*fall.buckle);
    }
    const float bounce=-std::abs(walk.swing)*3.6f+(1-pace)*std::sin(actor.gait*.63f)*2.1f;
    const float rollSide=std::abs(actor.aim.x)>.1f ? std::copysign(1.f,actor.aim.x) : front;
    const float turn=fallSide*(collapse*1.48f-.10f*fall.bounce)+rollSide*dodge.spin*2*pi, whip=fallSide*(fall.curl+hurt.curl);
    const float cs=std::cos(turn), sn=std::sin(turn);
    // A wisp has no body to fall: it draws in and scatters.
    const float squeeze=(1-.30f*dodge.tuck)*(dead && wisp ? 1-.8f*collapse : 1.f)*(1-.30f*hurt.flat);
    const Vec base=actor.position+Vec{18*collapse*fallSide,-32*scale+(wisp ? 0.f : 24*collapse)-4*fall.bounce+9*scale*dodge.tuck-12*dodge.hop*(1-dodge.tuck*.4f)-p.air*scale};
    const auto placed=[&](float a,float y) {
        const float b=(y+32-floatHeight*(1-collapse))*scale*squeeze;
        if (whip==0) return base+Vec{a*cs-b*sn,a*sn+b*cs};
        const float angle=turn+whip*std::clamp((-y-26)/44,-.4f,1.1f);
        return base+Vec{a*std::cos(angle)-b*std::sin(angle),a*std::sin(angle)+b*std::cos(angle)};
    };
    const auto joint=[&](float x,float y) { return placed(x*front*girth*scale*squeeze,y); };
    // A weapon is swung through the world, whichever way the body under it has turned.
    const auto held=[&](float x,float y) { return placed(x*way*scale*squeeze,y); };
    const float lift=(p.drop+bounce)*(1-collapse)+std::sin(pi*collapse)*10;
    const float lean=(p.bend+actor.recoil.x*front*actor.flash*35)*(1-collapse)+(raker ? 7.f : 0.f);
    const float breath=actor.action==Action::Idle && !dead
        ? std::sin(actor.gait*.63f)*1.8f*(1-pace) : 0;
    // The body bends from the hips, so the head travels further than the belt.
    const auto top=[&](float x,float y) {
        return joint(x+lean*std::clamp((-y-20.f)/36.f,.12f,1.3f),y+lift+breath*std::clamp((-y-35.f)/38.f,0.f,1.f));
    };
    const auto lit=[&](Color color) {
        if (dead && actor.death==Death::Burn)
            return blend(blend(color,fireGold,.7f*(1-ease(actor.fall/.24f))),outline,.72f*ease(actor.fall/.32f));
        if (dead && actor.death==Death::Freeze && !wisp)
            return blend(blend(color,{112,190,250,255},.78f*ease(actor.fall/.07f)),Color{240,252,255,255},.16f+.34f*(1-ease(actor.fall/.25f)));
        return impactLight(blend(color,cream,std::min(.34f,actor.flash*1.1f)),actor,cv.reduceFlashes);
    };
    const auto limb=[&](Vec from,Vec bend,Vec end,float width) {
        cv.segment(from,bend,width+3,outline); cv.segment(bend,end,width+3,outline);
        cv.segment(from,bend,width,lit(c.shade)); cv.segment(bend,end,width-2,lit(c.cloth));
        cv.segment(interpolate(from,bend,.19f),interpolate(from,bend,.79f),width*.29f,lit(c.cloth));
        cv.disk(bend,width*.25f,width*.25f,lit(c.plate));
        cv.segment(interpolate(bend,end,.25f),interpolate(bend,end,.69f),width*.25f,lit(c.plate));
    };
    if (!cv.posing) {
        const Vec shadow=actor.position+Vec{19*collapse*fallSide,3};
        const float high=1-std::min(.45f,p.air/130);
        cv.disk(shadow,(31*scale+14*collapse)*high,9*scale*high,alpha(outline,58));
        cv.disk(shadow,(23*scale+14*collapse)*high,5*scale*high,alpha(outline,wisp ? 64 : 104));
    }
    const Vec grip=held(p.hand.x,p.hand.y+lift);
    const auto arm=[&] {
        const Vec elbow=top(18+(p.hand.x*front*way-20)*.56f,-45+(p.hand.y+39)*.40f);
        limb(top(15,-53),elbow,grip,(shell || keeper ? 11.f : 8.f)*scale);
    };
    const auto weapon=[&] {
        if (wisp) {
            const float pulse=.5f+.5f*std::sin(actor.gait*2.7f);
            const float radius=8+4*pulse+(warning ? 7*actor.windup : 0);
            cv.disk(grip,radius*scale,radius*.84f*scale,alpha(c.accent,37));
            cv.disk(grip,radius*.6f*scale,radius*.55f*scale,alpha(c.accent,130),false);
            cv.diamond(grip,(4+pulse)*scale,c.edge);
        } else {
            const float length=(keeper || regent ? 59.f : knight || warden ? 46.f : raker ? 23.f : 41.f)*(1-.42f*dodge.tuck);
            const Vec tip=held(p.hand.x+std::cos(p.blade)*length,p.hand.y+lift+std::sin(p.blade)*length*p.plane);
            const Vec basePoint=interpolate(grip,tip,.20f);
            const Vec axis=unit(tip-grip), normal{-axis.y,axis.x};
            const auto blade=[&](float x,float y) { return tip+(axis*x+normal*y)*scale; };
            if (raker) {
                for (float claw : {-1.f,0.f,1.f}) {
                    const Vec knuckle=grip+normal*(claw*3*scale);
                    const Vec hook=tip+normal*(claw*5*scale)+axis*((1-std::abs(claw))*4*scale);
                    cv.polygon({knuckle-normal*2,knuckle+normal*2,hook+normal*2,hook-axis*(4*scale)},outline);
                    cv.segment(knuckle,hook,2.1f*scale,lit(bone));
                }
            } else if (bulwark || regent || keeper) {
                cv.segment(grip-axis*(10*scale),tip,6*scale,outline);
                cv.segment(grip-axis*(8*scale),tip,2.6f*scale,lit(c.plate));
                cv.segment(basePoint,basePoint+axis*(5*scale),3.7f*scale,lit(c.accent));
                if (tideheart) {
                    cv.segment(blade(-10,-8),blade(-10,8),5*scale,outline);
                    cv.segment(blade(-10,-8),blade(-10,8),2.3f*scale,lit(c.plate));
                    for (float tine : {-1.f,0.f,1.f}) {
                        const float y=tine*8;
                        const Vec point=blade(6-std::abs(tine)*4,y);
                        cv.polygon({blade(-14,y-3),point,blade(-14,y+3)},outline);
                        cv.segment(blade(-12,y),point,1.8f*scale,lit(c.edge));
                    }
                } else if (drowned) {
                    cv.disk(blade(-3,0),5*scale,5*scale,outline);
                    cv.disk(blade(-3,0),3*scale,3*scale,lit(c.plate),false);
                    for (float side : {-1.f,1.f}) {
                        cv.polygon({blade(-21,side*12),blade(-14,side*14),blade(-7,side*9),blade(-5,side*3),
                                    blade(-12,side*3),blade(-14,side*9)},outline);
                        cv.segment(blade(-18,side*11),blade(-13,side*11),2.8f*scale,lit(c.edge));
                        cv.segment(blade(-13,side*11),blade(-8,side*4),3.3f*scale,lit(c.plate));
                    }
                } else {
                    const float width=bulwark ? 10.f : 13.f;
                    cv.polygon({blade(-16,-width*.79f),blade(-4,-width),blade(5,-width*.61f),blade(5,width*.58f),
                                blade(-5,width),blade(-16,width*.71f)},outline);
                    cv.polygon({blade(-13,-width*.62f),blade(-4,-width*.79f),blade(2,-width*.53f),blade(2,width*.48f),
                                blade(-5,width*.78f),blade(-13,width*.55f)},lit(c.plate));
                    cv.polygon({blade(-12,-width*.51f),blade(-4,-width*.72f),blade(-4,width*.65f),blade(-12,width*.48f)},
                               lit(c.shade));
                    cv.segment(blade(1,-width*.49f),blade(1,width*.45f),2*scale,lit(c.edge));
                    cv.diamond(blade(-7,0),2.5f*scale,c.accent);
                }
            } else {
                const Vec wide=interpolate(basePoint,tip,.72f);
                const float width=(princess ? 3.2f : gorgon ? 5.7f : 4.7f)*scale;
                const Vec end=gorgon ? tip-normal*(6*scale) : tip;
                cv.segment(grip-axis*(5*scale),basePoint,6*scale,outline);
                cv.segment(grip-axis*(4*scale),basePoint,3*scale,lit(c.shade));
                cv.diamond(grip-axis*(6*scale),2.8f*scale,c.accent);
                cv.polygon({basePoint-normal*(width+2),wide-normal*(width+2),end+axis*(2*scale),
                            wide+normal*(width+2),basePoint+normal*(width+2)},outline);
                cv.polygon({basePoint-normal*width,wide-normal*width,end,wide+normal*width,basePoint+normal*width},lit(c.plate));
                cv.polygon({basePoint,wide,end,wide+normal*width,basePoint+normal*width},lit(c.cloth));
                cv.segment(basePoint-normal*(width*.7f),end,actor.charged ? 3 : 1.65f*scale,actor.charged ? teal : c.edge);
                cv.segment(basePoint+axis*(4*scale),wide,1.1f*scale,lit(c.edge));
                cv.segment(basePoint-normal*(8*scale),basePoint+normal*(8*scale),4.6f*scale,outline);
                cv.segment(basePoint-normal*(7*scale),basePoint+normal*(7*scale),2.3f*scale,c.accent);
                if (gore && actor.stainedBlade) cv.segment(wide+normal*2,end,2,alpha(blood,190));
            const auto* blow=player && !dead ? attackProfile(actor.action) : nullptr;
            const float glint=blow && blow->heavy ? 1-std::abs(actor.timer-swingStart(*blow)+.035f)/.05f : 0;
            if (glint>0 && !cv.silhouette) {
                // The edge catches the light at the top of a heavy swing.
                const float ray=(6+13*glint)*scale;
                for (const Vec d : {Vec{1,0},Vec{0,1}}) cv.segment(tip-d*ray,tip+d*ray,cv.grid(),cream);
                cv.diamond(tip,(3+3*glint)*scale,cream);
            }
            }
        }
    };
    // The path that the weapon has just taken. A swing around the body passes behind it as well as in front.
    const auto trail=[&](bool behind) {
        const auto* attack=player ? attackProfile(actor.action) : nullptr;
        if (dead || cv.posing || (!attack && actor.action!=Action::Strike)) return;
        Canvas bare=cv;
        bare.form=nullptr;
        const Cut cut=attack ? cutOf(actor.action) : Cut{.085f,1,shell || keeper ? .62f : .78f};
        const float start=attack ? swingStart(*attack) : -.09f, end=attack ? attack->activeEnd : .09f;
        // There is no trail until the weapon moves, nor once it has come to rest.
        if (actor.timer<=start || actor.timer-cut.span>=end) return;
        const float length=(wisp ? 40.f : keeper || regent ? 66.f : knight || warden ? 50.f : raker ? 27.f : 46.f)*cut.stretch;
        const Color hue=actor.charged ? teal : !player ? threatColor(cv.accessible) : actor.action==Action::Finisher ? amber
            : heroHue(style);
        constexpr int samples=25;
        std::array<Swipe,samples> path;
        for (int i=0;i<samples;++i) {
            Fighter then=actor;
            then.timer=std::clamp(actor.timer-cut.span*i/(samples-1),start,end);
            const Pose q=pose(then,0,poseStyle);
            const Vec since=attack ? actor.aim*(swingTravel(*attack,actor.timer)-swingTravel(*attack,then.timer)) : Vec{};
            const float hold=q.drop*(1-collapse)+bounce-(q.air-p.air);
            const auto at=[&](float reach) {
                return held(q.hand.x+std::cos(q.blade)*reach,q.hand.y+hold+std::sin(q.blade)*reach*q.plane)-since;
            };
            path[static_cast<std::size_t>(i)]={at(length),at(0),q.plane<1 && std::sin(q.blade)<0};
        }
        if (actor.action==Action::Lunge || actor.action==Action::Thrust) {
            const bool quick=actor.action==Action::Thrust;
            const float since=(actor.timer-attack->impact)/(quick ? .11f : .16f);
            if (!behind) thrust(bare,path[samples-1].grip,path[0].tip,hue,1-ease(since),quick ? .52f : 1.f);
        } else if (raker) {
            // Three claws leave three cuts.
            for (int claw=0;claw<3;++claw) {
                auto scratch=path;
                for (auto& at : scratch) at.tip=interpolate(at.grip,at.tip,1.75f-claw*.52f);
                smear(bare,scratch.data(),samples,hue,.30f,behind);
            }
        } else smear(bare,path.data(),samples,hue,cut.breadth,behind);
    };
    const bool away=p.plane<1 && std::sin(p.blade)<0;
    trail(true);
    if (away) {
        arm();
        weapon();
    }
    if (dead && wisp) {
        const float age=actor.fall/.7f;
        if (!cv.posing) for (int i=0;i<16 && age<1;++i) {
            const float a=random(i,861)*2*pi, out=(8+52*random(i,862))*ease(age*1.5f);
            const Vec mote=actor.position+Vec{std::cos(a)*out,-46*scale+std::sin(a)*out*.8f-60*age*random(i,863)};
            const float g=cv.grid()*(i%3==0 && age<.6f ? 2.f : 1.f);
            cv.rect(mote.x,mote.y,g,g,alpha(i%2 ? c.accent : c.edge,static_cast<Uint8>(255*(1-age))));
        }
        if (collapse>.92f) return {};
    }
    const float clothPhase=actor.gait*1.28f;
    const float flutter=(6*std::sin(clothPhase)+9*pace+.38f*p.bend)*(1-collapse);
    // Taper the free hem and carry a travelling fold out from the fixed clasp.
    const auto streamer=[&](Vec clasp,float reach,float drop,float breadth,float phase,Color silk,Color trim) {
        reach*=1-.55f*dodge.tuck;
        Vec upper=top(clasp.x,clasp.y), lower=top(clasp.x,clasp.y+breadth*.35f);
        for (int i=1;i<=9;++i) {
            const float t=i/9.f;
            const float sway=std::sin(clothPhase*.68f+phase-6*t)*t*(4+5*pace)*(1-collapse);
            const float x=clasp.x-(reach+pace*6)*t;
            const float y=clasp.y+drop*t-std::sin(t*pi)*8+sway;
            const Vec high=top(x,y), low=top(x+2*t,y+breadth*(1-t)*(.4f+std::sin(t*pi)));
            const auto ridge=lit(blend(silk,trim,.21f+.14f*std::sin(phase+t*8)));
            const auto fold=lit(blend(silk,outline,.44f));
            cv.facet(upper,high,lower,ridge,ridge,fold);
            cv.facet(high,low,lower,ridge,fold,fold);
            cv.line(upper,high,alpha(trim,185));
            upper=high;
            lower=low;
        }
    };
    const bool headVisible=!gore || !dead || actor.death!=Death::Cleave;
    if (knight && headVisible) {
        streamer({-2,-83},41,10,9,.4f,{27,130,131,255},c.edge);
        streamer({-3,-82},31,17,7,1.8f,c.cloth,c.accent);
    } else if (princess) {
        streamer({-13,-58},45,22,17,.4f,c.cloth,c.accent);
        streamer({-13,-57},43,36,12,2.1f,{119,45,91,255},c.edge);
    } else if (wisp) {
        for (int i=0;i<3;++i)
            streamer({-7.f,-69.f+10*i},34+i*4.f,20+i*4.f,7,.9f*i,c.cloth,c.accent);
    } else if (raker) {
        for (int i=0;i<5;++i) {
            const float y=-74+i*6.f;
            const Vec root=top(-9,y), barb=top(-24-i*2.f,y-10+flutter*.26f);
            cv.facet(root,barb,top(-14,y+11),c.edge,c.accent,lit(c.shade));
            cv.line(root,barb,lit(c.edge));
        }
    } else if (warden || regent || keeper) {
        streamer({-17,-65},41,30,19,1.7f,c.shade,c.plate);
        streamer({-16,-62},31,41,12,.3f,c.cloth,c.edge);
    }
    if (gorgon && headVisible) {
        // A flared cobra hood frames the moving snakes without covering the face.
        for (float side : {-1.f,1.f}) {
            const Vec crown=top(2,-81), lip=top(2+side*23,-77), cheek=top(2+side*27,-65);
            const Vec clasp=top(1,-41);
            cv.facet(crown,lip,clasp,c.plate,lit(c.edge),c.shade);
            cv.facet(lip,cheek,clasp,lit(c.edge),c.cloth,c.shade);
            cv.segment(lip,cheek,1.4f*scale,c.accent);
            for (int j=0;j<3;++j) {
                const Vec scaleTip=top(2+side*(20-2*j),-70+6*j);
                cv.diamond(scaleTip,(3.4f-j*.4f)*scale,c.shade);
                cv.diamond(scaleTip,1.35f*scale,c.edge);
            }
        }
    }
    if (princess) {
        cv.polygon({top(-19,-56),top(3,-53),joint(7,-14),joint(-20-flutter,-6),joint(-36-flutter,-16)},outline);
        cv.polygon({top(-17,-54),top(0,-51),joint(3,-16),joint(-20-flutter,-9),joint(-32-flutter,-17)},lit(c.cloth));
        cv.polygon({top(-17,-54),top(-10,-52),joint(-12-flutter,-17),joint(-32-flutter,-17)},lit(c.shade));
        cv.segment(joint(-31-flutter,-17),joint(-20-flutter,-9),1.6f*scale,c.accent);
        cv.segment(joint(-20-flutter,-9),joint(3,-16),1.6f*scale,c.accent);
    } else if (knight) {
        const float tip=(-43-flutter)*(1-.42f*dodge.tuck), hem=-14-3*std::cos(clothPhase)-2*pace;
        cv.polygon({top(-17,-60),top(3,-53),joint(-8,-26),joint(tip+19,hem-4),
                    joint(tip,hem),interpolate(joint(tip,hem),top(-17,-60),.46f)},outline);
        cv.polygon({top(-17,-56),top(-3,-53),joint(-11,-28),joint(tip+18,hem-6),joint(tip+4,hem-4)},lit(c.cloth));
        cv.polygon({top(-16,-55),top(-9,-54),joint(tip+18,hem-6),joint(tip+4,hem-4)},lit(c.shade));
        cv.segment(joint(tip+6,hem-5),joint(tip+20,hem-7),1.6f*scale,lit(c.edge));
    } else if (keeper || wisp) {
        const float tail=wisp ? 7.f : keeper ? 14.f : 2.f;
        for (int i=0;i<3;i++) {
            const float x=-20+i*11.f, y=-11+i*3.f;
            cv.polygon({top(x,-56),top(x+14,-53),joint(x+9,y),joint(x-flutter*.84f,y+tail),
                        joint(x-11-flutter,y-12)},i%2==0 ? c.shade : c.cloth);
            cv.line(top(x+4,-50),joint(x-3-flutter*.7f,y+tail-4),alpha(c.edge,137));
        }
    }
    if (gorgon) {
        Vec previous=top(-7,-33);
        for (int i=1;i<=11;i++) {
            const float wave=std::sin(actor.gait*.92f-i*.61f)*(6+5*pace)*(1-collapse);
            const Vec end=joint(-5-i*5.45f,-27+i*2.85f+wave);
            const float width=24-i*1.82f;
            cv.segment(previous,end,width+3,outline);
            cv.segment(previous,end,width,lit(c.shade));
            cv.segment(previous,end,width*.78f,lit(c.cloth));
            const Vec along=unit(end-previous), across{-along.y,along.x};
            const Vec center=interpolate(previous,end,.53f);
            cv.segment(center-across*(width*.31f),center+across*(width*.11f),width*.22f,lit(c.plate));
            cv.line(center,center+across*(width*.31f),lit(c.edge));
            previous=end;
        }
    } else if (!wisp) {
        for (int i : {-1,1}) {
            const float open=std::abs(p.bend)*.29f;
            const float step=stride*(raker ? 24.f : shell ? 14.f : 20.f)*i;
            const float footLift=walk.lift(i)*(raker ? 13.f : 10.f)+std::min(1.f,p.air/24)*(i>0 ? 19.f : 5.f)
                +hurt.kick*(i>0 ? 24.f : 15.f);
            const float footX=i*(9+open)+step+(i>0 ? p.step : -p.step*.55f)-hurt.kick*fallSide*front*(i>0 ? 23.f : 13.f);
            const float footY=-footLift-std::max(0.f,p.drop-12)*.48f+i*1.5f-1.5f;
            const Vec foot=joint(footX,footY);
            const Vec knee=joint(footX*.72f+6+lean*.12f,-16+p.drop*.30f-footLift*.40f);
            const float armorWidth=(keeper || shell ? 11.f : 8.5f)*scale;
            limb(top(i*8,-28),knee,foot,armorWidth);
            cv.segment(knee,interpolate(knee,foot,.68f),4.4f*scale,lit(i<0 ? c.cloth : c.plate));
            cv.diamond(knee,3.8f*scale,lit(i<0 ? c.plate : c.edge));
            cv.polygon({joint(footX-4,footY-3),joint(footX+4,footY-4),joint(footX+11,footY-1),
                        joint(footX+11,footY+3),joint(footX-5,footY+3)},outline);
            cv.segment(joint(footX-2,footY),joint(footX+8,footY+1),2.5f*scale,lit(i<0 ? c.cloth : c.plate));
        }
    } else {
        for (int i=0;i<5;i++) {
            const Vec root=top(-19+i*9.f,-40);
            const Vec tip=joint(-26+i*10.f+std::sin(actor.gait+i)*11,-8+i%2*13.f);
            cv.polygon({root,root+Vec{9*front,2},tip},alpha(c.cloth,204));
            cv.segment(interpolate(root,tip,.45f),tip,2*scale,alpha(c.edge,133));
        }
    }

    if (princess && headVisible) {
        const Vec braid=top(-19-flutter*.44f,-63);
        const Vec tail=top(-24-flutter*.9f,-42);
        cv.segment(top(-9,-75),braid,11*scale,outline);
        cv.segment(braid,tail,9*scale,outline);
        cv.segment(top(-10,-74),braid,7*scale,{94,53,53,255});
        cv.segment(braid,tail,5*scale,{127,69,55,255});
        for (int i=0;i<5;++i) {
            const Vec braidKnot=interpolate(braid,tail,(i+.5f)/5);
            cv.line(braidKnot+Vec{-2*front,-1}*scale,braidKnot+Vec{2*front,2}*scale,{174,108,66,255});
        }
        cv.diamond(tail,3*scale,c.accent);
    }
    if (bulwark) {
        cv.polygon({top(1,-73),top(-23,-75),top(-41,-55),top(-38,-31),top(-23,-19),top(-4,-25)},outline);
        cv.polygon({top(-3,-69),top(-22,-71),top(-36,-54),top(-33,-33),top(-22,-24),top(-7,-29)},lit(c.shade));
        for (int i=0;i<4;++i) {
            const float y=-67+i*10.f, edge=-22-11*std::sin((i+.4f)*.76f);
            cv.polygon({top(-9,y-6),top(edge,y-4),top(edge-4,y+1),top(edge+4,y+6),top(-11,y+3)},
                       lit(i%2==0 ? c.plate : c.cloth));
            cv.segment(top(edge-2,y),top(-12,y-4),1.4f*scale,lit(c.edge));
            cv.facet(top(edge-2,y+1),top(-13,y-4),top(edge+4,y+5),lit(c.edge),lit(c.plate),lit(c.shade));
            cv.line(top(edge+4,y),top(edge+9,y-2),lit(c.accent));
        }
    }
    if (princess) {
        cv.polygon({top(-20,-55),top(1,-64),top(19,-53),top(12,-36),top(18,-23),top(-19,-26),top(-13,-38)},outline);
        cv.facet(top(-16,-54),top(1,-60),top(-1,-39),lit(c.edge),lit(c.plate),lit(c.cloth));
        cv.facet(top(1,-60),top(15,-51),top(-1,-39),lit(c.plate),lit(c.edge),lit(c.shade));
        cv.polygon({top(-21,-54),top(-16,-62),top(-5,-56),top(-12,-47)},lit(c.plate));
        cv.polygon({top(8,-57),top(17,-57),top(23,-51),top(16,-44)},lit(c.plate));
        cv.segment(top(-13,-54),top(1,-45),2*scale,c.edge);
        cv.segment(top(1,-45),top(12,-52),2*scale,c.edge);
        cv.polygon({top(-13,-50),top(0,-43),top(13,-49),top(8,-39),top(-8,-39)},lit(c.shade));
        cv.segment(top(-13,-50),top(0,-43),1.2f*scale,c.accent);
        cv.segment(top(0,-43),top(13,-49),1.2f*scale,c.accent);
        cv.diamond(top(0,-45),2.3f*scale,lit(c.edge));
        cv.polygon({top(-11,-37),top(11,-37),top(14,-26),top(2,-23),top(-15,-29)},lit(c.cloth));
        cv.segment(top(-12,-36),top(11,-36),2*scale,c.accent);
        cv.diamond(top(1,-35),3.2f*scale,c.accent);
    } else {
        cv.polygon({top(-24,-57),top(3,-65),top(22,-52),top(17,-32),top(5,-23),top(-20,-34)},outline);
        cv.polygon({top(-21,-55),top(3,-61),top(18,-51),top(13,-34),top(4,-27),top(-17,-36)},lit(c.cloth));
    }
    if (shell) {
        for (int i=0;i<4;i++) {
            const float y=-59+i*8.f;
            cv.polygon({top(-25+i*2.f,y),top(-13,y-8),top(13,y-3),top(22-i*2.f,y+3),top(-13,y+8)},lit(i%2==0 ? c.plate : c.cloth));
            cv.line(top(-24+i*2.f,y),top(11,y-3),c.edge);
            cv.segment(top(-11,y+6),top(14,y+3),1.8f*scale,lit(c.shade));
            cv.diamond(top(12,y-2),1.55f*scale,lit(c.edge));
        }
        if (regent || warden) {
            const float width=warden ? 9.f : 6.f;
            cv.polygon({top(-8,-57),top(0,-63),top(9,-54),top(0,-34)},outline);
            cv.polygon({top(-width,-55),top(0,-60),top(width,-53),top(0,-39)},lit(c.shade));
            cv.segment(top(0,-58),top(2,-50),2*scale,c.accent);
            cv.segment(top(2,-50),top(-1,-46),2*scale,c.accent);
            cv.segment(top(-1,-46),top(0,-41),1.7f*scale,c.accent);
        }
    } else if (raker) {
        for (int i=0;i<4;i++) {
            const float y=-59+i*6.f;
            cv.polygon({top(-18,y+4),top(-30,y-7),top(-11,y-1)},lit(i%2==0 ? c.edge : c.plate));
            cv.segment(top(-14,y+4),top(2,y+7),2*scale,c.shade);
            cv.segment(top(2,y+7),top(17,y),2*scale,lit(c.plate));
        }
    } else if (!princess) {
        cv.polygon({top(-24,-56),top(-15,-63),top(14,-56),top(18,-49),top(-6,-43)},lit(c.plate));
        cv.line(top(-21,-55),top(-14,-60),c.edge);
        cv.segment(top(11,-53),top(-9,-32),4*scale,c.shade);
        cv.segment(top(-17,-34),top(14,-32),4*scale,outline);
        cv.diamond(top(0,-34),3*scale,c.accent);
        for (int i=0;i<3;i++) cv.diamond(top(-10+i*7.f,-47-i*2.f),1.25f*scale,c.edge);
        if (knight) {
            cv.polygon({top(-16,-54),top(-4,-59),top(14,-53),top(8,-38),top(-7,-41)},lit(c.plate));
            cv.polygon({top(0,-57),top(14,-53),top(8,-38),top(1,-43)},lit(c.cloth));
            cv.facet(top(-4,-59),top(1,-43),top(-12,-52),lit(c.edge),lit(c.shade),lit(c.plate));
            cv.facet(top(-4,-59),top(14,-53),top(1,-43),lit(c.edge),lit(c.plate),lit(c.cloth));
            cv.segment(top(-13,-53),top(-4,-57),2*scale,lit(c.edge));
            cv.segment(top(-4,-57),top(9,-54),1.6f*scale,lit(c.edge));
            cv.segment(top(-7,-40),top(8,-36),2*scale,lit(c.shade));
            cv.diamond(top(0,-49),3*scale,c.accent);
            cv.diamond(top(0,-49),1.4f*scale,c.edge);
        } else if (tideheart || wisp) {
            const Vec core=top(5,-48);
            cv.disk(core,13*scale,11*scale,alpha(c.accent,31));
            cv.diamond(core,9*scale,outline);
            cv.diamond(core,6.6f*scale,c.accent);
            cv.diamond(core+Vec{-1,-2}*scale,2.4f*scale,cream);
        } else if (drowned) {
            for (int i=0;i<3;++i)
                cv.segment(top(-12,-47+i*3.f),top(12,-51+i*3.f),1.35f*scale,lit(c.edge));
        } else if (gorgon) {
            cv.segment(top(-14,-57),top(0,-43),2*scale,lit(c.edge));
            cv.segment(top(0,-43),top(15,-54),2*scale,lit(c.edge));
            cv.diamond(top(0,-43),3.7f*scale,c.accent);
        }
    }
    if (player) {
        const Vec split=joint(0,-14), left=top(-9,-32), right=top(10,-32);
        const Vec tail=joint(-9-flutter*.43f,-9), hem=joint(5-flutter*.24f,-12);
        cv.facet(left,right,split,lit(c.plate),lit(c.shade),lit(c.cloth));
        cv.facet(left,split,tail,lit(c.cloth),lit(c.shade),lit(c.cloth));
        cv.facet(split,right,hem,lit(c.shade),lit(c.plate),lit(c.cloth));
        cv.line(left,tail,lit(c.accent));
        cv.line(tail,split,lit(c.accent));
        cv.segment(top(-10,-33),top(11,-33),2.6f*scale,lit(c.shade));
        cv.diamond(top(1,-33),2.2f*scale,lit(c.accent));
    }
    if (gore && actor.wounds>0) {
        for (int i=0;i<actor.wounds;i++) {
            const Vec a=top(-14+i*7.f,-40-i%2*12.f);
            cv.segment(a,a+Vec{4*front,12},3.f*scale,bloodDark);
            cv.line(a,a+Vec{3*front,7},blood);
        }
    }

    if (princess && headVisible) {
        const Color skin{198,130,96,255};
        cv.disk(top(1,-71),12*scale,13*scale,outline);
        cv.polygon({top(-6,-76),top(8,-78),top(11,-70),top(14,-66),top(10,-64),top(8,-58),top(-2,-59),top(-7,-66)},lit(skin));
        cv.polygon({top(-7,-70),top(1,-73),top(1,-63),top(8,-60),top(3,-58),top(-2,-59),top(-7,-66)},lit({148,84,76,255}));
        cv.line(top(7,-66),top(12,-66),lit({244,179,128,255}));
        cv.line(top(5,-61),top(9,-62),lit({116,54,67,255}));
        cv.polygon({top(-11,-69),top(-10,-78),top(-3,-83),top(9,-81),top(12,-75),top(1,-75),top(-5,-66),top(-8,-61)},lit({93,48,53,255}));
        cv.polygon({top(-10,-76),top(-7,-82),top(-3,-78),top(3,-86),top(7,-78),top(12,-82),top(12,-74),top(-6,-73)},lit(c.accent));
        cv.facet(top(3,-86),top(7,-77),top(1,-76),cream,lit(c.accent),lit({152,79,49,255}));
        cv.segment(top(-7,-74),top(12,-76),1.7f*scale,lit({164,100,58,255}));
        cv.diamond(top(3,-78),2.1f*scale,c.cloth);
        cv.facet(top(2,-70),top(8,-67),top(1,-63),lit({230,160,119,255}),lit(skin),lit({169,95,80,255}));
        cv.segment(top(5,-70),top(10,-71),1.5f*scale,outline);
        cv.line(top(7,-69),top(9,-69),c.edge);
        cv.segment(top(-3,-65),top(-4,-60),1.3f*scale,c.accent);
        cv.diamond(top(-4,-60),1.7f*scale,c.accent);
    } else if (headVisible && wisp) {
        const Vec halo=top(1,-71);
        cv.disk(halo,22*scale,20*scale,alpha(c.accent,39));
        cv.polygon({top(-20,-60),top(-12,-83),top(3,-88),top(18,-77),top(19,-61),top(8,-57)},outline);
        cv.polygon({top(-17,-62),top(-10,-81),top(3,-85),top(15,-75),top(17,-63),top(4,-59)},lit(c.plate));
        cv.polygon({top(-8,-71),top(4,-79),top(13,-72),top(12,-63),top(2,-61)},outline);
        cv.segment(top(5,-70),top(12,-70),2*scale,c.accent);
        const float charge=warning ? actor.windup : .35f;
        for (int i=0;i<5;++i) {
            const float a=actor.gait*.78f+i*2*pi/5;
            const Vec mote=top(-2+26*std::cos(a),-62+20*std::sin(a));
            cv.diamond(mote,(1.2f+1.4f*charge)*scale,alpha(c.accent,143+i*16));
        }
    } else if (headVisible) {
        const Vec head=top(raker ? 12.f : 2.f,-67);
        cv.disk(head,13*scale,(wisp ? 13 : 11)*scale,outline);
        cv.polygon({top(-9,-66),top(-7,-77),top(7,-79),top(14,-70),top(15,-63),top(2,-56)},lit(c.plate));
        cv.polygon({top(-6,-72),top(12,-70),top(14,-64),top(5,-61),top(-1,-64)},outline);
        cv.segment(top(3,-69),top(12,-68),2.3f*scale,c.accent);
        cv.line(top(-4,-75),top(6,-77),c.edge);
        if (raker) {
            cv.polygon({top(-5,-66),top(-21,-87),top(-9,-85),top(4,-76)},outline);
            cv.polygon({top(-6,-70),top(-17,-83),top(-8,-81),top(1,-75)},lit(c.plate));
            cv.polygon({top(2,-64),top(13,-73),top(27,-67),top(24,-58),top(11,-54)},outline);
            cv.polygon({top(5,-64),top(15,-70),top(25,-65),top(19,-61),top(12,-60)},lit(c.edge));
            cv.segment(top(7,-73),top(16,-71),2.2f*scale,c.accent);
            for (int i=0;i<3;++i)
                cv.polygon({top(12+4*i,-62),top(15+4*i,-62),top(14+4*i,-57)},bone);
        }
        if (gorgon) {
            for (int i=0;i<7;i++) {
                const float f=static_cast<float>(i);
                const float flick=std::sin(actor.gait*.82f-f*.92f)*(1-collapse);
                const float spread=warning ? actor.windup*5 : 0;
                const Vec root=top(-11+f*3.7f,-74);
                const Vec bend=top(-28+f*7.7f,-82-std::sin(f*.53f)*14+4*flick);
                const Vec neck=top(-34+f*10.1f+(f-3)*spread*.30f,-87-std::sin(f*.5f)*16+8*flick);
                const Vec jaw=unit(neck-bend+Vec{front*(i<3 ? -9.f : 9.f),5});
                const Vec end=neck+jaw*(6*scale);
                cv.segment(root,bend,6.6f*scale,outline);
                cv.segment(bend,neck,6.3f*scale,outline);
                cv.segment(root,bend,3.9f*scale,lit(c.cloth));
                cv.segment(bend,neck,3.7f*scale,lit(i%2==0 ? c.plate : c.cloth));
                cv.disk(bend,1.8f*scale,1.8f*scale,lit(c.cloth));
                cv.segment(neck,end,6.3f*scale,outline);
                cv.segment(neck,end,4.4f*scale,lit(c.plate));
                cv.diamond(interpolate(neck,end,.61f),1.5f*scale,c.accent);
            }
            // A pale face, so that the eye is the first thing seen under the snakes.
            cv.polygon({top(-9,-74),top(4,-84),top(15,-77),top(15,-70),top(20,-65),top(14,-56),top(3,-54),top(-8,-62)},outline);
            cv.polygon({top(-5,-74),top(4,-80.5f),top(11.5f,-75),top(12,-70.5f),top(16.5f,-65.8f),top(12.4f,-64.2f),
                        top(12.6f,-61),top(9,-57.6f),top(2,-57.4f),top(-4,-64)},lit(c.edge));
            cv.polygon({top(-5,-74),top(0,-77.5f),top(1.5f,-67),top(6,-59.5f),top(2,-57.4f),top(-4,-64)},lit(c.plate));
            for (Vec spot : {Vec{-1.4f,-69},Vec{.6f,-64.5f},Vec{-2,-65}}) cv.diamond(top(spot.x,spot.y),1.6f*scale,lit(c.cloth));
            cv.segment(top(3.5f,-71),top(12,-70.4f),5*scale,outline);
            cv.segment(top(2,-75.2f),top(13,-72.6f),2.6f*scale,outline);
            cv.glow(top(8,-70.6f),(warning ? 15.f : 9.f)*scale,(warning ? 12.f : 7.f)*scale,alpha(c.accent,warning ? 150 : 84));
            cv.segment(top(5.4f,-70.8f),top(11,-70.4f),3*scale,warning ? cream : c.accent);
            cv.segment(top(8.6f,-72.2f),top(8.6f,-69),1.1f*scale,outline);
            cv.segment(top(12.4f,-69),top(15,-66.4f),1.5f*scale,lit(cream));
            cv.segment(top(7.4f,-61.4f),top(12.4f,-62),2.1f*scale,lit({122,38,62,255}));
            cv.segment(top(10.6f,-60.8f),top(10.6f,-59),1.1f*scale,cream);
            cv.segment(top(-8,-73.5f),top(10,-81),3*scale,lit(brass));
            cv.diamond(top(5,-79.4f),4*scale,outline);
            cv.diamond(top(5,-79.4f),2.9f*scale,c.accent);
        }
        if (shell || keeper) {
            if (warden || regent || tideheart) {
                for (int i=0;i<5;++i) {
                    const float x=-15+i*7.2f, y=-94+std::abs(i-2)*4.f;
                    const Vec tip=top(x+(i-2)*(tideheart ? 4.5f : 1.5f),y-(warden ? 6.f : 0.f));
                    cv.polygon({top(x-5,-76),tip,top(x+4,-77)},outline);
                    cv.polygon({top(x-3,-77),interpolate(tip,top(x,-81),.14f),top(x+3,-77)},
                               lit(i%2==0 ? c.plate : c.edge));
                }
            } else {
                cv.polygon({top(-8,-72),top(-21,-91),top(1,-78)},lit(c.plate));
                cv.polygon({top(5,-76),top(17,-91),top(13,-74)},lit(c.edge));
            }
            cv.segment(top(-6,-72),top(13,-70),3.7f*scale,outline);
            cv.segment(top(3,-71),top(12,-70),1.9f*scale,c.accent);
            if (drowned || regent) {
                for (int i=0;i<3;++i)
                    cv.segment(top(-1+i*3.f,-64),top(-2+i*3.f,-59),1.25f*scale,lit(c.shade));
            }
            if (warden) {
                cv.polygon({top(-4,-69),top(4,-67),top(13,-69),top(9,-58),top(1,-56)},lit(c.cloth));
                cv.polygon({top(4,-67),top(13,-69),top(9,-58),top(5,-57)},lit(c.plate));
                cv.line(top(4,-67),top(5,-57),c.edge);
            }
        }
        if (knight) {
            cv.polygon({top(-17,-73),top(-12,-81),top(1,-88),top(13,-79),top(14,-66),
                        top(9,-57),top(-9,-56),top(-15,-63)},outline);
            cv.polygon({top(-13,-73),top(-9,-80),top(1,-84),top(10,-77),top(11,-67),
                        top(7,-60),top(-8,-59),top(-12,-64)},lit(c.plate));
            cv.facet(top(1,-84),top(10,-77),top(-2,-66),lit(c.edge),lit(c.plate),lit(c.shade));
            cv.facet(top(-12,-69),top(-2,-66),top(-8,-59),lit(c.plate),lit(c.edge),lit(c.shade));
            cv.polygon({top(-9,-79),top(1,-84),top(10,-77),top(-1,-77),top(-6,-69),top(-12,-70)},lit(c.edge));
            cv.polygon({top(-2,-74),top(12,-72),top(11,-65),top(5,-63),top(-2,-67)},lit(c.shade));
            cv.segment(top(0,-71),top(11,-70),2*scale,outline);
            cv.line(top(5,-71),top(10,-70),c.accent);
            cv.segment(top(-1,-74),top(13,-72),1.7f*scale,lit(c.edge));
            cv.facet(top(12,-68),top(8,-59),top(1,-63),lit(c.plate),lit(c.shade),lit(c.edge));
            for (int i=0;i<3;++i) cv.line(top(i*3,-64),top(i*3-1,-61),c.shade);
            cv.disk(top(-9,-68),1.65f*scale,1.65f*scale,c.accent);
        }
    } else {
        cv.disk(top(1,-58),9*scale,4*scale,bloodDark);
        cv.segment(top(-6,-58),top(8,-57),2*scale,blood);
    }

    const float raised=ease(actor.shieldRaise)*(1-collapse);
    const float rebound=actor.shieldImpact*raised;
    const Vec elbow=interpolate({-22,-43},{4,-43},raised);
    const Vec offhand=interpolate(interpolate({-23-stride*4-p.bend*.35f,-28-p.drop*.27f},{24-7*rebound,-48},raised),{-7,-40},dodge.tuck);
    const Vec farElbow=top(elbow.x,elbow.y);
    const Vec farHand=player ? top(offhand.x,offhand.y) : top(-19,-24);
    limb(top(-14,-54),farElbow,farHand,7*scale);
    if (player) {
        const Vec lamp=top(11,-24);
        cv.segment(top(11,-33),lamp,2,outline);
        for (int i=3;i>0;i--) cv.disk(lamp,5.f+i*4,5.f+i*4,alpha(amber,8));
        cv.rect(lamp.x-5,lamp.y-6,10,12,outline);
        cv.rect(lamp.x-3,lamp.y-4,6,8,amber);
        cv.line(lamp+Vec{-3,-5},lamp+Vec{3,-5},cream);
    }
    if (!away) arm();
    if (player || shell || keeper) {
        cv.polygon({top(8,-55),top(13,-63),top(23,-59),top(27,-52),top(18,-45)},outline);
        cv.polygon({top(11,-55),top(14,-60),top(22,-56),top(23,-52),top(18,-48)},lit(c.plate));
        cv.segment(top(14,-60),top(22,-56),1.46f*scale,lit(c.edge));
        cv.facet(top(14,-60),top(22,-56),top(17,-49),lit(c.edge),lit(c.plate),lit(c.shade));
        cv.facet(top(9,-54),top(17,-49),top(14,-46),lit(c.plate),lit(c.accent),lit(c.shade));
        cv.diamond(top(17,-53),1.5f*scale,lit(c.edge));
    }
    if (!away) weapon();
    if (player) {
        const float tilt=-.20f+.27f*raised-.19f*rebound;
        const float cTilt=std::cos(tilt), sTilt=std::sin(tilt);
        const auto shield=[&](float x,float y) {
            return top(offhand.x+x*cTilt-y*sTilt,offhand.y+x*sTilt+y*cTilt);
        };
        const Color rim=blend(princess ? c.accent : Color{177,133,78,255},cream,rebound*.82f);
        const Color face=blend(princess ? c.cloth : Color{42,94,99,255},
                               princess ? c.edge : Color{100,153,155,255},rebound*.65f);
        cv.polygon({shield(-17,-18),shield(0,-23),shield(17,-18),shield(17,4),
                    shield(11,14),shield(0,22),shield(-11,14),shield(-17,4)},outline);
        cv.polygon({shield(-15,-16),shield(0,-20),shield(15,-16),shield(15,4),
                    shield(9,12),shield(0,19),shield(-9,12),shield(-15,4)},rim);
        cv.polygon({shield(-12,-13),shield(0,-16),shield(12,-13),shield(12,3),
                    shield(7,10),shield(0,15),shield(-7,10),shield(-12,3)},face);
        cv.facet(shield(-12,-13),shield(0,-16),shield(0,14),blend(face,c.edge,.44f),face,blend(face,outline,.46f));
        cv.facet(shield(0,-16),shield(12,-13),shield(0,14),face,blend(face,outline,.38f),blend(face,outline,.46f));
        if (princess) {
            for (int i=0;i<8;++i) {
                const float a=i*pi/4, ray=i%2==0 ? 11.f : 7.f;
                cv.facet(shield(ray*std::cos(a),ray*std::sin(a)),shield(2.5f*std::cos(a+.8f),2.5f*std::sin(a+.8f)),
                         shield(0,0),lit(c.edge),rim,lit(c.plate));
            }
        } else {
            cv.facet(shield(0,-10),shield(-10,-5),shield(-2,-6),cream,rim,face);
            cv.facet(shield(0,-10),shield(10,-5),shield(2,-6),cream,rim,face);
            cv.facet(shield(0,-8),shield(4,8),shield(-4,8),cream,rim,lit(c.plate));
            cv.segment(shield(-6,10),shield(6,10),1.4f*scale,rim);
        }
        cv.diamond(shield(0,0),4*scale,actor.guard==1 ? teal : rim);
        cv.diamond(shield(0,0),1.6f*scale,cream);
        for (float side : {-1.f,1.f}) {
            cv.disk(shield(12*side,-13),1.45f*scale,1.45f*scale,cream);
            cv.disk(shield(13*side,1),1.22f*scale,1.22f*scale,rim);
            cv.disk(shield(6*side,11),1.12f*scale,1.12f*scale,rim);
        }
    }
    if (!dead && caller && actor.action==Action::Breathe) {
        const Vec focus=top(p.hand.x,p.hand.y-12);
        const float pulse=.5f+.5f*std::sin(actor.timer*34);
        cv.disk(focus,11+pulse*5,11+pulse*5,alpha(c.accent,155),false);
        cv.diamond(focus,5+pulse*3,c.edge);
    }
    const auto indicators=[&]() -> FigureIndicators {
        return {warning ? std::optional{top(0,keeper || shell || gorgon ? -116.f : -101.f)} : std::nullopt,!player && !dead};
    };
    trail(false);
    return indicators();
}

// A steady ring tells the hero apart from everything else; a hot one marks who is about to strike.
static Color ring(const Canvas& cv, const Fighter& actor, int style) {
    if (actor.health<=0) return {0,0,0,0};
    for (std::size_t i=0;i<playerStyles.size();++i) if (playerStyles[i]==style) {
        constexpr std::array<Color,4> glow{{{176,246,226,255},{255,216,190,255},{190,222,255,255},{255,206,170,255}}};
        return alpha(glow[i],static_cast<Uint8>(actor.charged ? 210 : 118));
    }
    if (actor.action==Action::Windup) {
        const float charge=ease(actor.windup), beat=cv.reduceFlashes ? 1.f : .82f+.18f*std::sin(actor.timer*31);
        return alpha(threatColor(cv.accessible),static_cast<Uint8>((92+163*charge)*beat));
    }
    if (actor.action==Action::Breathe || airborne(actor.action)) return alpha(threatColor(cv.accessible),190);
    return {0,0,0,0};
}

template <typename Draw>
static FigureIndicators present(const Canvas& cv, const Fighter& actor, int style, float size, Draw draw) {
    // Between animation frames a body only ever moves by whole pixels, so its insides hold still.
    const float unit=characterStage.target ? characterStage.scale : stage.scale;
    const auto whole=[&](float v) { return std::floor(v*unit+.5f)/unit; };
    Fighter posed=actor;
    posed.position={whole(actor.position.x+cv.shift.x)-cv.shift.x,whole(actor.position.y+cv.shift.y)-cv.shift.y};

    const bool staged=actor.health<=0 && actor.execution;
    const float standing=actor.health>0 ? 1.f : 1-ease(actor.fall/.6f)*.55f;
    const Relief relief(cv,posed.position,[&](const Canvas& cut) { if (!staged) draw(cut,posed); });
    // High up it only casts a faint one, which leaves the landing ring bright.
    if (!staged) relief.shadow(standing*(airborne(actor.action) ? .3f : 1.f));
    relief.halo(ring(cv,actor,style));
    const float height=(style==drakeStyle ? 1.5f : figureScale(style))*size;
    const float side=std::clamp((mood.source.x-posed.position.x)/260,-1.f,1.f);
    const Form form{posed.position+Vec{0,-40*height},tideward::unit({side*.55f,-1}),56*height};
    Canvas lit=cv;
    if (mood.strength>0 && !cv.silhouette && !cv.posing) lit.form=&form;
    const auto indicators=drawCharacter(lit,[&] { return draw(lit,posed); });
    if (!staged) relief.rim(.78f*standing);
    return indicators;
}

void drake(const Canvas& cv, const Fighter& actor, const Surge* fire, bool gore, bool showHealth) {
    const auto indicators=present(cv,actor,drakeStyle,1,[&](const Canvas& canvas,const Fighter& posed) {
        const auto drawn=drawDrake(canvas,posed,canvas.silhouette ? nullptr : fire);
        if (posed.health<=0 && posed.execution) executionAftermath(canvas,posed,drakeStyle,gore);
        return drawn;
    });
    if (indicators.crest) attackCrest(cv,*indicators.crest,actor.windup);
    if (showHealth && indicators.health)
        bar(cv,{actor.position.x-47,actor.position.y+16},94,actor.health/actor.maxHealth,coral,4);
}

// What the floor and the spell that killed it do to a falling body.
static void remains(const Canvas& cv, const Fighter& actor, int style) {
    if (actor.health>0 || actor.execution || style==3 || style==callerStyle) return;
    const float scale=figureScale(style), side=std::abs(actor.recoil.x)>.1f ? std::copysign(1.f,actor.recoil.x)
        : actor.facing.x<0 ? 1.f : -1.f;
    const float down=Collapse(actor).down;
    const auto along=[&](float t) {
        const float a=side*down*1.48f, r=(8+66*t)*scale;
        return actor.position+Vec{std::sin(a)*r-side*10*down,-std::cos(a)*r+2};
    };
    if (actor.death==Death::Burn) {
        const float heat=1-ease((actor.fall-.30f)/.36f);
        for (int i=0;i<7;++i) {
            const float dance=std::sin(actor.fall*(34+20*random(i,871))+i*2);
            lick(cv,along((i+.5f)/7)+Vec{(random(i,872)-.5f)*14,4},(16+20*random(i,873))*heat*(.6f+.4f*std::abs(dance)),(6+5*random(i,874))*(.4f+.6f*heat),7*dance,heat*1.1f);
        }
    }
    const float age=(actor.fall-.37f)/.27f;
    if (age<=0 || age>=1) return;
    const Color dust=mood.strength>0 ? blend(mood.shade,mood.key,.5f) : muted;
    const float thin=std::floor((1-age)*4)/4;
    for (int i=0;i<8;++i) {
        const float push=(i-3.5f)*7*ease(age), r=(4+4*random(i,881))*(1+1.3f*age);
        const Vec p=along(i/7.f)+Vec{push,5-9*age*random(i,882)};
        cv.disk(p,r,r*.6f,alpha(blend(dust,outline,.35f),static_cast<Uint8>(185*thin)));
        cv.disk(p+Vec{-r*.2f,-r*.24f},r*.62f,r*.36f,alpha(dust,static_cast<Uint8>(175*thin)));
    }
    if (actor.death==Death::Freeze) for (int i=0;i<12;++i) {
        const float a=pi*(1.05f+.9f*random(i,883)), v=60+130*random(i,884), t=age*.27f;
        const Vec p=along(random(i,885))+Vec{std::cos(a)*v*t,std::sin(a)*v*t+260*t*t};
        const float g=cv.grid()*(i%3 ? 1.f : 2.f);
        cv.rect(p.x,p.y,g,g,i%2 ? Color{226,248,255,255} : Color{104,172,232,255});
    }
}

void figure(const Canvas& cv, const Fighter& actor, int style, bool gore, float size, bool showHealth) {
    const auto indicators=present(cv,actor,style,size,[&](const Canvas& canvas,const Fighter& posed) {
        return drawFigure(canvas,posed,style,gore,size);
    });
    if (!cv.silhouette && !cv.posing) remains(cv,actor,style);
    if (indicators.crest) attackCrest(cv,*indicators.crest,actor.windup);
    if (showHealth && indicators.health)
        bar(cv,{actor.position.x-23,actor.position.y+13},46,actor.health/actor.maxHealth,indicators.crest ? coral : amber,4);
}

} // namespace tideward::drawing
