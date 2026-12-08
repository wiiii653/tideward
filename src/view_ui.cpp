#include "view_draw.hpp"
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

void paragraph(const Canvas& cv, Vec position, std::string_view value, int columns, Color c, int scale = 2) {
    while (!value.empty()) {
        auto count = value.size();
        if (count > static_cast<std::size_t>(columns)) {
            count = value.rfind(' ', columns);
            if (count == std::string_view::npos || count == 0) count = static_cast<std::size_t>(columns);
        }
        text(cv, position, value.substr(0, count), scale, c);
        value.remove_prefix(count);
        if (!value.empty() && value.front() == ' ') value.remove_prefix(1);
        position.y += 10 * scale;
    }
}

void bar(const Canvas& cv, Vec point, float width, float ratio, Color fill, float height) {
    cv.rect(point.x,point.y,width,height,{20,38,44,255});
    cv.rect(point.x,point.y,width*std::clamp(ratio,0.f,1.f),height,fill);
    cv.frame(point.x-1,point.y-1,width+2,height+2,rule);
}

void button(const Canvas& cv, float x, float y, float w, std::string_view label, bool active, bool enabled = true) {
    const Color line = active ? teal : rule;
    cv.rect(x,y,w,35,active ? Color{27,61,62,255} : pane);
    cv.frame(x,y,w,35,line);
    cv.rect(x,y,3,35,active ? teal : rule);
    text(cv,{x+15,y+10},label,2,enabled ? (active ? teal : cream) : muted);
    if (active) cv.diamond({x+w-15,y+17},4,teal);
}

constexpr std::array characterNames{"KNIGHT","WAR PRINCESS","WIZARD","SORCERESS"};

} // namespace tideward::drawing

