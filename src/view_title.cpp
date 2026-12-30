#include "view_scene.hpp"
#include "view_paint.hpp"

namespace tideward {
using namespace drawing;

namespace {

constexpr std::array characterNames{"KNIGHT","WAR PRINCESS","WIZARD","SORCERESS"};
// Each character is shown somewhere that suits them.
struct Backdrop { int theme; float x; };
constexpr std::array<Backdrop,4> homes{{{0,330},{9,500},{8,598},{5,500}}};

// The name of the game, cut from stone with flared ends and standing in the water to its waist.
class Wordmark {
public:
    static constexpr int tall=28, gap=4;

    Wordmark() {
        using Outline=std::vector<Vec>;
        struct Letter { int wide; std::vector<Outline> edges; };
        const Letter t{20,{{{0,0},{20,0},{20,9},{17,6},{13,6},{13,24},{16,28},{4,28},{7,24},{7,6},{3,6},{0,9}}}};
        const Letter i{12,{{{0,0},{12,0},{9,4},{9,24},{12,28},{0,28},{3,24},{3,4}}}};
        const Letter d{21,{{{0,0},{12,0},{18,4},{21,10},{21,18},{18,24},{12,28},{0,28},{2,24},{2,4}},
                           {{8,5},{8,23},{11,23},{15,18},{15,10},{11,5}}}};
        const Letter e{18,{{{0,0},{18,0},{18,9},{15,5},{8,5},{8,11},{12,11},{15,9},{15,18},{12,16},{8,16},{8,23},{15,23},{18,19},{18,28},{0,28},{2,24},{2,4}}}};
        const Letter w{30,{{{0,0},{9,0},{8,3},{10,18},{13,8},{17,8},{20,18},{22,3},{21,0},{30,0},{28,4},{23,28},{18,28},{15,17},{12,28},{7,28},{2,4}}}};
        const Letter a{23,{{{7,0},{15,0},{21,24},{23,28},{13,28},{15,24},{14,20},{8,20},{7,24},{9,28},{0,28},{2,24}},
                           {{11,7},{9,15},{13,15}}}};
        const Letter r{22,{{{0,0},{13,0},{18,3},{20,8},{18,13},{15,15},{19,24},{22,28},{14,28},{10,17},{8,17},{8,24},{10,28},{0,28},{2,24},{2,4}},
                           {{8,5},{8,12},{12,12},{14,9},{14,8},{12,5}}}};
        const std::array<const Letter*,8> name{&t,&i,&d,&e,&w,&a,&r,&d};
        for (const auto* letter : name) wide+=letter->wide+gap;
        mask.assign(static_cast<std::size_t>(wide*tall),0);
        int left=0;
        for (const auto* letter : name) {
            for (int y=0;y<tall;++y) for (int x=0;x<letter->wide;++x) {
                bool inside=false;
                const float px=x+.5f, py=y+.5f;
                for (const auto& edge : letter->edges) for (std::size_t k=0;k<edge.size();++k) {
                    const Vec p=edge[k], q=edge[(k+1)%edge.size()];
                    if ((p.y>py)!=(q.y>py) && px<p.x+(py-p.y)*(q.x-p.x)/(q.y-p.y)) inside=!inside;
                }
                mask[static_cast<std::size_t>(y*wide+left+x)]=inside;
            }
            left+=letter->wide+gap;
        }
    }

