#pragma once

#include "view_draw.hpp"

namespace tideward::drawing {

// Scenery is painted once, at the resolution of the art. Each layer is a little larger than the
// screen, so the layers can slide and shake against each other without showing an edge.
constexpr int artWidth=width/2, artHeight=height/2, sceneMargin=12, sceneDrop=6;
constexpr int layerWidth=artWidth+2*sceneMargin, layerHeight=artHeight+sceneDrop;
constexpr int groundTop=118;

// Glow holds whatever shines by its own light and so ignores the light map.
enum class SceneLayer { Sky, Far, Near, Floor, Glow, Front, Count };
constexpr int sceneLayers=static_cast<int>(SceneLayer::Count);
constexpr int titleTheme=4, themeCount=11;

// How a place is lit: where its light comes from, and what shadow does to its colors.
struct SceneLight {
    Vec source;
    Color key, ambient;
    float horizon;
};
const SceneLight& sceneLight(int theme);
// The darkest tone a place uses, for shadows that belong to it.
Color sceneShade(int theme);

std::vector<Color> paintScene(int theme, SceneLayer layer);

} // namespace tideward::drawing
