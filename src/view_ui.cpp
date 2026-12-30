#include "view_scene.hpp"
#include "input_bindings.hpp"

namespace tideward::drawing {

void keyIcon(const Canvas& cv, Vec p, float scale, Color color) {
    const auto at=[&](float x,float y) { return p+Vec{x,y}*scale; };
    cv.diamond(at(-4,0),5*scale,color);
    cv.diamond(at(-4,0),2*scale,ink);
    cv.segment(at(0,0),at(9,0),2*scale,color);
    cv.segment(at(4,0),at(4,2.5f),2*scale,color);
    cv.segment(at(8,0),at(8,4),2*scale,color);
}

void warpstoneIcon(const Canvas& cv, Vec p, float scale) {
    const auto at=[&](float x,float y) { return p+Vec{x,y}*scale; };
    cv.polygon({at(0,-14),at(10,-6),at(8,7),at(0,14),at(-8,7),at(-10,-6)},ink);
    cv.polygon({at(0,-12),at(8,-5),at(6,6),at(0,12),at(-6,6),at(-8,-5)},warpstoneColor);
    cv.polygon({at(0,-12),at(8,-5),at(6,6),at(0,12),at(2,-4)},{121,99,199,255});
    cv.segment(at(-6,-4),at(0,-10),1.5f*scale,cream);
    cv.diamond(at(-2,-2),2*scale,cream);
}

constexpr std::array<std::array<unsigned char, 7>, 26> letters{{
    {{14,17,17,31,17,17,17}}, {{30,17,17,30,17,17,30}}, {{15,16,16,16,16,16,15}},
    {{30,17,17,17,17,17,30}}, {{31,16,16,30,16,16,31}}, {{31,16,16,30,16,16,16}},
    {{15,16,16,19,17,17,15}}, {{17,17,17,31,17,17,17}}, {{14,4,4,4,4,4,14}},
    {{7,2,2,2,18,18,12}}, {{17,18,20,24,20,18,17}}, {{16,16,16,16,16,16,31}},
    {{17,27,21,21,17,17,17}}, {{17,25,21,19,17,17,17}}, {{14,17,17,17,17,17,14}},
    {{30,17,17,30,16,16,16}}, {{14,17,17,17,21,18,13}}, {{30,17,17,30,20,18,17}},
    {{15,16,16,14,1,1,30}}, {{31,4,4,4,4,4,4}}, {{17,17,17,17,17,17,14}},
    {{17,17,17,17,17,10,4}}, {{17,17,17,21,21,27,17}}, {{17,17,10,4,10,17,17}},
    {{17,17,10,4,4,4,4}}, {{31,1,2,4,8,16,31}},
}};
constexpr std::array<std::array<unsigned char, 7>, 10> digits{{
    {{14,17,19,21,25,17,14}}, {{4,12,4,4,4,4,14}}, {{14,17,1,2,4,8,31}},
    {{30,1,1,14,1,1,30}}, {{2,6,10,18,31,2,2}}, {{31,16,16,30,1,1,30}},
    {{14,16,16,30,17,17,14}}, {{31,1,2,4,8,8,8}}, {{14,17,17,14,17,17,14}},
    {{14,17,17,15,1,1,14}},
}};

std::array<unsigned char, 7> glyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    if (ch >= 'A' && ch <= 'Z') return letters[ch - 'A'];
    if (ch >= '0' && ch <= '9') return digits[ch - '0'];
    switch (ch) {
    case '.': return {0,0,0,0,0,4,4};
    case ',': return {0,0,0,0,4,4,8};
    case ':': return {0,4,4,0,4,4,0};
    case '/': return {1,1,2,4,8,16,16};
    case '+': return {0,4,4,31,4,4,0};
    case '-': return {0,0,0,31,0,0,0};
    case '[': return {14,8,8,8,8,8,14};
    case ']': return {14,2,2,2,2,2,14};
    case '&': return {12,18,20,8,21,18,13};
    case '\'': return {4,4,8,0,0,0,0};
    case '!': return {4,4,4,4,4,0,4};
    case '%': return {25,25,2,4,8,19,19};
    default: return {};
    }
}

float textWidth(std::string_view text, int scale) {
    return static_cast<float>(text.size() * 6 * scale) - scale;
}

std::vector<DeferredText>* deferredText=nullptr;