    void draw(const Canvas& cv, Vec at, float time) const {
        const std::array<Color,11> colors{{rgb(0x0b1424),rgb(0xfffbe2),rgb(0xf6e3b0),rgb(0xe6bd78),rgb(0xa8704e),
            rgb(0xa9f5dc),rgb(0x4fb3aa),rgb(0x23707d),rgb(0x17485f),rgb(0xe8fff2),alpha(rgb(0x050a14),150)}};
        const float glint=std::fmod(time*92,900.f)-60;
        cv.area(at+Vec{-4,-4},at+Vec{wide*2.f+6,tall*2.f+8},colors,[&](Vec p,int,int) {
            const int x=static_cast<int>(std::floor((p.x-at.x)*.5f)), y=static_cast<int>(std::floor((p.y-at.y)*.5f));
            // Below the waterline the letters waver.
            const float depth=y-17.5f-1.3f*std::sin(x*.15f+time*1.7f)-.8f*std::sin(x*.061f-time*1.1f);
            const int seen=depth>0 ? x+static_cast<int>(std::round(std::sin(y*.95f+time*2.6f)*.9f)) : x;
            if (!solid(seen,y)) {
                for (int j=-1;j<2;++j) for (int i=-1;i<2;++i) if (solid(seen+i,y+j)) return 0;
                return solid(seen-2,y-3) || solid(seen-1,y-2) ? 10 : -1;
            }
            if (std::abs(depth)<.75f) return 9;
            const bool lit=!solid(seen,y-1) || !solid(seen-1,y), shaded=!solid(seen,y+1) || !solid(seen+1,y);
            const float dither=threshold(x&3,y&3)-.5f;
            if (depth>0) return lit ? 5 : shaded ? 8 : depth+dither*4>5.5f ? 7 : 6;
            if (const float sweep=x+y*.5f-glint;sweep>0 && sweep<7) return 1;
            if (lit) return 1;
            return shaded ? 4 : y+dither*5>9 ? 3 : 2;
        });
    }

