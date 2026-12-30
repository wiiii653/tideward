#include "view_scene.hpp"

namespace tideward::drawing {

Scenery::~Scenery() {
    for (auto& place : places) for (auto* texture : place.layers) if (texture) SDL_DestroyTexture(texture);
}

bool Scenery::prepare(int theme) {
    auto& place=places[static_cast<std::size_t>(theme)];
    if (place.painted==sceneLayers) return true;
    const auto which=place.painted++;
    const auto pixels=paintScene(theme,static_cast<SceneLayer>(which));
    // Not every place has something in every layer.
    if (pixels.empty()) return place.painted==sceneLayers;
    auto* texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,layerWidth,layerHeight);
    if (!texture) return false;
    static_assert(sizeof(Color)==4);
    SDL_UpdateTexture(texture,nullptr,pixels.data(),layerWidth*static_cast<int>(sizeof(Color)));
    SDL_SetTextureScaleMode(texture,SDL_ScaleModeNearest);
    SDL_SetTextureBlendMode(texture,which==static_cast<int>(SceneLayer::Sky) ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    place.layers[static_cast<std::size_t>(which)]=texture;
    return place.painted==sceneLayers;
}

SDL_Texture* Scenery::layer(int theme, SceneLayer which) {
    while (!complete(theme)) prepare(theme);
    return places[static_cast<std::size_t>(theme)].layers[static_cast<std::size_t>(which)];
}

void Scenery::draw(const Canvas& cv, SDL_Texture* texture, float slide) {
    if (!texture) return;
    // Two units per art pixel, always moved by whole pixels.
    const auto whole=[](float v) { return std::round(v*.5f)*2; };
    const SDL_FRect target{whole(slide+cv.shift.x)-2.f*sceneMargin,whole(cv.shift.y),2.f*layerWidth,2.f*layerHeight};
    SDL_RenderCopyF(renderer,texture,nullptr,&target);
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

void Scenery::floor(const Canvas& cv, int theme, float time) {
    draw(cv,layer(theme,SceneLayer::Floor),0);
    if (auto* glow=layer(theme,SceneLayer::Glow)) {
        const float breath=cv.reduceFlashes ? .8f : .78f+.16f*std::sin(time*1.7f)+.06f*std::sin(time*5.3f);
        SDL_SetTextureAlphaMod(glow,static_cast<Uint8>(255*breath));
        draw(cv,glow,0);
    }
}

void Scenery::front(const Canvas& cv, int theme, float pan) { draw(cv,layer(theme,SceneLayer::Front),-pan*14); }

} // namespace tideward::drawing
