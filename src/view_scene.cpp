#include "view_scene.hpp"

namespace tideward::drawing {

Scenery::~Scenery() {
    for (auto& place : places) for (auto& painting : place.layers) if (painting.texture) SDL_DestroyTexture(painting.texture);
    if (lit.texture) SDL_DestroyTexture(lit.texture);
}

bool Scenery::prepare(int theme) {
    auto& place=places[static_cast<std::size_t>(theme)];
    if (place.painted==sceneLayers) return true;
    const auto which=place.painted++;
    auto pixels=paintScene(theme,static_cast<SceneLayer>(which));
    // Not every place has something in every layer.
    if (pixels.empty()) return place.painted==sceneLayers;
    auto* texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,layerWidth,layerHeight);
    if (!texture) return false;
    static_assert(sizeof(Color)==4);
    SDL_UpdateTexture(texture,nullptr,pixels.data(),layerWidth*static_cast<int>(sizeof(Color)));
    SDL_SetTextureScaleMode(texture,SDL_ScaleModeNearest);
    SDL_SetTextureBlendMode(texture,which==static_cast<int>(SceneLayer::Sky) ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    int left=layerWidth, top=layerHeight, right=0, bottom=0;
    for (int y=0;y<layerHeight;++y) for (int x=0;x<layerWidth;++x) {
        if (pixels[static_cast<std::size_t>(y*layerWidth+x)].a==0) continue;
        left=std::min(left,x); right=std::max(right,x+1);
        top=std::min(top,y); bottom=std::max(bottom,y+1);
    }
    place.layers[static_cast<std::size_t>(which)]={texture,{left,top,std::max(0,right-left),std::max(0,bottom-top)}};
    if (which==static_cast<int>(SceneLayer::Floor)) place.ground=std::move(pixels);
    return place.painted==sceneLayers;
}

const Scenery::Painting& Scenery::layer(int theme, SceneLayer which) {
    while (!complete(theme)) prepare(theme);
    return places[static_cast<std::size_t>(theme)].layers[static_cast<std::size_t>(which)];
}

void Scenery::draw(const Canvas& cv, const Painting& painting, float slide) {
    const SDL_Rect& from=painting.used;
    if (!painting.texture || from.w<=0 || from.h<=0) return;
    // Two units per art pixel, always moved by whole pixels.
    const auto whole=[](float v) { return std::round(v*.5f)*2; };
    const SDL_FRect target{whole(slide+cv.shift.x)+2.f*(from.x-sceneMargin),whole(cv.shift.y)+2.f*from.y,2.f*from.w,2.f*from.h};
    SDL_RenderCopyF(renderer,painting.texture,&from,&target);
}

void Scenery::sky(const Canvas& cv, int theme, float pan) {
    draw(cv,layer(theme,SceneLayer::Sky),pan*18);
    draw(cv,layer(theme,SceneLayer::Far),pan*13);
}

void Scenery::near(const Canvas& cv, int theme, float pan, float time) {
    Canvas standing=cv;
    standing.shift=cv.snap(cv.shift*.5f+Vec{pan*6,0});
    draw(standing,layer(theme,SceneLayer::Near),0);
    sceneLife(standing,theme,time);
}

void Scenery::floor(const Canvas& cv, int theme, const std::vector<Light>& lights, float flash, float time) {
    // The lip of the floor stands above the ground line and keeps its own light.
    Painting lip=layer(theme,SceneLayer::Floor);
    lip.used.h=groundTop-lip.used.y;
    draw(cv,lip,0);
    illuminate(theme,lights,flash);
    draw(cv,lit,0);
    const auto& glow=layer(theme,SceneLayer::Glow);
    if (glow.texture) {
        const float breath=cv.reduceFlashes ? .8f : .78f+.16f*std::sin(time*1.7f)+.06f*std::sin(time*5.3f);
        SDL_SetTextureAlphaMod(glow.texture,static_cast<Uint8>(255*breath));
        draw(cv,glow,0);
    }
}

void Scenery::postcard(const Canvas& cv, int theme, SDL_Rect frame, Vec focus, float time, bool ground) {
    auto& place=places[static_cast<std::size_t>(theme)];
    while (place.painted<=static_cast<int>(ground ? SceneLayer::Floor : SceneLayer::Near)) prepare(theme);
    SDL_RenderSetClipRect(renderer,&frame);
    Canvas through=cv;
    through.shift=cv.shift+Vec{std::round((frame.x+frame.w*.5f-focus.x)*.5f)*2,std::round((frame.y+frame.h*.5f-focus.y)*.5f)*2};
    for (const auto which : {SceneLayer::Sky,SceneLayer::Far,SceneLayer::Near}) draw(through,place.layers[static_cast<std::size_t>(which)],0);
    sceneLife(through,theme,time);
    const auto& floor=place.layers[static_cast<std::size_t>(SceneLayer::Floor)];
    if (ground && floor.texture) {
        // Seen without its lamps, so it only holds the color of the place.
        const Color dusk=sceneLight(theme).ambient;
        SDL_SetTextureColorMod(floor.texture,dusk.r,dusk.g,dusk.b);
        draw(through,floor,0);
        SDL_SetTextureColorMod(floor.texture,255,255,255);
    }
    SDL_RenderSetClipRect(renderer,nullptr);
}

void Scenery::front(const Canvas& cv, int theme, float pan) { draw(cv,layer(theme,SceneLayer::Front),-pan*14); }

// The floor is painted as if fully lit, then multiplied down to what the lamps, spells and fires
// around it allow. Levels are stepped and dithered to keep the light in the same hand as the art.
// This happens here and not in a multiplying copy, which takes SDL's software renderer 14 ms.
void Scenery::illuminate(int theme, const std::vector<Light>& lights, float flash) {
    constexpr int cell=2, columns=layerWidth/cell, rows=(layerHeight-groundTop)/cell;
    constexpr int steps=11;
    const auto& ground=places[static_cast<std::size_t>(theme)].ground;
    if (!lit.texture) {
        lit={SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,layerWidth,layerHeight),
             {0,groundTop,layerWidth,rows*cell}};
        if (!lit.texture) return;
        SDL_SetTextureScaleMode(lit.texture,SDL_ScaleModeNearest);
        SDL_SetTextureBlendMode(lit.texture,SDL_BLENDMODE_NONE);
    }
    levels.resize(static_cast<std::size_t>(columns*rows*3));
    const auto across=[](int column) { return ((column+.5f)*cell-sceneMargin)*2; };
    const auto down=[](int row) { return (groundTop+(row+.5f)*cell)*2; };
    const Color ambient=sceneLight(theme).ambient;
    const std::array<float,3> base{ambient.r/255.f+flash,ambient.g/255.f+flash,ambient.b/255.f+flash};
    for (int row=0;row<rows;++row) for (int column=0;column<columns;++column) {
        // Corners fall away so the eye stays on the fight.
        const float dx=(across(column)-480)/560, dy=(down(row)-338)/200;
        const float hold=1-.44f*std::clamp(dx*dx*.8f+dy*dy*.55f-.22f,0.f,1.f);
        for (std::size_t c=0;c<3;++c) levels[static_cast<std::size_t>((row*columns+column)*3)+c]=base[c]*hold;
    }
    for (const auto& light : lights) {
        const float rx=light.reach, ry=light.reach*light.squash;
        if (rx<=1 || light.strength<=0) continue;
        const int left=std::clamp(static_cast<int>(((light.position.x-rx)*.5f+sceneMargin)/cell),0,columns);
        const int right=std::clamp(static_cast<int>(((light.position.x+rx)*.5f+sceneMargin)/cell)+1,0,columns);
        const int top=std::clamp(static_cast<int>(((light.position.y-ry)*.5f-groundTop)/cell),0,rows);
        const int bottom=std::clamp(static_cast<int>(((light.position.y+ry)*.5f-groundTop)/cell)+1,0,rows);
        const std::array<float,3> tint{light.color.r/255.f*light.strength,light.color.g/255.f*light.strength,light.color.b/255.f*light.strength};
        for (int row=top;row<bottom;++row) {
            const float dy=(down(row)-light.position.y)/ry;
            for (int column=left;column<right;++column) {
                const float dx=(across(column)-light.position.x)/rx;
                const float fall=1-dx*dx-dy*dy;
                if (fall<=0) continue;
                auto* level=&levels[static_cast<std::size_t>((row*columns+column)*3)];
                for (std::size_t c=0;c<3;++c) level[c]+=tint[c]*fall*fall;
            }
        }
    }
    void* pixels=nullptr;
    int pitch=0;
    if (ground.empty() || SDL_LockTexture(lit.texture,&lit.used,&pixels,&pitch)!=0) return;
    constexpr std::array<int,16> order{0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5};
    for (int y=0;y<rows*cell;++y) {
        auto* out=static_cast<Uint8*>(pixels)+y*pitch;
        const auto* paint=reinterpret_cast<const Uint8*>(&ground[static_cast<std::size_t>((groundTop+y)*layerWidth)]);
        const float* source=&levels[static_cast<std::size_t>(y/cell*columns*3)];
        for (int x=0;x<layerWidth;++x) {
            const float* level=source+x/cell*3;
            const float dither=(order[static_cast<std::size_t>((y&3)*4+(x&3))]+.5f)/16;
            for (int c=0;c<3;++c) {
                const int step=static_cast<int>(std::min(1.f,level[c])*steps+dither);
                *out++=static_cast<Uint8>(std::min(step,steps)*255/steps**paint++/255);
            }
            *out++=255;
            ++paint;
        }
    }
    SDL_UnlockTexture(lit.texture);
}

