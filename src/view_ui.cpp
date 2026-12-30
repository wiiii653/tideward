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
    cv.color(c);
    if (!pixels.empty()) SDL_RenderFillRects(cv.r, pixels.data(), static_cast<int>(pixels.size()));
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
float keycap(const Canvas& cv, float x, float y, std::string_view key, std::string_view use) {
    const float w=textWidth(key,1)+10;
    cv.rect(x,y+2,w,14,alpha(outline,235));
    cv.rect(x+1,y+1,w-2,12,{52,78,86,255});
    cv.rect(x+1,y+1,w-2,1,{128,160,164,255});
    cv.rect(x+1,y+13,w-2,2,{26,42,50,255});
    text(cv,{x+5,y+4},key,1,cream);
    label(cv,{x+w+5,y+4},use,1,cream);
    return x+w+5+textWidth(use,1)+16;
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
    center(cv,480,212,paused ? (practice ? "TRAINING YARD" : sites[static_cast<std::size_t>(battle.node)].name)
        : recovered ? "TAKE THE WARPSTONE TO LANTERN"
        : won && !replay ? (practice ? "YOUR EXPEDITION IS READY" : sites[static_cast<std::size_t>(battle.node)].reward)
        : "THE CHART CHECKPOINT IS INTACT",2,won ? amber : muted);
    if (won && battle.courtKey) {
        const auto found=std::string(battle.courtKey->name)+" RECOVERED";
        const Color own=courtKeyColors[static_cast<std::size_t>(sites[static_cast<std::size_t>(battle.node)].region)];
        center(cv,490,236,found,1,own);
        keyIcon(cv,{476-textWidth(found,1)/2,239},.8f,own);
    }
    button(cv,320,256,320,paused ? "RESUME" : recovered ? "RETURN TO THE COAST"
        : won ? "CONTINUE" : "RETRY CROSSING",menu==0);
    if (!won) button(cv,320,301,320,practice ? "RETURN TO TITLE" : "RETURN TO CHART",menu==1);
    if (paused) button(cv,320,346,320,"OPTIONS",menu==2);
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
        "DIFFICULTY","INTEGER SCALING","VSYNC","HAZARD COLORS","REDUCE FLASHES","PIXEL ART","CHARACTER PIXELS","REMAP CONTROLS","BACK"};
    const std::array<std::string,static_cast<int>(Setting::Count)> values{std::to_string(options.music*10)+"%",
        std::to_string(options.effects*10)+"%",std::to_string(options.warnings*10)+"%",options.fullscreen ? "ON" : "OFF",
        options.shake ? "ON" : "OFF",options.gore ? "ON" : "OFF",difficultyNames[static_cast<std::size_t>(options.difficulty)],
        options.integerScale ? "ON" : "OFF",options.vsync ? "ON" : "OFF",
        options.accessibleColors ? "HIGH CONTRAST" : "STANDARD",options.reduceFlashes ? "ON" : "OFF",options.pixelArt ? "ON" : "OFF",
        characterPixelNames[static_cast<std::size_t>(options.characterPixels)],"",""};
    for (int i=0;i<static_cast<int>(Setting::Count);i++) {
        const float y=layout::settings.rowY+i*layout::settings.rowPitch;
        const bool active=i==menu;
        menuRow(cv,y,layout::settings.rowHeight,i,active);
        text(cv,{249,y+4},labels[i],2,active ? teal : cream);
        if (i<3) {
            const std::array volumes{options.music,options.effects,options.warnings};
            bar(cv,{480,y+8},103,volumes[i]/10.f,teal,7);
            text(cv,{596,y+4},"-",2,muted);
            text(cv,{691,y+4},"+",2,muted);
        }
        if (!values[i].empty()) text(cv,{679-textWidth(values[i],2),y+4},values[i],2,cream);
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
    text(cv,{62,308},"CROSSINGS SECURED  "+std::to_string(expedition.crossings)+" / "+std::to_string(nodeCount-1),1,teal);
    button(cv,61,332,200,"TITLE [ENTER]",true);
    button(cv,276,332,250,"EXPLORE CHART [E]",false);
}

} // namespace tideward