void text(const Canvas& cv, Vec position, std::string_view value, int scale, Color c) {
    if (deferredText) {
        deferredText->push_back({position+cv.shift,std::string(value),scale,cv.paint(c)});
        return;
    }
    std::vector<SDL_Rect> pixels;
    int x = static_cast<int>(position.x+cv.shift.x), y = static_cast<int>(position.y+cv.shift.y);
    for (char ch : value) {
        const auto shape = glyph(ch);
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (shape[row] & (16 >> col)) pixels.push_back({x + col*scale, y + row*scale, scale, scale});
            }
        }
        x += 6 * scale;
    }
    if (pixels.empty()) return;
    float sx=1, sy=1;
    SDL_RenderGetScale(cv.r,&sx,&sy);
    const bool fractional=std::floor(sx)!=sx || std::floor(sy)!=sy;
    if (fractional) {
        // Snap shared glyph edges together so fractional viewports leave no holes in the strokes.
        for (auto& pixel : pixels) {
            const int right=static_cast<int>(std::lround((pixel.x+pixel.w)*sx));
            const int bottom=static_cast<int>(std::lround((pixel.y+pixel.h)*sy));
            pixel.x=static_cast<int>(std::lround(pixel.x*sx));
            pixel.y=static_cast<int>(std::lround(pixel.y*sy));
            pixel.w=right-pixel.x;
            pixel.h=bottom-pixel.y;
        }
        SDL_RenderSetScale(cv.r,1,1);
    }
    cv.color(c);
    SDL_RenderFillRects(cv.r,pixels.data(),static_cast<int>(pixels.size()));
    if (fractional) SDL_RenderSetScale(cv.r,sx,sy);
}

void center(const Canvas& cv, float x, float y, std::string_view value, int scale, Color c) {
    text(cv, {x - textWidth(value, scale) / 2, y}, value, scale, c);
}

float paragraph(const Canvas& cv, Vec position, std::string_view value, int columns, Color c, int scale, float pitch) {
    while (!value.empty()) {
        auto count = value.size();
        if (count > static_cast<std::size_t>(columns)) {
            count = value.rfind(' ', columns);
            if (count == std::string_view::npos || count == 0) count = static_cast<std::size_t>(columns);
        }
        text(cv, position, value.substr(0, count), scale, c);
        value.remove_prefix(count);
        if (!value.empty() && value.front() == ' ') value.remove_prefix(1);
        position.y += pitch * scale;
    }
    return position.y;
}

void label(const Canvas& cv, Vec position, std::string_view value, int scale, Color c) {
    const Color edge=alpha(outline,static_cast<Uint8>(c.a*4/5));
    const float s=static_cast<float>(scale);
    for (const Vec d : {Vec{s,s},Vec{0,s},Vec{s,0}}) text(cv,position+d,value,scale,edge);
    text(cv,position,value,scale,c);
}

void centerLabel(const Canvas& cv, float x, float y, std::string_view value, int scale, Color c) {
    label(cv,{x-textWidth(value,scale)/2,y},value,scale,c);
}

void icon(const Canvas& cv, Vec p, const Icon& bits, float unit, Color c) {
    for (int row=0;row<8;++row) for (int col=0;col<8;++col) {
        if (!(bits[static_cast<std::size_t>(row)] & (128>>col))) continue;
        cv.rect(p.x+col*unit,p.y+row*unit,unit,unit,row<2 ? blend(c,cream,.5f) : row>4 ? blend(c,ink,.3f) : c);
    }
}

// A gauge with a lit upper edge, a shaded lower one and a bright mark where it currently ends.
void bar(const Canvas& cv, Vec point, float width, float ratio, Color fill, float height) {
    // Bars follow moving fighters. Anchoring them to the art grid keeps their thickness steady.
    point=cv.snap(point);
    const float g=cv.grid(), step=std::max(g,height>=12 ? 2.f : 1.f), rim=std::max(g,2.f);
    const float full=cv.snap(width*std::clamp(ratio,0.f,1.f));
    cv.rect(point.x-rim,point.y-rim,width+rim*2,height+rim*2,alpha(outline,230));
    cv.rect(point.x,point.y,width,height,{24,38,46,255});
    if (full<=0) return;
    cv.rect(point.x,point.y,full,height,fill);
    if (height>=g*2) cv.rect(point.x,point.y,full,step,blend(fill,cream,.55f));
    if (height>=g*3) cv.rect(point.x,point.y+height-step,full,step,blend(fill,ink,.42f));
    if (ratio<1) cv.rect(point.x+std::max(0.f,full-rim),point.y,rim,height,cream);
}