void sceneLamps(std::vector<Light>& lights, int theme, float time, bool steady) {
    const auto flicker=[&](float seed) {
        return steady ? 1.f : .90f+.07f*std::sin(time*7.1f+seed*3)+.05f*std::sin(time*17.3f+seed*11);
    };
    const Color lamp{255,184,104,255}, fire{255,140,62,255};
    switch (theme) {
    case 0:
        lights.push_back({{96,268},170,lamp,.62f*flicker(1)});
        lights.push_back({{610,254},120,lamp,.34f*flicker(2)});
        lights.push_back({{314,330},250,{178,222,214,255},.26f,.9f});
        break;
    case 1:
        lights.push_back({{640,262},380,{255,170,150,255},.40f});
        lights.push_back({{250,420},300,{170,130,220,255},.16f});
        break;
    case 2:
        lights.push_back({{506,268},210,{190,255,196,255},.44f});
        lights.push_back({{236,330},230,{190,240,200,255},.24f,.9f});
        break;
    case 3:
        lights.push_back({{640,262},330,{255,150,110,255},.40f});
        break;
    case 5:
        for (float x : {164.f,428.f,744.f}) lights.push_back({{x,262},190,fire,.70f*flicker(x)});
        for (const auto& p : {Vec{20,300},Vec{940,290},Vec{70,520},Vec{470,540},Vec{880,520}})
            lights.push_back({p,170,{255,96,40,255},.42f*flicker(p.x)});
        break;
    case 6:
        lights.push_back({{314,266},400,{255,158,82,255},.86f*flicker(1)});
        lights.push_back({{590,262},180,{255,190,96,255},.60f*flicker(2)});
        break;
    case 7:
        for (int i=0;i<7;++i) {
            const float drift=time*(.18f+.05f*i)+i*2.1f;
            lights.push_back({{110.f+i*124+46*std::sin(drift),300+70*std::sin(drift*.7f+i)},120,{120,226,226,255},.24f+.10f*std::sin(time*.9f+i*1.7f)});
        }
        break;
    case 8: {
        const Color cyan{104,232,240,255}, violet{206,120,255,255};
        const auto pulse=[&](float seed) { return .82f+.18f*std::sin(time*1.4f+seed); };
        lights.push_back({{144,262},190,cyan,.56f*pulse(0)});
        lights.push_back({{356,262},150,violet,.48f*pulse(1)});
        lights.push_back({{636,262},220,cyan,.60f*pulse(2)});
        lights.push_back({{816,262},170,violet,.52f*pulse(3)});
        lights.push_back({{480,372},230,{110,150,255,255},.22f*pulse(4)});
        break;
    }
    case 9:
        lights.push_back({{480,266},420,{255,226,178,255},.34f});
        break;
    case 10:
        lights.push_back({{692,264},230,{160,255,120,255},.50f*flicker(3)});
        lights.push_back({{314,300},280,{180,240,120,255},.28f});
        break;
    default: break;
    }
}

Mood sceneMood(int theme) {
    const auto& light=sceneLight(theme);
    const bool submerged=theme==7 || theme==8;
    return {light.source*2,light.key,sceneShade(theme),1.f,submerged ? .45f : 1.f};
}

} // namespace tideward::drawing
