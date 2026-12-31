#pragma once

#include "view_backdrop.hpp"

namespace tideward::drawing {

// A pool of light on the floor, in arena units.
struct Light {
    Vec position;
    float reach;
    Color color;
    float strength = 1;
    float squash = .62f;
};

// Owns the painted layers of every place and the light that falls on its floor.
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
    void floor(const Canvas& cv, int theme, const std::vector<Light>& lights, float flash, float time);
    void front(const Canvas& cv, int theme, float pan);
    // A window onto a place, centered on a point in it, for looking at it from the chart.
    void postcard(const Canvas& cv, int theme, SDL_Rect frame, Vec focus, float time, bool ground = false);
    SDL_Texture* painted(int theme, SceneLayer which) { return layer(theme,which).texture; }

private:
    // Most layers are largely empty, so only the part with something on it is copied.
    struct Painting {
        SDL_Texture* texture = nullptr;
        SDL_Rect used{};
    };
    struct Place {
        std::array<Painting,sceneLayers> layers{};
        std::vector<Color> ground;  // the floor as painted, for the light to fall on
        int painted = 0;
    };

    const Painting& layer(int theme, SceneLayer which);
    void draw(const Canvas& cv, const Painting& painting, float slide);
    void illuminate(int theme, const std::vector<Light>& lights, float flash);

    SDL_Renderer* renderer;
    Painting lit;
    std::array<Place,themeCount> places{};
    std::vector<float> levels;
};

// Lamps, furnaces and windows that belong to the place itself.
void sceneLamps(std::vector<Light>& lights, int theme, float time, bool steady);
// The same light as it falls on a figure.
Mood sceneMood(int theme);
// Flames, falling water and drifting things that stand behind the floor.
void sceneLife(const Canvas& cv, int theme, float time);

} // namespace tideward::drawing