// Writing on a gauge: dark where it is full, pale where it has drained.
void gaugeText(const Canvas& cv, Vec p, std::string_view value, int scale, float edge) {
    const int split=static_cast<int>(std::round(edge));
    const SDL_Rect full{0,0,std::max(1,split),height}, spent{split,0,std::max(1,width-split),height};
    SDL_RenderSetClipRect(cv.r,&full);
    text(cv,p,value,scale,{12,34,38,255});
    SDL_RenderSetClipRect(cv.r,&spent);
    text(cv,p,value,scale,cream);
    SDL_RenderSetClipRect(cv.r,nullptr);
}

// Shade gathers in steps toward an edge of the screen.
void scrim(const Canvas& cv, float edge, float reach, int strength) {
    constexpr int steps=8;
    const float h=std::abs(reach)/steps;
    for (int i=0;i<steps;++i) {
        const float y=reach>0 ? edge+i*h : edge-(i+1)*h;
        cv.rect(0,y,width,h,alpha(ink,static_cast<Uint8>(strength*(steps-i)/steps)));
    }
}

// A key as it looks on the board, followed by what it does. Returns where the next one starts.
float keycap(const Canvas& cv, float x, float y, std::string_view key, std::string_view use, int scale) {
    const float pad=3.f+2*scale, w=textWidth(key,scale)+pad*2, face=5.f+7*scale, lip=1.f+scale;
    cv.rect(x,y+2,w,face+lip,alpha(outline,235));
    cv.rect(x+1,y+1,w-2,face,{52,78,86,255});
    cv.rect(x+1,y+1,w-2,static_cast<float>(scale),{128,160,164,255});
    cv.rect(x+1,y+1+face,w-2,lip,{26,42,50,255});
    text(cv,{x+pad,y+4},key,scale,cream);
    label(cv,{x+w+pad,y+4},use,scale,cream);
    return x+w+pad+textWidth(use,scale)+10+6*scale;
}

// Panels, plates and buttons share one frame: stepped corners, a lit rim and a soft shadow.
void plate(const Canvas& cv, float x, float y, float w, float h, Color fill, Color rim) {
    constexpr float u=2;
    cv.rect(x+u,y,w-u*2,h,fill);
    cv.rect(x,y+u,u,h-u*2,fill);
    cv.rect(x+w-u,y+u,u,h-u*2,fill);
    cv.rect(x+u*2,y,w-u*4,u,rim);
    cv.rect(x+u*2,y+h-u,w-u*4,u,blend(rim,ink,.35f));
    cv.rect(x,y+u*2,u,h-u*4,rim);
    cv.rect(x+w-u,y+u*2,u,h-u*4,blend(rim,ink,.35f));
    for (float cx : {x+u,x+w-u*2}) for (float cy : {y+u,y+h-u*2}) cv.rect(cx,cy,u,u,rim);
}

void panel(const Canvas& cv, float x, float y, float w, float h, Color accent, Uint8 solid) {
    cv.rect(x+4,y+6,w,h,alpha(outline,static_cast<Uint8>(solid*2/5)));
    plate(cv,x,y,w,h,alpha(pane,solid),blend(rule,accent,.35f));
    // The upper part catches a little light.
    const float lit=std::min(h*.5f,72.f);
    for (int i=0;i<4;++i) cv.rect(x+4,y+4,w-8,std::floor(lit*(4-i)/4),alpha(accent,9));
    cv.rect(x+10,y+4,w-20,1,alpha(accent,120));
    if (h>=60) for (float cx : {x+8,x+w-12}) for (float cy : {y+8,y+h-12}) {
        cv.rect(cx,cy,4,4,blend(accent,ink,.45f));
        cv.rect(cx,cy,2,2,accent);
    }
}

void button(const Canvas& cv, float x, float y, float w, std::string_view label, bool active, bool enabled) {
    if (active) {
        for (int i=3;i>0;--i) cv.rect(x-i*2.f,y-i*2.f,w+i*4.f,35+i*4.f,alpha(teal,14));
        plate(cv,x,y,w,35,{25,66,68,255},teal);
        cv.rect(x+4,y+3,w-8,12,{37,86,86,255});
        cv.rect(x+4,y+30,w-8,3,{16,46,50,255});
        cv.polygon({{x+7,y+12},{x+13,y+18},{x+7,y+24}},amber);
        cv.diamond({x+w-16,y+17},5,alpha(ink,160));
        cv.diamond({x+w-16,y+17},4,teal);
    } else {
        plate(cv,x,y,w,35,pane,rule);
        cv.rect(x+4,y+2,w-8,1,alpha(moss,70));
    }
    const Vec at{x+(active ? 20.f : 16.f),y+10};
    if (enabled) text(cv,at+Vec{2,2},label,2,alpha(outline,200));
    text(cv,at,label,2,enabled ? (active ? Color{226,255,240,255} : cream) : muted);
}

