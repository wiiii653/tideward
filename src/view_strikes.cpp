#include "view_draw.hpp"
#include "input_bindings.hpp"

// The strikes a hero has, as the fight, the pause screen and the controls list them. Names, numbers and what a
// button would do next all come from the rules.
namespace tideward::drawing {

namespace {

// An arrow points the way to hold. The strike that needs no direction has a bead.
constexpr Icon bead{0x00,0x18,0x3c,0x7e,0x7e,0x3c,0x18,0x00}, toRight{0x10,0x18,0xfc,0xfe,0xfe,0xfc,0x18,0x10},
    toLeft{0x08,0x18,0x3f,0x7f,0x7f,0x3f,0x18,0x08}, upward{0x18,0x3c,0x7e,0xff,0x3c,0x3c,0x3c,0x3c},
    downward{0x3c,0x3c,0x3c,0x3c,0xff,0x7e,0x3c,0x18};
constexpr float rowPitch=11;

const Icon& arrow(Toward way, bool mirrored=false) {
    switch (way) {
    case Toward::Forward: return mirrored ? toLeft : toRight;
    case Toward::Back: return mirrored ? toRight : toLeft;
    case Toward::Up: return upward;
    case Toward::Down: return downward;
    case Toward::Neutral: break;
    }
    return bead;
}

bool linked(Action strike) { return strike==Action::Crosscut || strike==Action::Finisher; }

const char* effect(Action strike, bool heavy, Character character) {
    switch (strike) {
    case Action::Thrust: return "FAST AND FAR, BUT LIGHT";
    case Action::Rise: return "LIFTS SMALL FOES INTO THE AIR";
    case Action::Sweep: return "GOES UNDER SHELLS AND TRIPS";
    case Action::Parting: return "STRIKES AND HOPS BACK";
    case Action::Lunge: return character==Character::Wizard ? "DRIVES A WALL OF ICE AHEAD"
        : character==Character::Sorceress ? "POURS FIRE DOWN A LONG LANE" : "LEAPS AT A FOE FARTHER OFF";
    case Action::Upheaval: return "HURLS FOES INTO THE AIR";
    case Action::Hammerfall: return "SLOW, BUT FLOORS WHAT IT HITS";
    case Action::Whirl: return character==Character::Sorceress ? "HITS ALL AROUND, LEAPS CLEAR" : "HITS ALL AROUND, THROWS BACK";
    default: return heavy ? "BREAKS SHELLS AND STAGGERS" : "QUICK, AND OPENS A CHAIN";
    }
}

// Damage, distance and quickness, each from one to five among everything this hero can do.
std::array<int,3> rating(Action strike, Character character) {
    const auto measure=[character](Action action) {
        const auto& attack=*attackProfile(action,character);
        return std::array<float,3>{attack.damage,std::max(0.f,attack.advance)+attack.reach+attack.blast,-attack.recovery};
    };
    const auto own=measure(strike);
    auto least=own, most=own;
    for (const bool heavy : {false,true}) for (const Toward way : directions) {
        const auto other=measure(strikeFor(way,heavy));
        for (std::size_t i=0;i<own.size();++i) {
            least[i]=std::min(least[i],other[i]);
            most[i]=std::max(most[i],other[i]);
        }
    }
    std::array<int,3> level{};
    for (std::size_t i=0;i<own.size();++i) level[i]=1+static_cast<int>(std::lround(4*(own[i]-least[i])/(most[i]-least[i])));
    return level;
}

// The name of a strike: bright once a button would start it, and stamped on a plate of its own while it is under way.
void strikeLabel(const Canvas& cv, Vec at, const char* name, bool fired, bool ready, bool affordable, int scale=1) {
    if (fired) {
        const float w=textWidth(name,scale), h=7.f*scale, edge=static_cast<float>(scale);
        cv.rect(at.x-2-edge,at.y-1-edge,w+4+edge*2,h+2+edge*2,outline);
        cv.rect(at.x-1-edge,at.y-edge,w+2+edge*2,h+edge*2,amber);
        text(cv,at,name,scale,outline);
        return;
    }
    label(cv,at,name,scale,!ready ? Color{174,190,188,255} : affordable ? Color{255,238,190,255} : Color{150,96,92,255});
}

} // namespace

// Two columns for the two buttons and a row for each direction. During a fight the row in hand is lit, the arrows
// turn with the foe and the links of a chain take the place of the plain strikes.
void strikeTable(const Canvas& cv, Vec at, float light, float heavy, Character character, const Battle* battle) {
    std::array<Action,2> ready{Action::Idle,Action::Idle};
    std::array<Toward,2> held{Toward::Neutral,Toward::Neutral};
    const Action current=battle && battle->player.health>0 ? battle->player.action : Action::Idle;
    bool mirrored=false;
    if (battle) {
        ready={battle->next(false),battle->next(true)};
        held={directionOf(ready[0]),directionOf(ready[1])};
        mirrored=battle->front()<0;
    }
    for (std::size_t row=0;row<directions.size();++row) {
        const Toward way=directions[row];
        const float y=at.y+row*rowPitch;
        const bool lit=battle && (held[0]==way || held[1]==way);
        if (lit) cv.rect(at.x-3,y-2,heavy+94-at.x,rowPitch,alpha(teal,46));
        icon(cv,{at.x,y},arrow(way,mirrored),1,lit ? amber : Color{112,132,136,255});
        for (const bool strong : {false,true}) {
            const auto column=static_cast<std::size_t>(strong);
            Action strike=strikeFor(way,strong);
            if (way==Toward::Neutral) {
                if (linked(current) && (current==Action::Finisher)==strong) strike=current;
                else if (linked(ready[column])) strike=ready[column];
            }
            strikeLabel(cv,{strong ? heavy : light,y},strikeName(strike,character),current==strike && directionOf(current)==way,
                        battle && held[column]==way,!battle || battle->affords(strike));
        }
    }
}

// What each button would do at this moment, beside the direction that is held.
void strikeReadout(const Canvas& cv, Vec at, const Battle& battle, const Options& options) {
    const int scale=options.hudText==HudText::Large ? 2 : 1;
    const auto* own=battle.player.health>0 ? attackProfile(battle.player.action,battle.character) : nullptr;
    Vec way=battle.heading();
    if (own && length(way)==0) switch (directionOf(battle.player.action)) {
    case Toward::Neutral: break;
    case Toward::Forward: way.x=battle.front(); break;
    case Toward::Back: way.x=-battle.front(); break;
    case Toward::Up: way.y=-1; break;
    case Toward::Down: way.y=1; break;
    }
    if (scale>1) {
        // One arrow has room to grow where four do not.
        const Icon& held=way.x>0 ? toRight : way.x<0 ? toLeft : way.y<0 ? upward : way.y>0 ? downward : bead;
        cv.rect(at.x-34,at.y+13,26,26,alpha(outline,150));
        icon(cv,at+Vec{-33,14},held,3,length(way)>0 ? amber : Color{112,132,136,255});
    } else for (const auto& [side,bits] : {std::pair{Vec{1,0},&toRight},std::pair{Vec{-1,0},&toLeft},std::pair{Vec{0,-1},&upward},std::pair{Vec{0,1},&downward}}) {
        const bool lit=way.x==side.x && way.y==side.y;
        const Vec p=at+Vec{-20,17}+side*9-Vec{4,4};
        cv.rect(p.x-1,p.y-1,10,10,alpha(outline,150));
        icon(cv,p,*bits,1,lit ? amber : Color{92,112,118,255});
    }
    for (const bool heavy : {false,true}) {
        const Binding binding=heavy ? Binding::Heavy : Binding::Light;
        const bool fired=own && own->heavy==heavy;
        const Action strike=fired ? battle.player.action : battle.next(heavy);
        const char* name=strikeName(strike,battle.character);
        const float y=at.y+(heavy ? 14.f+6*scale : 0.f);
        // A long key name leaves the controller's button out. So does a hero whose strikes have long names,
        // or the keys would change with the direction.
        float longest=textWidth(strikeName(heavy ? Action::Finisher : Action::Crosscut,battle.character),scale);
        for (const Toward each : directions) longest=std::max(longest,textWidth(strikeName(strikeFor(each,heavy),battle.character),scale));
        auto key=controlName(options,binding);
        if (at.x+textWidth(key,scale)+13+7*scale+longest>width-14) key=keyName(options,binding);
        keycap(cv,at.x,y,key,"",scale);
        strikeLabel(cv,{at.x+textWidth(key,scale)+10+7*scale,y+4},name,fired,true,battle.affords(strike),scale);
    }
}

// One button's strikes, with what each does to a foe and how it compares with the hero's others.
void strikeSheet(const Canvas& cv, float x, Character character, bool heavy, const Options& options) {
    constexpr float y=147, w=240, h=322;
    const Color hue=heavy ? amber : teal;
    panel(cv,x,y,w,h,hue);
    label(cv,{x+16,y+15},heavy ? "HEAVY" : "LIGHT",2,hue);
    const auto key=controlName(options,heavy ? Binding::Heavy : Binding::Light);
    keycap(cv,x+w-26-textWidth(key,1),y+13,key,"");
    cv.rect(x+16,y+36,w-32,1,rule);
    for (std::size_t i=0;i<directions.size();++i) {
        const Toward way=directions[i];
        const Action strike=strikeFor(way,heavy);
        const float top=y+45+i*54.f;
        icon(cv,{x+15,top-1},arrow(way),2,hue);
        text(cv,{x+42,top},strikeName(strike,character),2,cream);
        text(cv,{x+42,top+19},effect(strike,heavy,character),1,hue);
        constexpr std::array names{"POWER","REACH","SPEED"};
        const auto levels=rating(strike,character);
        for (std::size_t k=0;k<names.size();++k) {
            const Vec p{x+42+k*63.f,top+31};
            text(cv,p,names[k],1,muted);
            for (int pip=0;pip<5;++pip) cv.rect(p.x+32+pip*5.f,p.y+1,4,5,pip<levels[k] ? blend(hue,cream,.25f) : Color{34,52,60,255});
        }
    }
}

// A card names the two plain strikes, and below them the one its hero is showing or how many more there are.
void strikeCard(const Canvas& cv, Vec top, Character character, Color accent, bool active, Action shown) {
    for (const bool heavy : {false,true}) {
        const Action strike=strikeFor(Toward::Neutral,heavy);
        const char* button=heavy ? "HEAVY" : "LIGHT";
        const float x=top.x-(textWidth(button,1)+textWidth(strikeName(strike,character),1)+10)*.5f, y=top.y+(heavy ? 14.f : 0.f);
        text(cv,{x,y},button,1,active ? accent : muted);
        if (shown==strike) strikeLabel(cv,{x+textWidth(button,1)+10,y},strikeName(strike,character),true,true,true);
        else text(cv,{x+textWidth(button,1)+10,y},strikeName(strike,character),1,active ? cream : muted);
    }
    if (shown==Action::Idle || directionOf(shown)==Toward::Neutral) {
        center(cv,top.x,top.y+28,std::to_string(2*directions.size()-2)+" MORE WITH A DIRECTION",1,active ? accent : muted);
        return;
    }
    const char* button=attackProfile(shown,character)->heavy ? "+ HEAVY" : "+ LIGHT";
    const float x=top.x-(textWidth(button,1)+textWidth(strikeName(shown,character),1)+22)*.5f;
    icon(cv,{x,top.y+28},arrow(directionOf(shown)),1,accent);
    text(cv,{x+12,top.y+28},button,1,accent);
    strikeLabel(cv,{x+22+textWidth(button,1),top.y+28},strikeName(shown,character),true,true,true);
}

// Four arrows that light up as their strikes connect.
void strikeMarks(const Canvas& cv, Vec middle, const Battle& battle, int scale) {
    constexpr std::array words{"","TOWARD","UP","DOWN","AWAY"};
    for (std::size_t i=1;i<directions.size();++i) {
        const Vec p=middle+Vec{(i-2.5f)*(52+40*scale)-(scale>1 ? 28 : 8),0};
        const bool done=battle.landed[i];
        plate(cv,p.x-5,p.y-5,26,26,done ? Color{25,66,68,255} : Color{16,28,34,255},done ? teal : rule);
        icon(cv,p,arrow(directions[i],battle.front()<0),2,done ? amber : Color{112,132,136,255});
        text(cv,p+Vec{27,8.f-3*scale},words[i],scale,done ? teal : muted);
    }
}

} // namespace tideward::drawing
