#include "view_scene.hpp"
#include "input_bindings.hpp"

namespace tideward {
using namespace drawing;

namespace {

constexpr float mapEdge=2*artChartWidth;
constexpr Vec footing{0,14};    // from a site's point to the ground its landmark stands on

// What each site shows of its scene. Several share a place, and each looks a different way.
constexpr std::array<Vec,nodeCount+1> views{{
    {120,165}, {330,145}, {620,125}, {735,125}, {230,165}, {760,150}, {505,130}, {440,175}, {270,180},
    {165,165}, {640,150}, {740,165}, {150,160}, {480,145}, {610,150}, {760,160}, {430,180}, {312,180},
    {590,120}, {110,165}, {800,175}, {260,165}, {480,170}, {700,190}, {470,195}, {140,190}, {640,190},
    {490,190}, {100,170}, {860,170}, {470,130}, {220,130}, {770,110}, {620,185}, {330,120}, {720,140}, {690,175},
    {800,140},
}};

enum class Road { Closed, Walked, Open };

// Roads are strings of beads. The ones that lead somewhere new keep moving.
void road(const Canvas& cv, Vec from, Vec to, Road state, Color hue, float time) {
    const Vec d=to-from;
    const float distance=length(d), pitch=state==Road::Closed ? 12.f : 10.f;
    const float march=state==Road::Open ? std::fmod(time*18,pitch) : 0;
    for (float s=30+march;s<distance-28;s+=pitch) {
        const Vec p=cv.snap(from+d*(s/distance)+footing);
        if (state==Road::Closed) {
            cv.rect(p.x,p.y+2,2,2,alpha(outline,130));
            cv.rect(p.x,p.y,2,2,alpha(cream,96));
            continue;
        }
        cv.rect(p.x-4,p.y-2,8,8,alpha(outline,150));
        cv.rect(p.x-2,p.y-2,4,4,hue);
        cv.rect(p.x-2,p.y-2,2,2,blend(hue,cream,.6f));
    }
}

// A banner says how a site stands: square and planted when it is held, a pennant when it is next.
void banneret(const Canvas& cv, Vec foot, Color hue, bool held, float time) {
    foot=cv.snap(foot);
    const float wave=std::sin(time*5+foot.x)>0 ? 2.f : 0.f;
    cv.rect(foot.x-2,foot.y-28,6,30,alpha(outline,220));
    cv.rect(foot.x,foot.y-26,2,28,{212,204,178,255});
    const int columns=held ? 7 : 8;
    for (int i=0;i<columns;++i) {
        const float top=foot.y-26+(i>3 ? wave : 0)+(held ? 0.f : i/2*2.f), h=held ? 12.f : 14.f-i/2*4.f;
        if (h<=0) continue;
        cv.rect(foot.x+2+i*2.f,top-2,2,h+4,alpha(outline,220));
        cv.rect(foot.x+2+i*2.f,top,2,h,i%4==3 ? blend(hue,ink,.25f) : hue);
        cv.rect(foot.x+2+i*2.f,top,2,2,blend(hue,cream,.5f));
    }
    if (!held) return;
    for (const Vec tick : {Vec{6,6},Vec{8,8},Vec{10,6},Vec{12,4}}) cv.rect(foot.x+tick.x,foot.y-28+tick.y+wave*.5f,2,2,outline);
}

void brackets(const Canvas& cv, Vec at, float w, float h, Color hue) {
    for (float sx : {-1.f,1.f}) for (float sy : {-1.f,1.f}) {
        const Vec p=cv.snap(at+Vec{sx*w,sy*h});
        for (const auto& [grow,tint] : {std::pair<float,Color>{2,alpha(outline,230)},{0,hue}}) {
            const float x=sx<0 ? p.x-grow : p.x-10-grow, y=sy<0 ? p.y-grow : p.y-2-grow;
            cv.rect(x,y,12+grow*2,2+grow*2,tint);
            const float side=sx<0 ? p.x-grow : p.x-grow, drop=sy<0 ? p.y-grow : p.y-10-grow;
            cv.rect(side,drop,2+grow*2,12+grow*2,tint);
        }
    }
}

// The Drake seen from below, wings up and wings down.
void drakeMark(const Canvas& cv, Vec at, Color hue, float time) {
    constexpr std::array<std::array<std::string_view,9>,2> frames{{
        {"#.............#","##...........##","#H#.........#h#","#HH#..#.#..#hh#",".#HH##H#h##hh#.","..#HHHHHhhhh#..","...##HHHhh##...",".....#Hh#......","......##......."},
        {"......#.#......",".....#H#h#.....","...##HHHhh##...","..#HHHHHhhhh#..",".#HH##Hh#.#hh#.","#HH#..##...#hh#","#H#.........#h#","##...........##","#.............#"}
    }};
    const auto& frame=frames[std::sin(time*8)>0 ? 0 : 1];
    const Vec corner=cv.snap(at+Vec{-15,-9});
    cv.disk(at+Vec{4,40},13,4,alpha(outline,90));
    for (std::size_t y=0;y<frame.size();++y) for (std::size_t x=0;x<frame[y].size();++x) {
        const char mark=frame[y][x];
        if (mark=='.') continue;
        cv.rect(corner.x+x*2.f,corner.y+y*2.f,2,2,mark=='#' ? outline : mark=='H' ? blend(hue,cream,.22f) : blend(hue,ink,.18f));
    }
}

// Cloud shadows cross the country, light catches on the water and the great peak smokes.
void mapLife(const Canvas& cv, const std::vector<Vec>& water, int region, float time) {
    for (std::size_t i=0;i<water.size();++i) {
        const float beat=std::fmod(time*.55f+random(static_cast<int>(i),region+90),1.f);
        if (beat>.30f) continue;
        const Vec p=cv.snap(water[i]);
        const Color light=region==1 ? fireCore : region==2 ? currentBlue : cream;
        const float w=beat>.08f && beat<.22f ? 6.f : 2.f;
        cv.rect(p.x-w*.5f+1,p.y,w,2,alpha(light,static_cast<Uint8>(region==1 ? 150 : 120)));
    }
    if (region==1) for (int i=0;i<8;++i) {
        const float life=std::fmod(time*.10f+i/8.f,1.f), r=5+life*17;
        const Vec p=Vec{495,132}+Vec{life*46+4*std::sin(time*.7f+i),-life*72};
        cv.disk(p,r,r*.78f,alpha({44,26,34,255},static_cast<Uint8>(130*(1-life)*std::min(1.f,life*7))));
        cv.disk(p+Vec{-r*.3f,-r*.2f},r*.5f,r*.38f,alpha({120,78,70,255},static_cast<Uint8>(90*(1-life)*(1-life))));
    }
    if (region==2) return;
    for (int i=0;i<3;++i) {
        const float x=std::fmod(time*7+i*330+80,1000.f)-150, y=150+i*118.f;
        for (int k=0;k<4;++k)
            cv.disk({x+k*30-30.f,y+(k%2)*9.f},34-std::abs(k-1.5f)*8,15-std::abs(k-1.5f)*3,alpha(outline,26));
    }
}

} // namespace

SDL_Texture* View::chartSheet(int region) {
    auto& sheet=charts[static_cast<std::size_t>(region)];
    if (sheet.map) return sheet.map;
    auto pixels=paintMap(region);
    // Water is marked in the picture itself, which leaves places for light to catch.
    for (int i=0;i<900 && sheet.water.size()<46;++i) {
        const int x=static_cast<int>(random(i,region*3+1)*(artChartWidth-20))+10, y=static_cast<int>(random(i,region*3+2)*180)+55;
        if (pixels[static_cast<std::size_t>(y*artChartWidth+x)].a!=255) sheet.water.push_back({x*2.f,y*2.f});
    }
    sheet.map=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,artChartWidth,height/2);
    if (!sheet.map) return nullptr;
    SDL_SetTextureBlendMode(sheet.map,SDL_BLENDMODE_NONE);
    SDL_SetTextureScaleMode(sheet.map,SDL_ScaleModeNearest);
    SDL_UpdateTexture(sheet.map,nullptr,pixels.data(),artChartWidth*static_cast<int>(sizeof(Color)));
    return sheet.map;
}