// A line in a list: quiet bands, with a lit plate under the one in hand.
static void menuRow(const Canvas& cv, float y, float h, int index, bool active) {
    if (active) {
        plate(cv,232,y-1,496,h+2,{25,66,68,255},teal);
        cv.rect(236,y+1,488,h*.4f,{35,82,82,255});
        cv.polygon({{238,y+h*.5f-5},{243,y+h*.5f},{238,y+h*.5f+5}},amber);
    } else if (index%2==0) cv.rect(235,y,490,h,alpha(ink,110));
}

} // namespace tideward::drawing

namespace tideward {
using namespace drawing;

// What ended the fight, and what would have helped.
static void defeatRecap(const Canvas& cv, const Battle& battle) {
    std::string cause, tip;
    if (battle.challenge==Challenge::Timed && battle.player.health>0) {
        cause="THE TRIAL CLOCK RAN OUT";
        tip="CLOSE THE GAP WHILE ENEMIES RECOVER.";
    } else if (battle.lastDamage) {
        const auto& last=*battle.lastDamage;
        constexpr std::array attacks{"STRIKE","LUNGE","COUNTER","DIVE","FIRE BREATH"};
        constexpr std::array answers{"GUARD JUST BEFORE THE SWING LANDS.","DODGE ACROSS THE LUNGE PATH.",
            "WAIT FOR THE FOLLOW-UP SWING BEFORE ATTACKING.","LEAVE THE LANDING RING WHEN IT LOCKS.",
            "STEP OUT OF THE MARKED FIRE LANE."};
        constexpr std::array hazards{"","FLOOD SURGE","CINDERS","CURRENT","MEDUSA'S GAZE","FIRE BREATH"};
        constexpr std::array exits{"","STEP OUTSIDE THE FLOOD RING.","LEAVE THE RING BEFORE THE CINDERS FALL.",
            "STEP OUT OF THE CURRENT BEFORE IT BREAKS.","LEAVE THE MARKED LANE BEFORE THE BEAM FIRES.",
            "STEP OUT OF THE MARKED FIRE LANE."};
        if (last.enemy) {
            const auto attack=static_cast<std::size_t>(last.attack);
            cause=std::string("FELLED BY ")+(battle.node==mirrorWarden && *last.enemy==EnemyType::Regent ? "MIRROR WARDEN" : enemyName(*last.enemy));
            tip=std::string(attacks[attack])+" / "+answers[attack];
        } else {
            const auto hazard=static_cast<std::size_t>(last.hazard);
            cause=std::string("FELLED BY ")+hazards[hazard];
            tip=exits[hazard];
        }
    }
    center(cv,480,211,cause,2,coral);
    center(cv,480,234,tip,1,cream);
}

// The boons a hero carries, side by side under the lists of strikes.
static void boonStrip(const Canvas& cv, const Battle& battle) {
    if (!battle.hasBoons()) return;
    std::vector<std::size_t> owned;
    for (std::size_t i=0;i<boons.size();++i) if (battle.hasBoon(static_cast<Boon>(i))) owned.push_back(i);
    constexpr float x=22, y=477, w=916, h=56;
    panel(cv,x,y,w,h,amber);
    // Each boon takes the width its text needs. Three or more share the strip and wrap their effects.
    const float most=(w-16)/owned.size(), top=y+(owned.size()>2 ? 11.f : 14.f);
    std::vector<float> widths;
    float total=0;
    for (const auto boon : owned) {
        widths.push_back(std::min(most,44+std::max(textWidth(boons[boon].name,2),textWidth(boons[boon].effect,1))));
        total+=widths.back();
    }
    float left=std::floor(490-total/2);
    for (std::size_t n=0;n<owned.size();++n) {
        const auto& boon=boons[owned[n]];
        icon(cv,{left,top},boonIcons[owned[n]],2,amber);
        text(cv,{left+24,top},boon.name,2,cream);
        paragraph(cv,{left+24,top+20},boon.effect,static_cast<int>((most-39)/6),muted,1,10);
        if (n>0) cv.rect(left-10,y+10,1,h-20,rule);
        left+=widths[n];
    }
}

void View::banner(Screen overlay, const Battle& battle, const Options& options, int menu, bool practice, bool replay) {
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    const bool paused=overlay==Screen::Paused;
    const bool won=overlay==Screen::Victory;
    const Color hue=won ? teal : paused ? moss : coral;
    cv.rect(0,0,width,height,alpha(paused || won ? ink : Color{26,8,14,255},176));
    if (!paused) {
        // The hero as this crossing left them, in a window onto the place.
        constexpr SDL_Rect card{94,148,160,246};
        constexpr float floor=344;
        // Someone standing is seen against the sky. Someone lying down is seen from above, on the floor.
        const float horizon=won ? 304.f : 254.f;
        const int theme=sites[static_cast<std::size_t>(battle.node)].theme;
        const Vec focus{theme==0 ? 330.f : 480.f,236-horizon+card.y+card.h*.5f};
        plate(cv,card.x-4.f,card.y-4.f,card.w+8.f,card.h+8.f,outline,blend(rule,hue,.6f));
        auto* stage=beginStage();
        scenery->postcard(cv,theme,card,focus,battle.time,true);
        for (int i=0;i<5;++i) cv.rect(static_cast<float>(card.x),card.y+card.h-(i+1)*10.f,static_cast<float>(card.w),10,alpha(ink,static_cast<Uint8>(150-i*28)));
        if (!won) {
            cv.rect(static_cast<float>(card.x),static_cast<float>(card.y),static_cast<float>(card.w),static_cast<float>(card.h),alpha({22,8,18,255},132));
            for (int i=0;i<3;++i) cv.disk({170,floor-12},76-i*12.f,26-i*5.f,alpha(outline,84));
        } else for (int i=0;i<3;++i) cv.disk({174,floor},64-i*17.f,17-i*4.f,alpha(teal,28));
        mood=sceneMood(theme);
        mood.source=mood.source-focus+Vec{card.x+card.w*.5f,card.y+card.h*.5f};
        Fighter pose;
        // A caster in a tall hat takes up more of the floor, so step back to fit them in.
        const bool robed=castsSpells(battle.character);
        pose.position={won ? 172.f : robed ? 229.f : 196.f,won ? floor : floor-8};
        pose.gait=battle.player.gait;
        if (!won) {
            pose.health=0;
            pose.fall=1.6f;
        } else if (robed) {
            pose.action=Action::Heavy;
            pose.timer=attackProfile(pose.action,battle.character)->impact*.74f;
        } else pose.shieldRaise=.55f;
        figure(cv,pose,playerStyle(battle.character),options.gore,!won && robed ? 1.02f : 1.30f,false);
        insetStage(stage,card);
    }
    panel(cv,274,147,412,paused ? 322 : 247,hue);
    const bool recovered=won && !replay && battle.node==finalNode;
    const auto victory=practice ? "TRAINING COMPLETE" : replay ? "REPLAY CLEARED"
        : recovered ? "WARPSTONE RECOVERED" : "CROSSING SECURED";
    centerLabel(cv,480,176,paused ? "EXPEDITION PAUSED" : won ? victory : battle.challenge==Challenge::Timed && battle.player.health>0 ? "TIME EXPIRED" : "LAMP EXTINGUISHED",3,
                won ? teal : paused ? cream : Color{255,172,150,255});
    if (!paused && !won) defeatRecap(cv,battle);
    else center(cv,480,212,paused ? (practice ? "TRAINING YARD" : sites[static_cast<std::size_t>(battle.node)].name)
        : recovered ? "TAKE THE WARPSTONE TO LANTERN"
        : !replay ? (practice ? "YOUR EXPEDITION IS READY" : sites[static_cast<std::size_t>(battle.node)].reward)
        : "THE CHART CHECKPOINT IS INTACT",2,won ? amber : muted);
    if (won && battle.courtKey) {
        const auto found=std::string(battle.courtKey->name)+" RECOVERED";
        const Color own=courtKeyColors[static_cast<std::size_t>(sites[static_cast<std::size_t>(battle.node)].region)];
        center(cv,490,236,found,1,own);
        keyIcon(cv,{476-textWidth(found,1)/2,239},.8f,own);
    }
    button(cv,layout::result.x,layout::result.firstY,layout::result.width,paused ? "RESUME" : recovered ? "RETURN TO THE COAST"
        : won ? "CONTINUE" : "RETRY SITE",menu==0);
    if (!won) button(cv,layout::result.x,layout::result.secondY,layout::result.width,practice ? "RETURN TO TITLE" : "RETURN TO CHART",menu==1);
    if (paused) button(cv,layout::result.x,layout::result.thirdY,layout::result.width,"OPTIONS",menu==2);
    if (won) {
        const std::array<std::pair<const char*,std::string>,4> tally{{
            {"TIME",std::to_string(static_cast<int>(std::ceil(battle.time)))+"S"},
            {"PARRIES",std::to_string(battle.parries)},
            {"DAMAGE TAKEN",std::to_string(static_cast<int>(std::ceil(battle.damageTaken)))},
            {"BEST CHAIN",std::to_string(battle.bestChain)}}};
        cv.rect(300,302,360,48,alpha(ink,120));
        for (std::size_t i=0;i<tally.size();++i) {
            const float x=345+i*90.f;
            if (i>0) cv.rect(x-46,308,1,36,rule);
            center(cv,x,309,tally[i].second,2,i==3 ? amber : cream);
            center(cv,x,332,tally[i].first,1,muted);
        }
    }
    if (paused) {
        center(cv,480,396,controlName(options,Binding::Light)+" LIGHT   "+controlName(options,Binding::Heavy)
            +" HEAVY   "+controlName(options,Binding::Guard)+" GUARD",1,cream);
        center(cv,480,412,controlName(options,Binding::Dodge)+" DODGE   "+controlName(options,Binding::Flare)+" FLARE",1,cream);
        center(cv,480,428,"HOLD A DIRECTION WITH AN ATTACK FOR ANOTHER STRIKE",1,teal);
        strikeSheet(cv,22,battle.character,false,options);
        strikeSheet(cv,698,battle.character,true,options);
        boonStrip(cv,battle);
    }
    keycap(cv,keycap(cv,396,paused ? 445.f : 364.f,"ENTER","SELECT"),paused ? 445.f : 364.f,"ARROWS","MOVE");
}

void View::settings(const Options& options, int menu, float time) {
    const Canvas cv{renderer};
    vista(titleTheme,time,125);
    panel(cv,208,57,544,460);
    label(cv,{235,80},"OPTIONS",4,cream);
    cv.rect(235,119,490,2,rule);
    text(cv,{725-textWidth("UP / DOWN SELECT   LEFT / RIGHT ADJUST",1),103},"UP / DOWN SELECT   LEFT / RIGHT ADJUST",1,muted);
    constexpr std::array labels{"MUSIC VOLUME","EFFECTS VOLUME","WARNING VOLUME","FULLSCREEN","CAMERA SHAKE","GORE",
        "DIFFICULTY","INTEGER SCALING","VSYNC","HAZARD COLORS","REDUCE FLASHES","PIXEL ART","CHARACTER PIXELS",
        "HUD TEXT SIZE","CRT FILTER","REMAP CONTROLS","BACK"};
    const std::array<std::string,static_cast<int>(Setting::Count)> values{std::to_string(options.music*10)+"%",
        std::to_string(options.effects*10)+"%",std::to_string(options.warnings*10)+"%",options.fullscreen ? "ON" : "OFF",
        options.shake ? "ON" : "OFF",options.gore ? "ON" : "OFF",difficultyNames[static_cast<std::size_t>(options.difficulty)],
        options.integerScale ? "ON" : "OFF",options.vsync ? "ON" : "OFF",
        options.accessibleColors ? "HIGH CONTRAST" : "STANDARD",options.reduceFlashes ? "ON" : "OFF",options.pixelArt ? "ON" : "OFF",
        characterPixelNames[static_cast<std::size_t>(options.characterPixels)],options.hudText==HudText::Large ? "LARGE" : "NORMAL",
        options.crt ? options.pixelArt ? "ON" : "ON / NEEDS PIXEL ART" : "OFF","",""};
    for (int i=0;i<static_cast<int>(Setting::Count);i++) {
        const float y=layout::settings.rowY+i*layout::settings.rowPitch, line=y+(layout::settings.rowHeight-14)/2;
        const bool active=i==menu;
        menuRow(cv,y,layout::settings.rowHeight,i,active);
        text(cv,{249,line},labels[i],2,active ? teal : cream);
        if (i<3) {
            const std::array volumes{options.music,options.effects,options.warnings};
            bar(cv,{480,line+4},103,volumes[i]/10.f,teal,7);
            text(cv,{596,line},"-",2,muted);
            text(cv,{691,line},"+",2,muted);
        }
        if (!values[i].empty()) text(cv,{679-textWidth(values[i],2),line},values[i],2,cream);
    }
    text(cv,{235,491},"ESC BACK   /   OPTIONS SAVE AUTOMATICALLY",1,muted);
}

void View::bindings(const Options& options, Character character, int menu, bool awaitingBinding, float time) {
    const Canvas cv{renderer};
    vista(titleTheme,time,125);
    panel(cv,208,57,544,460);
    label(cv,{235,80},"CONTROLS",4,cream);
    cv.rect(235,119,490,2,rule);
    text(cv,{474,128},"KEYBOARD",1,teal);
    text(cv,{624,128},"CONTROLLER",1,teal);
    for (int i=0;i<static_cast<int>(bindingCount)+2;++i) {
        const float y=layout::bindings.rowY+i*layout::bindings.rowPitch;
        const bool active=i==menu;
        menuRow(cv,y,layout::bindings.rowHeight,i,active);
        const bool binding=i<static_cast<int>(bindingCount);
        text(cv,{249,y+4},binding ? bindingNames[i] : i==static_cast<int>(bindingCount) ? "RESTORE DEFAULTS" : "BACK",
             2,active ? teal : cream);
        if (!binding) continue;
        text(cv,{474,y+7},keyName(options,static_cast<Binding>(i)),1,cream);
        text(cv,{624,y+7},i<static_cast<int>(padBindingCount) ? padName(options,static_cast<Binding>(i)) : "STICK / D-PAD",1,cream);
    }
    cv.rect(235,411,490,1,rule);
    text(cv,{249,418},"DIRECTION + ATTACK",1,teal);
    text(cv,{474,418},"LIGHT",1,teal);
    text(cv,{624,418},"HEAVY",1,teal);
    strikeTable(cv,{249,431},474,624,character,nullptr);
    constexpr std::array ways{"NO DIRECTION","TOWARD A FOE","UP","DOWN","AWAY FROM IT"};
    for (std::size_t i=0;i<ways.size();++i) text(cv,{264,431+i*11.f},ways[i],1,cream);
    text(cv,{235,490},awaitingBinding ? "PRESS A NEW KEY OR BUTTON   /   ESC OR START CANCEL"
        : "ENTER / A CHANGE   /   ARROW KEYS ALWAYS MOVE",1,awaitingBinding ? amber : muted);
}

void View::boonChoice(const Expedition& expedition, int menu, float time) {
    const int region=expedition.pendingBoonRegion();
    if (region<0) return;
    const Canvas cv{renderer};
    const auto& chapter=regions[static_cast<std::size_t>(region)];
    const Color hue=courtKeyColors[static_cast<std::size_t>(region)];
    vista(sites[static_cast<std::size_t>(chapter.last)].theme,time,96);
    panel(cv,206,84,548,358,hue);
    centerLabel(cv,480,108,"CHOOSE A TIDE BOON",3,cream);
    center(cv,480,142,chapter.name,2,hue);
    cv.rect(layout::boonChoice.x,174,layout::boonChoice.width,2,rule);
    cv.diamond({480,175},5,hue);
    const auto offers=expedition.boonOffers();
    for (int i=0;i<boonOfferCount;++i) {
        const auto boon=static_cast<std::size_t>(offers[static_cast<std::size_t>(i)]);
        const bool active=i==menu;
        const float x=layout::boonChoice.x, y=layout::boonChoice.y+i*layout::boonChoice.pitch, w=layout::boonChoice.width, h=layout::boonChoice.height;
        if (active) for (int k=3;k>0;--k) cv.rect(x-k*2.f,y-k*2.f,w+k*4.f,h+k*4.f,alpha(teal,14));
        plate(cv,x,y,w,h,active ? Color{25,66,68,255} : Color{16,32,38,255},active ? teal : rule);
        cv.rect(x+4,y+3,w-8,active ? 22.f : 1.f,active ? Color{35,82,82,255} : alpha(moss,70));
        plate(cv,x+12,y+10,41,41,outline,active ? amber : rule);
        icon(cv,{x+20,y+18},boonIcons[boon],3,active ? amber : blend(amber,ink,.32f));
        text(cv,{x+68,y+15},boons[boon].name,2,active ? Color{226,255,240,255} : cream);
        text(cv,{x+68,y+38},boons[boon].effect,1,active ? cream : muted);
        if (active) {
            cv.diamond({x+w-18,y+h/2},5,alpha(ink,160));
            cv.diamond({x+w-18,y+h/2},4,teal);
        }
    }
    keycap(cv,keycap(cv,372,416,"UP / DOWN","SELECT"),416,"ENTER / A","CLAIM");
}

// Darkness gathers in steps from the left, so writing can stand on the scene itself.
static void aside(const Canvas& cv, float reach, int strength) {
    constexpr int steps=24;
    for (int i=0;i<steps;++i) cv.rect(i*reach/steps,0,reach/steps,height,alpha(ink,static_cast<Uint8>(strength*(steps-i)/steps)));
}

void View::chapter(int region, Character character, float time) {
    const Canvas cv{renderer};
    const int theme=sites[static_cast<std::size_t>(regions[static_cast<std::size_t>(region)].first)].theme;
    const Color hue=courtKeyColors[static_cast<std::size_t>(region)];
    auto* stage=beginStage();
    place(cv,theme,time);
    aside(cv,800,214);
    // The traveler stops to take the place in.
    mood=sceneMood(theme);
    Fighter traveler;
    traveler.position={742,414};
    traveler.gait=time*1.7f;
    figure(cv,traveler,playerStyle(character),false,1.6f,false);
    scenery->front(cv,theme,0);
    endStage(stage);
    label(cv,{62,112},"CHAPTER "+std::to_string(region+1),2,hue);
    cv.rect(62,134,150,2,alpha(hue,150));
    cv.diamond({222,135},4,hue);
    label(cv,{58,150},regions[static_cast<std::size_t>(region)].name,5,cream);
    paragraph(cv,{62,214},regions[static_cast<std::size_t>(region)].arrival,42,cream,2,11);
    button(cv,61,332,260,"OPEN CHART [ENTER]",true);
}

// Six totals in two rows, on a quiet band of their own.
static void expeditionTotals(const Canvas& cv, const ExpeditionStats& stats, float x, float y, float pitch) {
    const auto seconds=stats.playTicks/simulationHz;
    const auto twoDigits=[](std::uint64_t value) { return (value<10 ? "0" : "")+std::to_string(value); };
    const std::array<std::pair<const char*,std::string>,6> totals{{
        {"DEFEATS",std::to_string(stats.defeats)}, {"PARRIES",std::to_string(stats.parries)}, {"RIPOSTES",std::to_string(stats.ripostes)},
        {"EXECUTIONS",std::to_string(stats.executions)}, {"FLARES USED",std::to_string(stats.flaresUsed)},
        {"PLAY TIME",std::to_string(seconds/3600)+":"+twoDigits(seconds/60%60)+":"+twoDigits(seconds%60)}}};
    cv.rect(x,y,pitch*3,76,alpha(ink,130));
    for (std::size_t i=0;i<totals.size();++i) {
        const float middle=x+pitch*(i%3+.5f), top=y+8+i/3*35;
        const auto& [name,value]=totals[i];
        const int scale=textWidth(value,2)<pitch-8 ? 2 : 1;
        if (i%3>0) cv.rect(middle-pitch/2,top,1,25,rule);
        center(cv,middle,top+(scale>1 ? 0.f : 4.f),value,scale,cream);
        center(cv,middle,top+18,name,1,muted);
    }
}

void View::chartPause(const Expedition& expedition, int menu) {
    const Canvas cv{renderer};
    cv.rect(0,0,width,height,alpha(ink,176));
    panel(cv,254,103,452,316,moss);
    centerLabel(cv,480,125,"EXPEDITION PAUSED",3,cream);
    expeditionTotals(cv,expedition.stats,276,162,136);
    button(cv,layout::result.x,layout::result.firstY,layout::result.width,"RESUME CHART",menu==0);
    button(cv,layout::result.x,layout::result.secondY,layout::result.width,"RETURN TO TITLE",menu==1);
    button(cv,layout::result.x,layout::result.thirdY,layout::result.width,"OPTIONS",menu==2);
    keycap(cv,keycap(cv,396,395,"ENTER","SELECT"),395,"ARROWS","MOVE");
}

void View::ending(const Expedition& expedition, float time) {
    const Canvas cv{renderer};
    auto* stage=beginStage();
    coast(cv,time,true);
    aside(cv,640,196);
    mood=sceneMood(titleTheme);
    mood.key={255,214,164,255};
    Fighter keeper;
    keeper.position={651,480};
    keeper.gait=time*1.7f;
    keeper.facing={-1,0};
    figure(cv,keeper,playerStyle(expedition.character),false,1.12f,false);
    endStage(stage);
    label(cv,{62,112},"THE DROWNED COAST",2,amber);
    cv.rect(62,134,196,2,alpha(amber,150));
    cv.diamond({268,135},4,amber);
    label(cv,{58,150},"THE CURSE BREAKS",5,cream);
    paragraph(cv,{62,214},"The warpstone rekindles the beacon. By dawn, the statues on the quay stir and the first boats find their way home.",40,cream,2,11);
    text(cv,{62,302},"CROSSINGS SECURED  "+std::to_string(expedition.crossings)+" / "+std::to_string(nodeCount-1),1,teal);
    expeditionTotals(cv,expedition.stats,61,322,155);
    button(cv,layout::ending.titleX,layout::ending.y,layout::ending.titleWidth,"TITLE [ENTER]",true);
    button(cv,layout::ending.chartX,layout::ending.y,layout::ending.chartWidth,"EXPLORE CHART [E]",false);
}

} // namespace tideward