    int wide=0;

private:
    bool solid(int x, int y) const { return x>=0 && x<wide && y>=0 && y<tall && mask[static_cast<std::size_t>(y*wide+x)]!=0; }
    std::vector<unsigned char> mask;
};

// A fishing boat with a lamp at the mast, and its light broken up on the water.
void boat(const Canvas& cv, Vec p, int seed, float time) {
    p=cv.snap(p+Vec{0,std::sin(time*1.3f+seed*2)*1.6f});
    const Color hull{34,30,46,255}, sail{206,150,128,255};
    cv.rect(p.x-14,p.y,28,2,hull);
    cv.rect(p.x-12,p.y+2,24,4,hull);
    cv.rect(p.x-12,p.y+2,24,2,{96,66,70,255});
    cv.rect(p.x,p.y-26,2,26,hull);
    for (int i=0;i<11;++i) cv.rect(p.x+3,p.y-24+i*2.f,2+i*1.1f,2,i%4==3 ? blend(sail,ink,.25f) : sail);
    cv.glow(p+Vec{-3,-14},13,13,alpha(amber,150));
    cv.rect(p.x-4,p.y-16,2,4,{255,236,180,255});
    for (int i=0;i<5;++i) {
        const float sway=2*std::sin(time*2.4f+i*1.7f+seed);
        cv.rect(p.x-5+sway,p.y+8+i*4.f,6-i*.8f,2,alpha(amber,static_cast<Uint8>(150-i*26)));
    }
}

} // namespace

// The lighthouse, the ledge under it and the sea between them and the hills.
void View::coast(const Canvas& cv, float time, bool dawn) {
    const float pan=.5f*std::sin(time*.13f);
    scenery->sky(cv,titleTheme,pan);
    // The beam goes round behind the tower; it is brightest as it crosses the viewer.
    const Vec lamp{804+pan*6,146};
    const float turn=time*.42f, reach=std::cos(turn);
    for (float way : {-1.f,1.f}) {
        const float side=way*reach, spread=.10f+.08f*std::abs(std::sin(turn));
        const Vec along{side*900,-26-20*std::sin(turn+way)}, across{0,900*spread*(.35f+.65f*std::abs(side))};
        const auto light=static_cast<Uint8>(34+52*std::abs(side));
        cv.facet(lamp,lamp+along-across,lamp+along+across,alpha({255,226,158,255},light),alpha(amber,0),alpha(amber,0));
        cv.facet(lamp,lamp+along-across*.4f,lamp+along+across*.4f,alpha({255,240,200,255},light),alpha(amber,0),alpha(amber,0));
    }
    if (dawn) {
        // Morning comes up behind the hills and runs out across the water.
        constexpr std::array<Color,6> morning{{{255,206,128,255},{252,160,104,255},{224,108,104,255},{168,82,122,255},{104,74,132,255},{62,66,126,255}}};
        for (int y=0;y<306;y+=2) {
            const float up=(306-y)/306.f, level=std::min(4.999f,up*6.2f);
            const auto band=static_cast<std::size_t>(level);
            const Color tone=blend(morning[band],morning[band+1],std::floor((level-band)*4)/4);
            cv.rect(0,static_cast<float>(y),width,2,alpha(tone,static_cast<Uint8>(208-104*up)));
        }
        for (int i=0;i<18;++i) cv.rect(0,306+i*12.f,width,12,alpha(blend(morning[0],morning[2],i/9.f),static_cast<Uint8>(112-i*5)));
    }
    if (dawn) for (int i=0;i<4;++i) boat(cv,{330+std::fmod(i*131+time*(4+i),430.f),338+i*27.f+(i%2)*6},i,time);
    scenery->near(cv,titleTheme,pan,time);
    for (int i=5;i>0;--i) cv.disk(lamp,i*11.f,i*11.f,alpha(amber,static_cast<Uint8>(15+3*std::sin(time*2.3f))));
    Canvas shore=cv;
    shore.shift=cv.snap({-pan*4,0});
    SDL_FRect ground{shore.shift.x-2.f*sceneMargin,0,2.f*layerWidth,2.f*layerHeight};
    if (auto* ledge=scenery->painted(titleTheme,SceneLayer::Floor)) SDL_RenderCopyF(renderer,ledge,nullptr,&ground);
    // Swell breaks against the foot of the rock.
    for (int i=0;i<9;++i) {
        const float wash=.5f+.5f*std::sin(time*1.1f+i*.9f);
        const Vec p=shore.shift+Vec{384+i*13.f-wash*5,527+((i*5)%4)*3.f-i*1.4f};
        cv.rect(p.x,p.y,8+wash*8,2,alpha({206,236,222,255},static_cast<Uint8>(60+120*wash)));
    }
}

void View::title(int menu, bool hasExpedition, Character character, float time) {
    const Canvas cv{renderer};
    static const Wordmark name;
    // The character cards need four more places. Painting one layer a frame keeps this screen moving.
    for (const auto& home : homes) if (!scenery->complete(home.theme)) { scenery->prepare(home.theme); break; }

    auto* stage=beginStage();
    coast(cv,time,false);
    for (int i=0;i<40;i++) {
        const float x=std::fmod(random(i,11)*1000+time*(5+random(i,81)*9),1000.f)-20;
        const float y=560-std::fmod(random(i,43)*420+time*(9+random(i,81)*14),420.f);
        cv.rect(x,y,2,2,alpha(i%4==0 ? amber : cream,static_cast<Uint8>(70+110*std::max(0.f,std::sin(time*1.4f+i)))));
    }
    // Darkness gathers in steps behind the menu.
    for (int i=0;i<24;i++) cv.rect(i*20.f,0,20,height,alpha(ink,static_cast<Uint8>(170-i*7)));
    mood=sceneMood(titleTheme);
    Fighter keeper;
    keeper.position={651,480};
    keeper.gait=time*1.8f;
    keeper.facing={-1,0};
    figure(cv,keeper,playerStyle(character),false,1.12f);
    name.draw(cv,{52,108},time);
    endStage(stage);

    cv.rect(52,92,196,2,alpha(moss,150));
    cv.diamond({258,93},4,teal);
    label(cv,{52,72},"THE DROWNED COAST",2,teal);
    paragraph(cv,{54,186},"Carry the last light through a flooded coast. Find what keeps the waters rising.",34,cream);
    constexpr std::array<std::string_view,5> labels{"CONTINUE","NEW EXPEDITION","TRAINING","OPTIONS","QUIT"};
    for (int i=0;i<(hasExpedition ? 5 : 4);i++) {
        button(cv,53,layout::title.menuY+i*layout::title.menuPitch,267,labels[i+(hasExpedition ? 0 : 1)],menu==i);
    }
    keycap(cv,keycap(cv,53,495,"ENTER","SELECT"),495,"ARROWS","MOVE");
}

void View::characterSelect(int menu, float time) {
    const Canvas cv{renderer};
    if (menu!=shownCharacter || time<shownSince) {
        shownCharacter=menu;
        shownSince=time;
    }
    auto* stage=beginStage();
    scenery->sky(cv,titleTheme,0);
    scenery->near(cv,titleTheme,0,time);
    cv.rect(0,0,width,height,alpha(ink,196));

    constexpr std::array accents{teal,amber,frostAccent,flameAccent};
    constexpr std::array lightAttacks{"SWORD SLASH","SWORD SLASH","FROST BOLT","FLAME FAN"};
    constexpr std::array heavyAttacks{"HEAVY SWEEP","HEAVY SWEEP","LIGHTNING LANCE","FIRE RING"};
    constexpr float ground=318, plateTop=378;
    // The one in hand comes last, so its stroke passes in front of its neighbors.
    constexpr int cards=static_cast<int>(playableCharacters.size());
    for (int turn=0;turn<=cards;++turn) {
        const int i=turn<cards ? turn : menu;
        const bool active=menu==i;
        if (i>=cards || (active && turn<cards)) continue;
        const auto character=playableCharacters[static_cast<std::size_t>(i)];
        const float x=layout::characters.x+i*layout::characters.pitch, y=layout::characters.y;
        const float w=layout::characters.width, h=layout::characters.height, middle=x+w*.5f;
        const Color accent=accents[static_cast<std::size_t>(i)];
        const auto& home=homes[static_cast<std::size_t>(i)];

        if (active) for (int k=4;k>0;--k) cv.rect(x-k*4.f,y-k*4.f,w+k*8.f,h+k*8.f,alpha(accent,16));
        plate(cv,x-4,y-4,w+8,h+8,outline,active ? accent : blend(rule,accent,.22f));
        // A window onto the place, with its horizon a little above the feet.
        const SDL_Rect window{static_cast<int>(x),static_cast<int>(y),static_cast<int>(w),static_cast<int>(plateTop-y)};
        const Vec focus{home.x,236-ground+y+(plateTop-y)*.5f};
        scenery->postcard(cv,home.theme,window,focus,time,true);
        for (int k=0;k<5;++k) cv.rect(x,plateTop-(k+1)*8.f,w,8,alpha(ink,static_cast<Uint8>(120-k*22)));
        if (active) for (int k=0;k<3;++k) cv.disk({middle,352},78-k*20.f,20-k*5.f,alpha(accent,26));

        mood=sceneMood(home.theme);
        mood.source=mood.source-focus+Vec{middle,y+(plateTop-y)*.5f};
        Fighter preview;
        preview.position={middle-(i%2==0 ? 6.f : -6.f),352};
        preview.facing={i%2==0 ? 1.f : -1.f,0};
        preview.aim=preview.facing;
        preview.gait=time*1.7f+i;
        // The one in hand shows a stroke now and then.
        const auto* stroke=attackProfile(Action::Light,character);
        const float beat=std::fmod(time-shownSince,2.8f);
        if (active && beat<stroke->recovery) {
            preview.action=Action::Light;
            preview.timer=beat;
        }
        figure(cv,preview,playerStyle(character),false,1.62f,false);
        mood={};

        if (!active) cv.rect(x,y,w,plateTop-y,alpha(ink,104));
        cv.rect(x,plateTop,w,y+h-plateTop,active ? blend({14,28,33,255},accent,.16f) : Color{14,28,33,255});
        cv.rect(x,plateTop,w,2,active ? accent : blend(rule,accent,.22f));
        center(cv,middle,plateTop+14,characterNames[static_cast<std::size_t>(i)],2,active ? blend(accent,cream,.25f) : cream);
        const auto move=[&](float top,std::string_view key,const char* what) {
            const float across=textWidth(key,1)+textWidth(what,1)+10;
            text(cv,{middle-across/2,top},key,1,active ? accent : muted);
            text(cv,{middle-across/2+textWidth(key,1)+10,top},what,1,active ? cream : muted);
        };
        move(plateTop+42,"LIGHT",lightAttacks[static_cast<std::size_t>(i)]);
        move(plateTop+58,"HEAVY",heavyAttacks[static_cast<std::size_t>(i)]);
    }
    endStage(stage);
    centerLabel(cv,480,48,"CHOOSE YOUR CHARACTER",4,cream);
    cv.rect(300,88,360,2,alpha(moss,150));
    cv.diamond({480,89},5,teal);
    button(cv,layout::characters.x,layout::characters.backY,layout::characters.backWidth,"BACK",false);
    float x=560;
    x=keycap(cv,x,490,"ARROWS / D-PAD","MOVE");
    x=keycap(cv,x,490,"ENTER / A","SELECT");
    keycap(cv,x,490,"ESC / B","BACK");
}

} // namespace tideward