void View::chart(const Expedition& run, int selected, float time, Challenge challenge, bool told) {
    const int region=sites[selected].region;
    const auto& chapter=regions[region];
    const auto trail=run.drake();
    const bool carrying=run.carryingWarpstone();
    const Color hue=courtKeyColors[static_cast<std::size_t>(region)];
    const Canvas cv{renderer};

    auto* stage=beginStage();
    if (auto* map=chartSheet(region)) {
        const SDL_FRect sheet{0,0,mapEdge,height};
        SDL_RenderCopyF(renderer,map,nullptr,&sheet);
    }
    mapLife(cv,charts[static_cast<std::size_t>(region)].water,region,time);

    for (const auto& pair : routes) {
        if (sites[pair[0]].region!=region || sites[pair[1]].region!=region) continue;
        const bool active=run.done(pair[0]) && (run.reachable(pair[1]) || run.done(pair[1]));
        const Road state=!active ? Road::Closed : run.done(pair[1]) ? Road::Walked : Road::Open;
        road(cv,sites[pair[0]].chart,sites[pair[1]].chart,state,state==Road::Open ? amber : teal,time);
    }
    if (region==sites[lanternNode].region)
        road(cv,sites[floodgate].chart,sites[lanternNode].chart,carrying ? Road::Open : run.warpstoneDelivered ? Road::Walked : Road::Closed,
             carrying ? warpstoneColor : teal,time);

    // Places further down the chart overlap the ones behind them.
    std::vector<int> order;
    for (int offset=0;offset<chapter.mapSiteCount();++offset) order.push_back(chapter.mapSite(offset));
    std::sort(order.begin(),order.end(),[](int a,int b) { return sites[a].chart.y<sites[b].chart.y; });
    // What a place still holds is marked beside its name: a relic, a court key or a guardian.
    const auto mark=[&](int i) -> const Icon* {
        if (run.done(i)) return nullptr;
        const auto kind=sites[i].kind;
        return kind==Kind::Relay ? &relicIcon : kind==Kind::Cache ? &keyMark : kind==Kind::Boss ? &skullIcon : nullptr;
    };
    // Two names on one line move apart until they no longer read as one.
    std::vector<SDL_FRect> names;
    for (const int i : order) {
        const float w=textWidth(sites[i].name,2)+(mark(i) ? 21.f : 0.f);
        names.push_back({std::round(std::clamp(sites[i].chart.x-w/2,10.f,mapEdge-10-w)),sites[i].chart.y+30,w,14});
    }
    for (std::size_t n=0;n<order.size();++n) for (const int beside : order) {
        // A name stays clear of the landmark and the flag of the place next to it.
        auto& name=names[n];
        const Vec place=sites[beside].chart;
        const bool before=name.x+name.w*.5f<place.x;
        const float over=before ? name.x+name.w+30-place.x : place.x+42-name.x;
        if (beside==order[n] || over<=0 || name.y>place.y+20 || name.y+name.h<place.y-24) continue;
        name.x=std::clamp(name.x+(before ? -over : over),10.f,mapEdge-10-name.w);
    }
    for (auto& one : names) for (auto& other : names) {
        const float lacking=20-(other.x-one.x-one.w);
        if (std::abs(one.y-other.y)>=18 || other.x<=one.x || lacking<=0) continue;
        const float left=std::min(std::round(lacking/2),one.x-10);
        one.x-=left;
        other.x=std::min(other.x+lacking-left,mapEdge-10-other.w);
    }
    for (std::size_t n=0;n<order.size();++n) {
        const int i=order[n];
        const auto& site=sites[i];
        const Vec point=site.chart;
        const bool lantern=site.kind==Kind::Lantern;
        const bool cleared=lantern ? run.warpstoneDelivered : run.done(i);
        const bool available=lantern ? carrying : run.reachable(i);
        const Color status=available ? (lantern ? warpstoneColor : amber) : teal;
        if (available && !cleared) for (int k=0;k<2;++k) {
            const float beat=std::fmod(time*.7f+k*.5f+i*.13f,1.f);
            cv.ring(point+footing,22+beat*20,9+beat*9,2,alpha(status,static_cast<Uint8>(230*(1-beat))));
        }
        landmark(cv,i,point,cleared || available,cleared || available,time);
        if (cleared || available) banneret(cv,point+Vec{14,-10},status,cleared,time);
        if (i==selected) brackets(cv,point+Vec{0,1},27+(std::sin(time*5)>0 ? 2.f : 0.f),25+(std::sin(time*5)>0 ? 2.f : 0.f),cream);
        const float x=names[n].x, y=names[n].y, w=names[n].w;
        const auto* held=mark(i);
        cv.rect(x-6,y-4,w+12,20,alpha(outline,i==selected ? 225 : held ? 160 : 120));
        if (held) {
            const Color tint=held==&relicIcon ? amber : held==&keyMark ? hue : coral;
            icon(cv,{x,y-1},*held,2,available || i==selected ? tint : blend(tint,Color{64,78,84,255},.38f));
        }
        if (i==selected) cv.rect(x-6,y+16,w+12,2,available || cleared ? status : muted);
        label(cv,{x+(held ? 21.f : 0.f),y},site.name,2,i==selected ? cream : available ? Color{255,214,150,255} : cleared ? Color{196,238,218,255} : Color{150,160,164,255});
    }

    if (trail.site!=drakeMarkerSite || time<lastChartDraw) {
        const bool sameRegion=drakeMarkerSite>=0 && trail.site>=0 && time>=lastChartDraw
            && sites[drakeMarkerSite].region==sites[trail.site].region;
        drakeMarkerFrom=sameRegion ? sites[drakeMarkerSite].chart : trail.site>=0 ? sites[trail.site].chart : Vec{};
        drakeMarkerSince=time;
        drakeMarkerSite=trail.site;
    }
    lastChartDraw=time;
    const bool nearby=trail.site>=chapter.first && trail.site<=chapter.mapEnd();
    if (nearby) {
        const float glide=ease((time-drakeMarkerSince)/.72f);
        const Vec p=interpolate(drakeMarkerFrom,sites[trail.site].chart,glide)+Vec{54,-12+std::sin(time*3)*3};
        drakeMark(cv,p,trail.hunting ? coral : teal,time);
    }
    scrim(cv,0,92,200);
    scrim(cv,height,-84,200);
    endStage(stage);

    label(cv,{24,14},chapter.name,3,cream);
    label(cv,{25,46},carrying ? "TAKE THE WARPSTONE TO LANTERN ON THE COAST" : chapter.objective,2,carrying ? warpstoneColor : blend(muted,cream,.5f));
    const char* tide=run.highTide() ? "HIGH TIDE" : "LOW TIDE";
    label(cv,{696-textWidth(tide,2),16},tide,2,run.highTide() ? coral : teal);
    const auto secured="SECURED "+std::to_string(run.crossings)+" / "+std::to_string(nodeCount-1);
    label(cv,{696-textWidth(secured,1),36},secured,1,cream);

    for (int i=0;i<regionCount;i++) {
        const float x=layout::chart.tabX+layout::chart.tabWidth*i, w=layout::chart.tabWidth-6.f;
        const bool available=i<=run.activeRegion(), here=i==region;
        const Color own=courtKeyColors[static_cast<std::size_t>(i)];
        const float y=layout::chart.tabY;
        plate(cv,x,y,w,layout::chart.tabHeight,here ? blend(pane,own,.24f) : alpha(pane,226),here ? own : available ? blend(rule,own,.25f) : rule);
        if (here) cv.rect(x+4,y+3,w-8,9,alpha(own,34));
        center(cv,x+w/2+(available ? 0 : 8),y+11,regions[i].tab,1,here ? cream : available ? cream : Color{112,130,134,255});
        if (!available) icon(cv,{x+w/2-textWidth(regions[i].tab,1)/2-8,y+10},lockIcon,1,{112,130,134,255});
    }

    // The panel: what is known about the chosen place, then the state of the expedition.
    const float left=layout::chart.buttonX, right=left+layout::chart.buttonWidth;
    cv.rect(mapEdge,0,width-mapEdge,height,{14,28,33,255});
    for (int i=0;i<4;++i) cv.rect(mapEdge,0,width-mapEdge,64-i*16.f,alpha(hue,9));
    cv.rect(mapEdge,0,2,height,outline);
    cv.rect(mapEdge+2,0,2,height,blend(rule,hue,.45f));
    text(cv,{left,14},chapter.tokens,2,cream);
    const int tokens=run.tokens(region);
    for (int i=0;i<3;i++) {
        const Vec p{right-38+i*16.f,21};
        cv.diamond(p,8,i<tokens ? blend(amber,ink,.35f) : rule);
        cv.diamond(p,6,i<tokens ? amber : Color{18,34,40,255});
        if (i<tokens) cv.diamond(p+Vec{-1,-2},2,cream);
    }
    text(cv,{left,38},"COURT KEYS",1,muted);
    for (int i=0;i<regionCount;++i)
        keyIcon(cv,{right-79+i*24.f,41},.95f,run.done(courtKeys[static_cast<std::size_t>(i)].site) ? courtKeyColors[static_cast<std::size_t>(i)] : Color{50,70,76,255});

    const auto& site=sites[selected];
    const bool lantern=site.kind==Kind::Lantern;
    const bool open=run.reachable(selected), done=lantern ? run.warpstoneDelivered : run.done(selected);
    const bool hunted=trail.hunting && trail.site==selected;
    const bool keysRequired=selected==finalNode && !run.done(selected) && run.regionalBossesDefeated() && !open;
    const bool shut=!open && !done && !(lantern && carrying);
    const Color status=lantern && carrying ? warpstoneColor : hunted ? coral : open ? amber : done ? teal : muted;
    const SDL_Rect picture{static_cast<int>(left),58,layout::chart.buttonWidth,88};
    plate(cv,left-4,54,layout::chart.buttonWidth+8.f,96,outline,blend(rule,status,.55f));
    scenery->postcard(cv,lantern ? titleTheme : site.theme,picture,views[static_cast<std::size_t>(selected)],time);
    if (shut) {
        cv.rect(left,58,layout::chart.buttonWidth,88,alpha(ink,134));
        icon(cv,{right-24,64},lockIcon,2,muted);
    }
    cv.rect(left,128,layout::chart.buttonWidth,18,alpha(ink,214));
    cv.diamond({left+9,137},4,status);
    text(cv,{left+19,134},lantern ? (carrying ? "WARPSTONE IN HAND" : run.warpstoneDelivered ? "BEACON LIT" : "WARPSTONE REQUIRED")
        : hunted ? "DRAKE INTERCEPTION" : run.done(selected) ? "SECURED" : open ? "CROSSING OPEN"
        : keysRequired ? "FOUR KEYS REQUIRED" : "ROUTE CLOSED",1,status);

    text(cv,{left,158},site.name,2,cream);
    paragraph(cv,{left,178},lantern && run.warpstoneDelivered ? "The beacon guides the first boats home."
        : lantern && carrying ? "Place the warpstone in the tower to light the beacon."
        : selected==finalNode && (open || run.done(selected))
        ? "Evade her gaze beam. Her attacks overlap as she grows weaker." : site.description,17,muted,2,9);
    if (selected==finalNode) {
        for (int i=0;i<regionCount;++i) {
            const auto& key=courtKeys[static_cast<std::size_t>(i)];
            const float x=737.f+i%2*104, y=251.f+i/2*16;
            const auto color=run.done(key.site) ? courtKeyColors[static_cast<std::size_t>(i)] : muted;
            keyIcon(cv,{x,y+3},.65f,color);
            text(cv,{x+11,y},key.name,1,color);
        }
    } else if (const auto* key=courtKeyAt(selected)) {
        const auto color=run.done(selected) ? teal : hue;
        keyIcon(cv,{739,255},.9f,color);
        text(cv,{756,252},std::string(key->name)+(run.done(selected) ? " FOUND" : " HERE"),1,color);
    }
    if (hunted) text(cv,{left,268},"DRAKE BOUNTY +3 SALVAGE",1,coral);
    else if (site.modifier!=SiteModifier::None) {
        constexpr std::array modifiers{"","LOW VISIBILITY","SWIFT PATROL","DRIFTING CURRENT"};
        text(cv,{left,268},modifiers[static_cast<std::size_t>(site.modifier)],1,teal);
    }
    paragraph(cv,{left,281},lantern && run.warpstoneDelivered ? "QUEST COMPLETE" : site.reward,34,amber,1);

    cv.rect(left,295,layout::chart.buttonWidth,2,rule);
    const float health=static_cast<float>(run.health)/run.maxHealth();
    icon(cv,{left,303},heartIcon,2,health<.3f ? coral : teal);
    bar(cv,{left+24,306},186,health,health<.3f ? coral : teal,12);
    const float edge=left+24+186*std::clamp(health,0.f,1.f);
    gaugeText(cv,{left+29,309},std::to_string(run.health)+" / "+std::to_string(run.maxHealth()),1,edge);
    if (run.vitalityRank>0) {
        const auto foes="+"+std::to_string(run.vitalityRank*fortifyWaveSize)+" FOES PER BATTLE";
        text(cv,{right-textWidth(foes,1),322},foes,1,coral);
    }
    const auto stock=[&](float x,const Icon& bits,int count,const char* name) {
        icon(cv,{x,332},bits,2,amber);
        const auto value=std::to_string(count);
        text(cv,{x+22,334},value,2,cream);
        text(cv,{x+29+textWidth(value,2),340},name,1,muted);
    };
    stock(left,coinIcon,run.salvage,"SALVAGE");
    stock(left+122,flameIcon,run.flares,"FLARES");
    const auto upgrade=[&](Gear item,float y,float h,char key,const char* name) {
        const int rank=run.rank(item);
        const bool maxed=rank==maxUpgradeRank;
        const bool enabled=!maxed && run.salvage>=run.price(item);
        plate(cv,left,y,layout::chart.buttonWidth,h,enabled ? Color{24,58,61,255} : Color{16,32,38,255},enabled ? blend(teal,ink,.30f) : rule);
        cv.rect(left+5,y+4,13,13,outline);
        cv.rect(left+6,y+5,11,10,enabled ? Color{74,128,124,255} : Color{44,62,68,255});
        text(cv,{left+9,y+7},std::string_view(&key,1),1,cream);
        text(cv,{left+24,y+7},name,1,enabled ? cream : muted);
        for (int i=0;i<maxUpgradeRank;++i) {
            cv.diamond({left+133+i*12.f,y+10},5,i<rank ? blend(teal,ink,.3f) : rule);
            cv.diamond({left+133+i*12.f,y+10},3,i<rank ? teal : Color{16,32,38,255});
        }
        const auto cost=maxed ? std::string("MAX") : std::to_string(run.price(item));
        const Color price=maxed ? teal : enabled ? amber : muted;
        text(cv,{right-(maxed ? 8.f : 20.f)-textWidth(cost,1),y+7},cost,1,price);
        if (!maxed) icon(cv,{right-16,y+6},coinIcon,1,price);
        if (item==Gear::Vitality)
            text(cv,{left+24,y+18},maxed ? std::to_string(rank*fortifyWaveSize)+" EXTRA FOES PER BATTLE"
                : "+"+std::to_string(vitalityPerRank)+" VITALITY / +2 FOES",1,coral);
    };
    upgrade(Gear::Blade,layout::chart.bladeY,layout::chart.gearHeight,'U',castsSpells(run.character) ? "ATTUNE FOCUS" : "TEMPER BLADE");
    upgrade(Gear::Coat,layout::chart.coatY,layout::chart.gearHeight,'I',"REINFORCE COAT");
    upgrade(Gear::Vitality,layout::chart.fortifyY,layout::chart.fortifyHeight,'V',"FORTIFY VITALITY");
    const bool replay=selected>0 && run.done(selected);
    if (lantern) {
        button(cv,left,layout::chart.crossY,layout::chart.buttonWidth,carrying ? "DELIVER STONE" : run.warpstoneDelivered ? "BEACON LIT" : "LANTERN LOCKED",
               carrying,carrying);
    } else {
        button(cv,left,layout::chart.crossY,layout::chart.buttonWidth,open ? "CROSS [ENTER]" : replay ? "REPLAY [ENTER]" : run.done(selected) ? "AREA SECURED"
            : keysRequired ? "COURT LOCKED" : "ROUTE CLOSED",open || replay,open || replay);
    }
    const char* news=nearby ? trail.hunting ? "DRAKE HUNTING" : "DRAKE PATROLLING" : run.highTide() ? "SURGES IN EXPOSED RUINS" : "TIDE SHIFTS EVERY 2 WINS";
    center(cv,(left+right)/2,501,news,1,nearby ? (trail.hunting ? coral : teal) : run.highTide() ? coral : muted);
    keycap(cv,(left+right)/2-56,514,"ESC / START","PAUSE");

    const char* chartHint=carrying ? "ENTER DELIVER STONE" : open ? "ENTER CROSS"
        : replay ? "ENTER REPLAY" : "ARROWS SELECT SITE";
    label(cv,{25,layout::chart.hintY+5.f},chartHint,2,cream);
    // A message takes the place of the hint in the middle.
    constexpr float hint=layout::chart.hintX, line=layout::chart.hintY;
    if (!told && replay && run.warpstoneDelivered) keycap(cv,hint,line,"C / LS",challengeNames[static_cast<std::size_t>(challenge)]);
    else if (!told && run.salvage>=2 && run.health<run.maxHealth()) keycap(cv,hint,line,"R","FIELD KIT - 2 SALVAGE");
    keycap(cv,596,line,"Q / E","REGION");
    const auto technique=static_cast<std::size_t>(run.technique);
    keycap(cv,25,layout::chart.techniqueY-4,"T / RT","STYLE: "+std::string(techniqueNames[technique])+"   /   "+techniqueDescriptions[technique]);
    if (!run.boonMask) return;
    label(cv,{25,527},"TIDE BOONS",1,cream);
    float at=96;
    for (std::size_t i=0;i<boons.size();++i) {
        if (!run.hasBoon(static_cast<Boon>(i))) continue;
        icon(cv,{at,526},boonIcons[i],1,amber);
        label(cv,{at+12,527},boons[i].name,1,amber);
        at+=28+textWidth(boons[i].name,1);
    }
}

} // namespace tideward
