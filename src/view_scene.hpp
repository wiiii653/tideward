#pragma once

#include "view_backdrop.hpp"

namespace tideward::drawing {

// Owns the painted layers of every place.
class Scenery {
public:
    explicit Scenery(SDL_Renderer* renderer) : renderer(renderer) {}
    ~Scenery();
    Scenery(const Scenery&) = delete;
    Scenery& operator=(const Scenery&) = delete;

    // Paints one missing layer. Calling this while a site is only being looked at spreads the work
    // over several frames, so nothing stalls when the fight begins.
    bool prepare(int theme);
    bool complete(int theme) const { return places[static_cast<std::size_t>(theme)].painted==sceneLayers; }

    // Pan runs from -1 to 1 as the view leans after the player.
    void sky(const Canvas& cv, int theme, float pan);
    void near(const Canvas& cv, int theme, float pan, float time);
    void floor(const Canvas& cv, int theme, float time);
    void front(const Canvas& cv, int theme, float pan);
    SDL_Texture* painted(int theme, SceneLayer which) { return layer(theme,which); }

private:
    struct Place {
        std::array<SDL_Texture*,sceneLayers> layers{};
        int painted = 0;
    };

    SDL_Texture* layer(int theme, SceneLayer which);
    void draw(const Canvas& cv, SDL_Texture* texture, float slide);

    SDL_Renderer* renderer;
    std::array<Place,themeCount> places{};
};

// Flames, falling water and drifting things that stand behind the floor.
void sceneLife(const Canvas& cv, int theme, float time);

} // namespace tideward::drawing