namespace tideward {
using namespace drawing;

void View::title(int menu, bool hasExpedition, Character character, float time) {
    const Canvas cv{renderer};
    auto* stage=beginStage();
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    lighthouse(cv,764,374,1.26f,true);
    atmosphere(cv,time,4);
    for (int i=0;i<12;i++) reeds(cv,{528.f+i*45,463+random(i,71)*52},.7f+random(i,80),i+400);
    for (int i=0;i<32;i++) {
        const float x=493+random(i,11)*455;
        const float y=135+std::fmod(random(i,43)*300+time*(4+random(i,81)*8),278.f);
        cv.rect(x,y,1+(i%3==0),1,alpha(cream,65+i%5*20));
    }
    for (int i=0;i<28;i++) cv.rect(i*17.f,0,17,height,alpha(ink,static_cast<Uint8>(185-i*6)));
    Fighter keeper;
    keeper.position={651,477};
    keeper.gait=time*1.8f;
    keeper.facing={-1,0};
    figure(cv,keeper,playerStyle(character),false);
    cv.line({492,477},{930,477},alpha(muted,59));
    endStage(stage);
    cv.frame(22,22,916,496,alpha(moss,100));
    cv.line({52,95},{270,95},moss);
    text(cv,{52,77},"THE DROWNED COAST",2,teal);
    text(cv,{57,126},"TIDEWARD",8,alpha(ink,230));
    text(cv,{52,120},"TIDEWARD",8,cream);
    paragraph(cv,{54,198},"Carry the last light through a flooded coast. Find what keeps the waters rising.",34,cream);
    constexpr std::array<std::string_view,5> labels{"CONTINUE","NEW EXPEDITION","TRAINING","OPTIONS","QUIT"};
    for (int i=0;i<(hasExpedition ? 5 : 4);i++) {
        button(cv,53,layout::title.menuY+i*layout::title.menuPitch,267,labels[i+(hasExpedition ? 0 : 1)],menu==i);
    }
    text(cv,{53,494},"ENTER SELECT  /  ARROWS MOVE",1,muted);
}

void View::characterSelect(int menu, float time) {
    const Canvas cv{renderer};
    auto* stage=beginStage();
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    atmosphere(cv,time,4);
    cv.rect(0,0,width,height,alpha(ink,172));
    cv.frame(22,22,916,496,alpha(moss,100));
    center(cv,480,53,"CHOOSE YOUR CHARACTER",4,cream);
    cv.line({layout::characters.x,95},{width-layout::characters.x,95},rule);

    constexpr std::array accents{teal,amber,frostAccent,flameAccent};
    constexpr std::array lightAttacks{"SWORD SLASH","SWORD SLASH","FROST BOLT","FLAME FAN"};
    constexpr std::array heavyAttacks{"HEAVY SWEEP","HEAVY SWEEP","LIGHTNING LANCE","FIRE RING"};
    for (int i=0;i<static_cast<int>(playableCharacters.size());i++) {
        const auto character=playableCharacters[i];
        const bool active=menu==i;
        const float x=layout::characters.x+i*layout::characters.pitch;
        const float middle=x+layout::characters.width*.5f;
        const Color accent=accents[i];
        cv.rect(x,layout::characters.y,layout::characters.width,layout::characters.height,pane);
        cv.disk({middle,224},75,75,alpha(accent,active ? 25 : 14));
        cv.disk({middle,224},82,82,alpha(accent,active ? 92 : 51),false);
        cv.disk({middle,224},85,85,alpha(accent,31),false);

        Fighter preview;
        preview.position={middle,322};
        preview.facing={i%2==0 ? 1.f : -1.f,0};
        preview.gait=time*1.7f+i;
        figure(cv,preview,playerStyle(character),false,1.43f);

        cv.rect(x,339,layout::characters.width,73,active ? blend(pane,accent,.13f) : pane);
        cv.line({x,339},{x+layout::characters.width,339},active ? accent : rule);
        center(cv,middle,349,characterNames[i],2,active ? accent : cream);
        center(cv,middle,375,std::string("LIGHT / ")+lightAttacks[i],1,muted);
        center(cv,middle,391,std::string("HEAVY / ")+heavyAttacks[i],1,muted);
        cv.frame(x,layout::characters.y,layout::characters.width,layout::characters.height,active ? accent : rule);
    }
    endStage(stage);
    button(cv,layout::characters.x,layout::characters.backY,layout::characters.backWidth,"BACK",false);
    text(cv,{414,495},"ARROWS / D-PAD MOVE   ENTER / A SELECT   ESC / B BACK",1,muted);
}

void View::chart(const Expedition& run, int selected, float time, Challenge challenge) {
    const Canvas cv{renderer};
    const int region=sites[selected].region;
    const auto& chapter=regions[region];
    const auto trail=run.drake();
    const bool carrying=run.carryingWarpstone();
    SDL_RenderCopy(renderer,backdrops[firstChartTexture+region],nullptr,nullptr);
    cv.rect(0,0,960,78,pane);
    cv.line({0,77},{960,77},rule);
    cv.rect(712,78,248,405,pane);
    cv.line({712,78},{712,482},rule);
    cv.rect(0,481,960,59,pane);
    cv.line({0,481},{960,481},rule);
    text(cv,{24,18},chapter.name,3,cream);
    text(cv,{26,49},carrying ? "TAKE THE WARPSTONE TO LANTERN ON THE COAST" : chapter.objective,1,
         carrying ? warpstoneColor : muted);
    text(cv,{514,23},run.highTide() ? "HIGH TIDE" : "LOW TIDE",2,run.highTide() ? coral : teal);
    text(cv,{514,47},"SECURED " + std::to_string(run.crossings) + " / " + std::to_string(nodeCount-1),1,muted);
    text(cv,{689,23},chapter.tokens,2,cream);
    text(cv,{689,49},"COURT KEYS  "+std::to_string(run.courtKeyCount())+" / 4",1,amber);
    const int tokens=run.tokens(region);
    for (int i=0;i<3;i++) {
        cv.diamond({872.f+i*22,29},7,i<tokens ? amber : rule);
        if (i<tokens) cv.diamond({872.f+i*22,27},2,cream);
    }

    for (int x=29;x<713;x+=38) cv.line({static_cast<float>(x),78},{static_cast<float>(x),481},alpha(moss,31));
    for (int y=103;y<481;y+=38) cv.line({0,static_cast<float>(y)},{712,static_cast<float>(y)},alpha(moss,31));
    const auto drawRoute=[&](int from, int to, Color color, bool open) {
        const auto a=sites[from].chart, b=sites[to].chart;
        const float distance=length(b-a);
        for (float traveled=15;traveled<distance-17;traveled+=9)
            cv.segment(a+(b-a)*(traveled/distance),a+(b-a)*((traveled+4)/distance),2,color);
        if (open && distance>35) {
            const float spot=15+std::fmod(time*30,distance-34);
            cv.diamond(a+(b-a)*(spot/distance),2,cream);
        }
    };
    for (const auto& pair : routes) {
        if (sites[pair[0]].region!=region || sites[pair[1]].region!=region) continue;
        const bool active=run.done(pair[0]) && (run.reachable(pair[1]) || run.done(pair[1]));
        drawRoute(pair[0],pair[1],active ? alpha(teal,142) : alpha(moss,110),active && !run.done(pair[1]));
    }
    if (region==sites[lanternNode].region)
        drawRoute(floodgate,lanternNode,carrying ? warpstoneColor : alpha(run.warpstoneDelivered ? teal : moss,142),carrying);
    for (int i=0;i<regionCount;i++) {
        const float x=layout::chart.tabX+layout::chart.tabWidth*i;
        const bool available=i<=run.activeRegion();
        cv.rect(x,93,layout::chart.tabWidth-6,29,i==region ? Color{27,61,62,255} : pane);
        cv.frame(x,93,layout::chart.tabWidth-6,29,i==region ? teal : rule);
        text(cv,{x+10,104},regions[i].tab,1,available ? cream : muted);
        if (!available) text(cv,{x+92,104},"LOCK",1,moss);
    }
    for (int offset=0;offset<chapter.mapSiteCount();++offset) {
        const int i=chapter.mapSite(offset);
        const auto& site=sites[i];
        const Vec point=site.chart;
        const bool lantern=site.kind==Kind::Lantern;
        const bool cleared=lantern ? run.warpstoneDelivered : run.done(i);
        const bool available=lantern ? carrying : run.reachable(i);
        const Color c=available ? (lantern ? warpstoneColor : amber) : cleared ? teal : muted;
        if (i==selected) {
            cv.disk(point,22+std::sin(time*4)*2,22+std::sin(time*4)*2,alpha(cream,181),false);
            cv.disk(point,24,24,alpha(ink,115),false);
        }
        if (available && !cleared) {
            const float pulse=.5f+.5f*std::sin(time*4-i*.38f);
            cv.disk(point,15+pulse*5,15+pulse*5,alpha(c,static_cast<Uint8>(122-pulse*82)),false);
        }
        cv.disk(point,14,14,alpha(ink,230));
        cv.disk(point,13,13,available || cleared ? c : rule,false);
        if (lantern) {
            cv.polygon({point+Vec{-5,7},point+Vec{-3,-2},point+Vec{3,-2},point+Vec{5,7}},c);
            cv.polygon({point+Vec{-6,-3},point+Vec{0,-9},point+Vec{6,-3}},c);
            cv.rect(point.x-2,point.y-3,4,3,available || cleared ? cream : ink);
        } else if (site.kind==Kind::Relay) cv.diamond(point,6,c);
        else if (site.kind==Kind::Boss) {
            cv.polygon({{point.x-4,point.y+6},{point.x-3,point.y-3},{point.x+3,point.y-3},{point.x+4,point.y+6}},c);
            cv.diamond({point.x,point.y-7},3,c);
        } else if (site.kind==Kind::Harbor) {
            cv.polygon({{point.x-7,point.y-1},{point.x,point.y-7},{point.x+7,point.y-1}},c);
            cv.rect(point.x-5,point.y,10,6,c);
        } else if (courtKeyAt(i)) keyIcon(cv,point,1,cleared ? teal : available ? courtKeyColors[region] : muted);
        else if (site.kind==Kind::Gauntlet) {
            cv.frame(point.x-6,point.y-6,12,12,c);
            cv.diamond(point,4,c);
        }
        else cv.disk(point,4,4,c);
        if (cleared && !lantern) {
            const Vec badge=point+Vec{11,-10};
            cv.disk(badge,6,6,ink);
            cv.segment(badge+Vec{-3,0},badge+Vec{-1,2.5f},1.6f,teal);
            cv.segment(badge+Vec{-1,2.5f},badge+Vec{3.5f,-3},1.6f,teal);
        }
        const float w=textWidth(site.name,1)+12;
        cv.rect(point.x-w/2,point.y+23,w,14,alpha(ink,214));
        center(cv,point.x,point.y+27,site.name,1,i==selected ? cream : c);
    }
    if (trail.site!=drakeMarkerSite || time<lastChartDraw) {
        const bool sameRegion=drakeMarkerSite>=0 && trail.site>=0 && time>=lastChartDraw
            && sites[drakeMarkerSite].region==sites[trail.site].region;
        drakeMarkerFrom=sameRegion ? sites[drakeMarkerSite].chart : trail.site>=0 ? sites[trail.site].chart : Vec{};
        drakeMarkerSince=time;
        drakeMarkerSite=trail.site;
    }
    lastChartDraw=time;
    if (trail.site>=chapter.first && trail.site<=chapter.mapEnd()) {
        const float glide=ease((time-drakeMarkerSince)/.72f);
        const Vec p=interpolate(drakeMarkerFrom,sites[trail.site].chart,glide)+Vec{31,-26+std::sin(time*5)*3};
        const float wing=-8+std::sin(time*9)*5;
        const auto color=trail.hunting ? coral : teal;
        cv.polygon({p,p+Vec{-19,wing},p+Vec{-13,4},p+Vec{0,8},p+Vec{13,4},p+Vec{19,wing}},color);
        cv.diamond(p,4,cream);
    }
    const Vec compass{660,419};
    cv.disk(compass,26,26,alpha(moss,101),false);
    cv.segment({660,389},{660,449},1,alpha(moss,161));
    cv.segment({630,419},{690,419},1,alpha(moss,161));
    cv.polygon({{660,393},{665,420},{660,416},{655,420}},moss);
    text(cv,{657,376},"N",1,muted);

    const auto& site=sites[selected];
    const bool lantern=site.kind==Kind::Lantern;
    const bool open=run.reachable(selected);
    const bool hunted=trail.hunting && trail.site==selected;
    const bool keysRequired=selected==finalNode && !run.done(selected) && run.regionalBossesDefeated() && !open;
    text(cv,{730,100},lantern ? (carrying ? "WARPSTONE IN HAND" : run.warpstoneDelivered ? "BEACON LIT" : "WARPSTONE REQUIRED")
        : hunted ? "DRAKE INTERCEPTION" : run.done(selected) ? "SECURED" : open ? "CROSSING OPEN"
        : keysRequired ? "FOUR KEYS REQUIRED" : "ROUTE CLOSED",
         1,lantern && carrying ? warpstoneColor : hunted ? coral : open ? amber : teal);
    paragraph(cv,{730,124},site.name,17,cream,2);
    cv.line({730,161},{941,161},rule);
    paragraph(cv,{730,174},lantern && run.warpstoneDelivered ? "The beacon guides the first boats home."
        : lantern && carrying ? "Place the warpstone in the tower to light the beacon."
        : selected==finalNode && (open || run.done(selected))
        ? "Evade her gaze beam. Her attacks overlap as she grows weaker." : site.description,17,muted);
    if (selected==finalNode) {
        for (int i=0;i<regionCount;++i) {
            const auto& key=courtKeys[i];
            const float x=737.f+i%2*104, y=251.f+i/2*16;
            const auto color=run.done(key.site) ? courtKeyColors[i] : muted;
            keyIcon(cv,{x,y+3},.65f,color);
            text(cv,{x+11,y},key.name,1,color);
        }
    } else if (const auto* key=courtKeyAt(selected)) {
        const auto color=run.done(selected) ? teal : courtKeyColors[region];
        keyIcon(cv,{739,251},.9f,color);
        text(cv,{756,248},std::string(key->name)+(run.done(selected) ? " FOUND" : " HERE"),1,color);
    }
    if (hunted) text(cv,{730,266},"DRAKE BOUNTY +3 SALVAGE",1,coral);
    else if (site.modifier!=SiteModifier::None) {
        constexpr std::array modifiers{"","LOW VISIBILITY","SWIFT PATROL","DRIFTING CURRENT"};
        text(cv,{730,266},modifiers[static_cast<std::size_t>(site.modifier)],1,teal);
    }
    paragraph(cv,{730,280},lantern && run.warpstoneDelivered ? "QUEST COMPLETE" : site.reward,34,amber,1);
    cv.line({730,298},{941,298},rule);
    text(cv,{730,310},"VITALITY",1,cream);
    if (run.vitalityRank>0)
        text(cv,{792,310},"+"+std::to_string(run.vitalityRank*fortifyWaveSize)+" FOES",1,coral);
    const auto vitality=std::to_string(run.health)+" / "+std::to_string(run.maxHealth());
    text(cv,{940-textWidth(vitality,1),310},vitality,1,cream);
    bar(cv,{730,324},210,static_cast<float>(run.health)/run.maxHealth(),teal,7);
    text(cv,{730,346},"SALVAGE " + std::to_string(run.salvage),1,cream);
    text(cv,{854,346},"FLARES " + std::to_string(run.flares),1,cream);
    const auto upgrade=[&](Gear item,float y,float h,const char* label) {
        const int rank=run.rank(item);
        const bool maxed=rank==maxUpgradeRank;
        const bool enabled=!maxed && run.salvage>=run.price(item);
        cv.rect(layout::chart.buttonX,y,layout::chart.buttonWidth,h,enabled ? Color{27,61,62,255} : pane);
        cv.frame(layout::chart.buttonX,y,layout::chart.buttonWidth,h,enabled ? moss : rule);
        text(cv,{738,y+7},label,1,enabled ? teal : muted);
        text(cv,{854,y+7},std::to_string(rank)+"/"+std::to_string(maxUpgradeRank),1,cream);
        const auto cost=maxed ? std::string("MAX") : std::to_string(run.price(item))+" SALVAGE";
        text(cv,{933-textWidth(cost,1),y+7},cost,1,enabled ? amber : muted);
        if (item==Gear::Vitality) {
            const auto effect=maxed ? std::to_string(rank*fortifyWaveSize)+" EXTRA FOES PER BATTLE"
                : "+"+std::to_string(vitalityPerRank)+" VITALITY / +2 FOES";
            text(cv,{738,y+18},effect,1,coral);
        }
    };
    upgrade(Gear::Blade,layout::chart.bladeY,layout::chart.gearHeight,castsSpells(run.character) ? "U ATTUNE FOCUS" : "U TEMPER BLADE");
    upgrade(Gear::Coat,layout::chart.coatY,layout::chart.gearHeight,"I REINFORCE COAT");
    upgrade(Gear::Vitality,layout::chart.fortifyY,layout::chart.fortifyHeight,"V FORTIFY VITALITY");
    const bool replay=selected>0 && run.done(selected);
    if (lantern) {
        button(cv,layout::chart.buttonX,layout::chart.crossY,layout::chart.buttonWidth,carrying ? "DELIVER STONE" : run.warpstoneDelivered ? "BEACON LIT" : "LANTERN LOCKED",
               carrying,carrying);
    } else {
        button(cv,layout::chart.buttonX,layout::chart.crossY,layout::chart.buttonWidth,open ? "CROSS [ENTER]" : replay ? "REPLAY [ENTER]" : run.done(selected) ? "AREA SECURED"
            : keysRequired ? "COURT LOCKED" : "ROUTE CLOSED",open || replay,open || replay);
    }
    const char* chartHint=carrying ? "ENTER DELIVER STONE" : open ? "ENTER CROSS"
        : replay ? "ENTER REPLAY" : "ARROWS SELECT SITE";
    text(cv,{25,492},chartHint,2,cream);
    if (replay && run.warpstoneDelivered)
        text(cv,{380,496},std::string("C / LS  ")+challengeNames[static_cast<std::size_t>(challenge)],1,teal);
    else if (run.salvage>=2 && run.health<run.maxHealth())
        text(cv,{380,496},"R FIELD KIT - 2 SALVAGE",1,teal);
    text(cv,{580,496},"Q/E REGION",1,muted);
    const auto technique=static_cast<std::size_t>(run.technique);
    text(cv,{25,layout::chart.techniqueY},"T / RT STYLE: "+std::string(techniqueNames[technique])+"   /   "
        +techniqueDescriptions[technique],1,teal);
    if (run.boonMask) {
        std::string owned="TIDE BOONS  ";
        bool first=true;
        for (std::size_t i=0;i<boons.size();++i) {
            if (!run.hasBoon(static_cast<Boon>(i))) continue;
            if (!first) owned+=" / ";
            owned+=boons[i].name;
            first=false;
        }
        text(cv,{25,528},owned,1,amber);
    }
    const bool nearby=trail.site>=chapter.first && trail.site<=chapter.mapEnd();
    text(cv,{730,500},nearby ? trail.hunting ? "DRAKE HUNTING" : "DRAKE PATROLLING"
        : run.highTide() ? "SURGES IN EXPOSED RUINS" : "TIDE SHIFTS EVERY 2 WINS",
        1,nearby ? (trail.hunting ? coral : teal) : run.highTide() ? coral : muted);
    text(cv,{730,520},"ESC / START  PAUSE",1,muted);
}

static void defeatRecap(const Canvas& cv, const Battle& battle) {
    const bool timedOut=battle.challenge==Challenge::Timed && battle.player.health>0;
    if (timedOut) {
        center(cv,480,222,"THE TRIAL CLOCK RAN OUT",1,coral);
        center(cv,480,238,"CLOSE THE GAP WHILE ENEMIES RECOVER.",1,muted);
        return;
    }
    if (!battle.lastDamage) return;
    const auto& cause=*battle.lastDamage;
    std::string source;
    const char* tip;
    if (cause.enemy) {
        const auto i=static_cast<std::size_t>(cause.attack);
        constexpr std::array attacks{"STRIKE","LUNGE","COUNTER","DIVE","FIRE BREATH"};
        constexpr std::array tips{"GUARD JUST BEFORE THE SWING LANDS.","DODGE ACROSS THE LUNGE PATH.",
            "WAIT FOR THE FOLLOW-UP SWING BEFORE ATTACKING.","LEAVE THE LANDING RING WHEN IT LOCKS.",
            "STEP OUT OF THE MARKED FIRE LANE."};
        const auto name=battle.node==mirrorWarden && *cause.enemy==EnemyType::Regent
            ? "MIRROR WARDEN" : enemyName(*cause.enemy);
        source=std::string(name)+" / "+attacks[i];
        tip=tips[i];
    } else {
        const auto i=static_cast<std::size_t>(cause.hazard);
        constexpr std::array hazards{"","FLOOD SURGE","CINDERS","CURRENT","MEDUSA'S GAZE","FIRE BREATH"};
        constexpr std::array tips{"","STEP OUTSIDE THE FLOOD RING.","LEAVE THE RING BEFORE THE CINDERS FALL.",
            "STEP OUT OF THE CURRENT BEFORE IT BREAKS.","LEAVE THE MARKED LANE BEFORE THE BEAM FIRES.",
            "STEP OUT OF THE MARKED FIRE LANE."};
        source=hazards[i];
        tip=tips[i];
    }
    center(cv,480,222,"FELLED BY "+source,1,coral);
    center(cv,480,238,tip,1,muted);
}

void View::banner(Screen overlay, const Battle& battle, const Options& options, int menu, bool practice, bool replay) {
    const Canvas cv{renderer,{},options.accessibleColors,options.reduceFlashes};
    cv.rect(0,0,960,540,alpha(ink,171));
    const bool paused=overlay==Screen::Paused;
    const bool won=overlay==Screen::Victory;
    int boonRows=0;
    if (paused) {
        for (std::size_t i=0;i<boons.size();++i) boonRows+=battle.hasBoon(static_cast<Boon>(i));
    }
    const int extra=boonRows*13+(boonRows ? 6 : 0);
    cv.rect(274,147,412,paused ? 322+extra : 247,pane);
    cv.frame(274,147,412,paused ? 322+extra : 247,rule);
    cv.line({293,164},{667,164},moss);
    if (!paused) {
        Fighter pose;
        pose.position={185,379};
        pose.gait=battle.player.gait;
        pose.shieldRaise=won && !castsSpells(battle.character) ? .55f : 0.f;
        if (won && castsSpells(battle.character)) {
            pose.action=Action::Heavy;
            pose.timer=attackProfile(pose.action,battle.character)->impact*.74f;
        }
        figure(cv,pose,playerStyle(battle.character),options.gore,1.24f,false);
    }
    const bool recovered=won && !replay && battle.node==finalNode;
    const auto victory=practice ? "TRAINING COMPLETE" : replay ? "REPLAY CLEARED"
        : recovered ? "WARPSTONE RECOVERED" : "CROSSING SECURED";
    center(cv,480,183,paused ? "EXPEDITION PAUSED" : won ? victory : battle.challenge==Challenge::Timed && battle.player.health>0 ? "TIME EXPIRED" : "LAMP EXTINGUISHED",3,won ? teal : cream);
    if (!paused && !won) defeatRecap(cv,battle);
    else center(cv,480,222,paused ? (practice ? "TRAINING YARD" : sites[battle.node].name)
        : recovered ? "TAKE THE WARPSTONE TO LANTERN"
        : !replay ? (practice ? "YOUR EXPEDITION IS READY" : sites[battle.node].reward)
        : "THE CHART CHECKPOINT IS INTACT",1,muted);
    if (won && battle.courtKey)
        center(cv,480,238,std::string(battle.courtKey->name)+" RECOVERED",1,courtKeyColors[sites[battle.node].region]);
    button(cv,layout::result.x,layout::result.firstY,layout::result.width,paused ? "RESUME" : recovered ? "RETURN TO THE COAST"
        : won ? "CONTINUE" : "RETRY SITE",menu==0);
    if (!won) button(cv,layout::result.x,layout::result.secondY,layout::result.width,practice ? "RETURN TO TITLE" : "RETURN TO CHART",menu==1);
    if (paused) button(cv,layout::result.x,layout::result.thirdY,layout::result.width,"OPTIONS",menu==2);
    if (won) {
        const std::string summary=std::to_string(static_cast<int>(std::ceil(battle.time)))+"S   /   PARRIES "
            +std::to_string(battle.parries)+"   /   DAMAGE TAKEN "
            +std::to_string(static_cast<int>(std::ceil(battle.damageTaken)));
        center(cv,480,311,summary,1,teal);
        center(cv,480,335,"BEST CHAIN  "+std::to_string(battle.bestChain),1,amber);
    }
    if (paused) {
        center(cv,480,398,controlName(options,Binding::Light)+" LIGHT   "+controlName(options,Binding::Heavy)
            +" HEAVY   "+controlName(options,Binding::Guard)+" GUARD",1,cream);
        center(cv,480,414,controlName(options,Binding::Dodge)+" DODGE   "+controlName(options,Binding::Flare)+" FLARE",1,cream);
        const char* moves= battle.character==Character::Wizard ? "FROST BOLT   /   LIGHTNING LANCE"
            : battle.character==Character::Sorceress ? "FLAME FAN   /   FIRE RING" : "FORWARD + HEAVY TO LUNGE";
        center(cv,480,430,moves,1,teal);
        int y=450;
        for (std::size_t i=0;i<boons.size();++i) {
            if (!battle.hasBoon(static_cast<Boon>(i))) continue;
            const auto& boon=boons[i];
            center(cv,480,y,std::string(boon.name)+" / "+boon.effect,1,amber);
            y+=13;
        }
    }
    center(cv,480,paused ? 450+extra : 367,"ENTER SELECT  /  ARROWS MOVE",1,muted);
}

void View::settings(const Options& options, int menu) {
    const Canvas cv{renderer};
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    cv.rect(0,0,width,height,alpha(ink,125));
    cv.rect(208,57,544,460,pane);
    cv.frame(208,57,544,460,rule);
    text(cv,{235,92},"OPTIONS",4,cream);
    text(cv,{235,132},"UP / DOWN SELECT   LEFT / RIGHT ADJUST",1,muted);
    constexpr std::array labels{"MUSIC VOLUME","EFFECTS VOLUME","WARNING VOLUME","FULLSCREEN","CAMERA SHAKE","GORE",
        "DIFFICULTY","INTEGER SCALING","VSYNC","HAZARD COLORS","REDUCE FLASHES","PIXEL ART","HUD TEXT SIZE","CRT FILTER","REMAP CONTROLS","BACK"};
    const std::array<std::string,static_cast<int>(Setting::Count)> values{std::to_string(options.music*10)+"%",
        std::to_string(options.effects*10)+"%",std::to_string(options.warnings*10)+"%",options.fullscreen ? "ON" : "OFF",
        options.shake ? "ON" : "OFF",options.gore ? "ON" : "OFF",difficultyNames[static_cast<std::size_t>(options.difficulty)],
        options.integerScale ? "ON" : "OFF",options.vsync ? "ON" : "OFF",
        options.accessibleColors ? "HIGH CONTRAST" : "STANDARD",options.reduceFlashes ? "ON" : "OFF",options.pixelArt ? "ON" : "OFF",
        options.hudText==HudText::Large ? "LARGE" : "NORMAL",options.crt ? (options.pixelArt ? "ON" : "ON / NEEDS PIXEL ART") : "OFF","",""};
    for (int i=0;i<static_cast<int>(Setting::Count);i++) {
        const float y=layout::settings.rowY+i*layout::settings.rowPitch;
        const bool active=i==menu;
        cv.rect(235,y,490,layout::settings.rowHeight,active ? Color{27,61,62,255} : pane);
        cv.frame(235,y,490,layout::settings.rowHeight,active ? teal : rule);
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

void View::bindings(const Options& options, int menu, bool awaitingBinding) {
    const Canvas cv{renderer};
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    cv.rect(0,0,width,height,alpha(ink,125));
    cv.rect(208,57,544,460,pane);
    cv.frame(208,57,544,460,rule);
    text(cv,{235,87},"CONTROLS",4,cream);
    text(cv,{474,126},"KEYBOARD",1,muted);
    text(cv,{624,126},"CONTROLLER",1,muted);
    for (int i=0;i<static_cast<int>(bindingCount)+2;++i) {
        const float y=layout::bindings.rowY+i*layout::bindings.rowPitch;
        const bool active=i==menu;
        cv.rect(235,y,490,layout::bindings.rowHeight,active ? Color{27,61,62,255} : pane);
        cv.frame(235,y,490,layout::bindings.rowHeight,active ? teal : rule);
        const bool binding=i<static_cast<int>(bindingCount);
        text(cv,{249,y+4},binding ? bindingNames[i] : i==static_cast<int>(bindingCount) ? "RESTORE DEFAULTS" : "BACK",
             2,active ? teal : cream);
        if (!binding) continue;
        text(cv,{474,y+7},keyName(options,static_cast<Binding>(i)),1,cream);
        text(cv,{624,y+7},i<static_cast<int>(padBindingCount) ? padName(options,static_cast<Binding>(i)) : "STICK / D-PAD",1,cream);
    }
    text(cv,{235,490},awaitingBinding ? "PRESS A NEW KEY OR BUTTON   /   ESC OR START CANCEL"
        : "ENTER / A CHANGE   /   ARROW KEYS ALWAYS MOVE",1,awaitingBinding ? amber : muted);
}

void View::boonChoice(const Expedition& expedition, int menu) {
    const auto region=expedition.pendingBoonRegion();
    if (region<0) return;
    const Canvas cv{renderer};
    const int theme=sites[regions[region].last].theme;
    SDL_RenderCopy(renderer,backdrops[theme],nullptr,nullptr);
    scenery(cv,theme);
    cv.rect(206,90,548,358,pane);
    cv.frame(206,90,548,358,rule);
    center(cv,480,120,"CHOOSE A TIDE BOON",3,cream);
    center(cv,480,153,regions[region].name,1,teal);
    const auto offers=expedition.boonOffers();
    for (int i=0;i<boonOfferCount;++i) {
        const auto& boon=boons[static_cast<std::size_t>(offers[i])];
        const float y=layout::boonChoice.y+i*layout::boonChoice.pitch;
        const bool active=i==menu;
        cv.rect(layout::boonChoice.x,y,layout::boonChoice.width,layout::boonChoice.height,active ? alpha(teal,39) : pane);
        cv.frame(layout::boonChoice.x,y,layout::boonChoice.width,layout::boonChoice.height,active ? teal : rule);
        text(cv,{layout::boonChoice.x+20,y+12},boon.name,2,active ? teal : cream);
        text(cv,{layout::boonChoice.x+20,y+37},boon.effect,1,muted);
    }
    center(cv,480,427,"UP / DOWN SELECT   ENTER / A CLAIM",1,muted);
}

void View::chapter(int region) {
    const Canvas cv{renderer};
    const int theme=sites[regions[region].first].theme;
    SDL_RenderCopy(renderer,backdrops[theme],nullptr,nullptr);
    scenery(cv,theme);
    cv.rect(35,119,650,291,alpha(ink,232));
    cv.frame(35,119,650,291,rule);
    text(cv,{59,142},"CHAPTER "+std::to_string(region+1),2,teal);
    text(cv,{58,172},regions[region].name,4,cream);
    paragraph(cv,{61,227},regions[region].arrival,46,cream);
    button(cv,61,332,260,"OPEN CHART [ENTER]",true);
}

static void expeditionStats(const Canvas& cv, const ExpeditionStats& stats, float x, float y, float pitch) {
    const auto seconds=stats.playTicks/simulationHz;
    const auto twoDigits=[](std::uint64_t value) { return (value<10 ? "0" : "")+std::to_string(value); };
    const auto elapsed=std::to_string(seconds/3600)+":"+twoDigits(seconds/60%60)+":"+twoDigits(seconds%60);
    const std::array values{std::to_string(stats.defeats),std::to_string(stats.parries),std::to_string(stats.ripostes),
        std::to_string(stats.executions),std::to_string(stats.flaresUsed),elapsed};
    constexpr std::array names{"DEFEATS","PARRIES","RIPOSTES","EXECUTIONS","FLARES USED","PLAY TIME"};
    for (std::size_t i=0;i<names.size();++i) {
        const float left=x+i%3*pitch;
        const float top=y+i/3*33;
        text(cv,{left,top},names[i],1,muted);
        text(cv,{left,top+11},values[i],values[i].size()>10 ? 1 : 2,cream);
    }
}

void View::chartPause(const Expedition& expedition, int menu) {
    const Canvas cv{renderer};
    cv.rect(0,0,width,height,alpha(ink,171));
    cv.rect(219,109,522,312,pane);
    cv.frame(219,109,522,312,rule);
    center(cv,480,131,"EXPEDITION PAUSED",3,cream);
    expeditionStats(cv,expedition.stats,246,174,157);
    button(cv,layout::result.x,layout::result.firstY,layout::result.width,"RESUME CHART",menu==0);
    button(cv,layout::result.x,layout::result.secondY,layout::result.width,"RETURN TO TITLE",menu==1);
    button(cv,layout::result.x,layout::result.thirdY,layout::result.width,"OPTIONS",menu==2);
    center(cv,480,397,"ENTER SELECT  /  ARROWS MOVE",1,muted);
}

void View::ending(const Expedition& expedition) {
    const Canvas cv{renderer};
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    lighthouse(cv,721,369,1.24f,true);
    cv.rect(35,119,520,352,alpha(ink,221));
    cv.frame(35,119,520,352,rule);
    text(cv,{58,153},"THE CURSE BREAKS",4,cream);
    paragraph(cv,{61,219},"The warpstone rekindles the beacon. By dawn, the statues on the quay stir and the first boats find their way home.",35,cream);
    text(cv,{61,304},"CROSSINGS SECURED  "+std::to_string(expedition.crossings)+" / "+std::to_string(nodeCount-1),1,teal);
    expeditionStats(cv,expedition.stats,61,329,158);
    button(cv,layout::ending.titleX,layout::ending.y,layout::ending.titleWidth,"TITLE [ENTER]",true);
    button(cv,layout::ending.chartX,layout::ending.y,layout::ending.chartWidth,"EXPLORE CHART [E]",false);
}

} // namespace tideward
