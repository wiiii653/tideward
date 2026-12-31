#pragma once

#include "view.hpp"
#include "view_palette.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace tideward::drawing {

constexpr float pi = 3.1415926536f;

inline Color alpha(Color c, Uint8 a) { c.a = a; return c; }

inline Color blend(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto channel = [t](Uint8 x, Uint8 y) { return static_cast<Uint8>(x + (y - x) * t); };
    return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b), channel(a.a,b.a)};
}

inline Color impactLight(Color base, const Fighter& fighter, bool reduced) {
    return blend(base,{255,246,223,255},(reduced ? .12f : .76f)*fighter.impactFlash/Fighter::impactFlashDuration);
}

// The stage the arena is drawn on, and a scratch target where a dying figure is drawn
// whole so an execution can cut it apart.
struct Stage {
    SDL_Texture* target = nullptr;
    SDL_Texture* scratch = nullptr;
    float scale = 1;
    // Where a figure's outline is worked out before it casts a shadow or catches the light.
    SDL_Texture* shape = nullptr;
    SDL_Texture* edge = nullptr;
};
extern Stage stage;
extern Stage characterStage;

// Room for the largest figure mid-swing, with its feet at a fixed spot.
constexpr int figureWidth=400, figureHeight=320;
constexpr Vec figureFeet{200,272};

// The light that figures stand in. Without any strength they are drawn plainly.
struct Mood {
    Vec source{};               // in arena units
    Color key{}, shade{};
    float strength = 0;
    float slant = 1;            // how long shadows fall
};
extern Mood mood;

// Light falling across a whole figure, so its flat shapes read as parts of one solid body.
struct Form {
    Vec center, toward;
    float span = 1;
};

// The box around everything drawn on a canvas, in the units of its target.
struct Bounds {
    Vec low{1e6f,1e6f}, high{-1e6f,-1e6f};
    void add(Vec p) {
        low={std::min(low.x,p.x),std::min(low.y,p.y)};
        high={std::max(high.x,p.x),std::max(high.y,p.y)};
    }
};

struct Canvas {
    SDL_Renderer* r;
    Vec shift{};
    bool accessible = false;
    bool reduceFlashes = false;
    // A silhouette canvas paints every shape in one color, scaled by the shape's own opacity.
    bool silhouette = false;
    // A posing canvas draws a figure for an execution to cut apart, without its ground shadow.
    bool posing = false;
    Color silhouetteColor{255,255,255,255};
    const Form* form = nullptr;
    Bounds* bounds = nullptr;

    Color paint(Color c) const {
        if (!silhouette) return c;
        return {silhouetteColor.r,silhouetteColor.g,silhouetteColor.b,static_cast<Uint8>(c.a*silhouetteColor.a/255)};
    }

    // The color a point takes on: lifted toward the light, sinking into shade away from it.
    Color paint(Color c, Vec p) const {
        if (silhouette || !form) return paint(c);
        const Vec d=p-form->center;
        const float facing=std::clamp((d.x*form->toward.x+d.y*form->toward.y)/form->span,-1.f,1.f)*mood.strength;
        const float body=std::min(1.f,(c.r+c.g+c.b)/300.f);
        return alpha(facing>0 ? blend(c,mood.key,facing*.26f*body) : blend(c,mood.shade,-facing*.46f*body),c.a);
    }

    void color(Color c) const { c=paint(c); SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

    // One art pixel on the current target, in logical units: 2 on the pixel-art stage, 1 when sharp.
    float grid() const { return 1/stage.scale; }
    float snap(float v) const { return std::floor(v*stage.scale+.5f)/stage.scale; }
    Vec snap(Vec p) const { return {snap(p.x),snap(p.y)}; }

    // These land on whole art pixels, never thinner than one, on every renderer.
    void rect(float x, float y, float w, float h, Color c) const;
    void frame(float x, float y, float w, float h, Color c) const;
    void line(Vec a, Vec b, Color c) const;
    void disk(Vec center, float rx, float ry, Color c, bool filled = true) const;
    void ring(Vec center, float rx, float ry, float thickness, Color c) const;

    void facet(Vec a, Vec b, Vec c, Color light, Color mid, Color dark) const {
        const SDL_Vertex vertices[]{
            {{a.x+shift.x,a.y+shift.y},paint(light,a),{}},
            {{b.x+shift.x,b.y+shift.y},paint(mid,b),{}},
            {{c.x+shift.x,c.y+shift.y},paint(dark,c),{}}
        };
        if (bounds) for (Vec p : {a,b,c}) bounds->add(p+shift);
        SDL_RenderGeometry(r,nullptr,vertices,3,nullptr,0);
    }

    void polygon(std::initializer_list<Vec> points, Color c) const {
        const auto start=points.begin();
        if (points.size()<3) return;
        if (bounds) for (Vec p : points) bounds->add(p+shift);
        // One tone for the whole shape: flat facets read as pixel art, and as solid.
        Vec middle{};
        for (Vec p : points) middle+=p;
        const Color tone=paint(c,middle*(1.f/points.size()));
        const auto vertex=[&](Vec p) { return SDL_Vertex{{p.x+shift.x,p.y+shift.y},tone,{}}; };
        // Most shapes are triangles or quads. Larger fans still fit on the stack.
        std::array<SDL_Vertex,24> vertices;
        if (points.size()<=10) {
            std::size_t next=0;
            for (auto p=start+1;p+1!=points.end();++p) {
                vertices[next++]=vertex(*start);
                vertices[next++]=vertex(*p);
                vertices[next++]=vertex(*(p+1));
            }
            SDL_RenderGeometry(r,nullptr,vertices.data(),static_cast<int>(next),nullptr,0);
            return;
        }
        for (auto p=start+1;p+1!=points.end();++p) {
            const SDL_Vertex triangle[]{vertex(*start),vertex(*p),vertex(*(p+1))};
            SDL_RenderGeometry(r,nullptr,triangle,3,nullptr,0);
        }
    }

    // Light in flat steps, brightest in the middle, like the rest of the art.
    void glow(Vec center, float rx, float ry, Color tint) const {
        constexpr std::array<float,4> reach{1,.74f,.49f,.26f}, weight{.17f,.21f,.26f,.34f};
        for (std::size_t i=0;i<reach.size();++i)
            disk(center,rx*reach[i],ry*reach[i],alpha(tint,static_cast<Uint8>(tint.a*weight[i])));
    }

    // Paints an area one art pixel at a time. Pick says which color belongs at a point, or a negative
    // number for none, and runs of one color are drawn together. Patterns can follow the pixel grid.
    template <std::size_t N, typename Pick>
    void area(Vec low, Vec high, const std::array<Color,N>& colors, Pick pick) const {
        const float g=grid();
        const auto cell=[g](float v) { return static_cast<int>(std::floor(v/g)); };
        const int left=std::max(cell(low.x+shift.x),0), right=std::min(cell(high.x+shift.x),cell(width));
        const int top=std::max(cell(low.y+shift.y),0), bottom=std::min(cell(high.y+shift.y),cell(height));
        std::array<std::vector<SDL_FRect>,N> runs;
        for (int y=top;y<=bottom;++y) {
            int held=-1, start=left;
            for (int x=left;x<=right+1;++x) {
                const int next=x>right ? -1 : pick(Vec{(x+.5f)*g-shift.x,(y+.5f)*g-shift.y},x,y);
                if (next==held) continue;
                if (held>=0) {
                    runs[static_cast<std::size_t>(held)].push_back({start*g,y*g,(x-start)*g,g});
                    if (bounds) for (Vec p : {Vec{start*g,y*g},Vec{x*g,(y+1)*g}}) bounds->add(p);
                }
                held=next;
                start=x;
            }
        }
        for (std::size_t i=0;i<N;++i) {
            if (runs[i].empty()) continue;
            const Color c=paint(colors[i]);
            SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a);
            SDL_RenderFillRectsF(r,runs[i].data(),static_cast<int>(runs[i].size()));
        }
    }

    void diamond(Vec center, float size, Color c) const {
        if (size<grid()*.75f) {
            const float g=grid();
            rect(center.x-g*.5f,center.y-g*.5f,g,g,c);
            return;
        }
        polygon({{center.x, center.y-size}, {center.x+size, center.y},
                 {center.x, center.y+size}, {center.x-size, center.y}}, c);
    }

    void segment(Vec a, Vec b, float thickness, Color c) const {
        // A sliver thinner than an art pixel would miss pixel centers and break up.
        if (thickness<=grid()*1.1f) {
            line(a,b,c);
            return;
        }
        const Vec d = unit(b - a) * (thickness * .5f);
        const Vec n{-d.y, d.x};
        polygon({a + n, b + n, b - n, a - n}, c);
    }
};

inline Color hazardColor(TerrainHazard kind, bool accessible) {
    constexpr std::array standard{coral,floodBlue,fireGold,currentBlue,gazeJade,fireGold};
    constexpr std::array contrast{Color{255,175,226,255},Color{169,205,255,255},Color{255,207,129,255},
        Color{255,240,136,255},Color{204,178,255,255},Color{132,241,249,255}};
    return (accessible ? contrast : standard)[static_cast<std::size_t>(kind)];
}

// The color of a body about to strike.
inline Color threatColor(bool accessible) {
    return accessible ? hazardColor(TerrainHazard::None,true) : Color{255,76,58,255};
}

inline Vec interpolate(Vec a, Vec b, float t) { return a + (b-a)*t; }

inline float ease(float progress) {
    const float t=std::clamp(progress,0.f,1.f);
    return t*t*(3-2*t);
}

inline constexpr int drakeStyle=1+static_cast<int>(EnemyType::Drake);
inline constexpr int wardenStyle=drakeStyle+2;

// While the world is drawn on the low-resolution pixel canvas, text is collected here
// and drawn afterwards at full resolution so the pixel font stays legible.
struct DeferredText {
    Vec position;
    std::string value;
    int scale;
    Color color;
};
extern std::vector<DeferredText>* deferredText;

std::uint32_t hash(int x, int y);
float random(int x, int y);
void text(const Canvas& cv, Vec position, std::string_view value, int scale, Color c);
float textWidth(std::string_view text, int scale);
void center(const Canvas& cv, float x, float y, std::string_view value, int scale, Color c);
// Text with a dark edge, for writing straight on top of a scene.
void label(const Canvas& cv, Vec position, std::string_view value, int scale, Color c);
void centerLabel(const Canvas& cv, float x, float y, std::string_view value, int scale, Color c);
void bar(const Canvas& cv, Vec point, float width, float ratio, Color fill, float height = 9);
void panel(const Canvas& cv, float x, float y, float w, float h, Color accent = moss, Uint8 solid = 236);
// Text broken over lines. Returns where the next line would go.
float paragraph(const Canvas& cv, Vec position, std::string_view value, int columns, Color c, int scale = 2, float pitch = 10);
// Dark where the gauge under it is full, pale past the edge where it has drained.
void gaugeText(const Canvas& cv, Vec p, std::string_view value, int scale, float edge);
void plate(const Canvas& cv, float x, float y, float w, float h, Color fill, Color rim);
void button(const Canvas& cv, float x, float y, float w, std::string_view label, bool active, bool enabled = true);
// A key as it looks on the board, followed by what it does. Returns where the next one starts.
float keycap(const Canvas& cv, float x, float y, std::string_view key, std::string_view use, int scale = 1);
// What the strikes are called and do: a live table, a live line for each button, a page for the pause screen and
// the marks of the lesson that asks for all of them.
void strikeTable(const Canvas& cv, Vec at, float light, float heavy, Character character, const Battle* battle);
void strikeReadout(const Canvas& cv, Vec at, const Battle& battle, const Options& options);
void strikeSheet(const Canvas& cv, float x, Character character, bool heavy, const Options& options);
void strikeMarks(const Canvas& cv, Vec middle, const Battle& battle, int scale = 1);
void strikeCard(const Canvas& cv, Vec top, Character character, Color accent, bool active, Action shown);
// Shade gathers in steps toward an edge of the screen.
void scrim(const Canvas& cv, float edge, float reach, int strength);
// Small pictures, a bit for every pixel.
using Icon = std::array<unsigned char,8>;
inline constexpr Icon heartIcon{0x66,0xff,0xff,0xff,0x7e,0x3c,0x18,0x00}, boltIcon{0x0c,0x18,0x30,0x7e,0x1c,0x18,0x30,0x20},
    flameIcon{0x10,0x18,0x3a,0x7e,0xff,0xef,0x66,0x3c}, shieldIcon{0xff,0xff,0xff,0xff,0x7e,0x7e,0x3c,0x18},
    coinIcon{0x3c,0x7e,0xe7,0xdb,0xdb,0xe7,0x7e,0x3c}, lockIcon{0x3c,0x66,0x66,0xff,0xe7,0xe7,0xff,0x7e},
    checkIcon{0x00,0x03,0x07,0x0e,0xdc,0xf8,0x70,0x20};
inline constexpr Icon relicIcon{0x18,0x3C,0x7E,0xFF,0xFF,0x7E,0x3C,0x18}, keyMark{0x00,0x70,0xD8,0x8F,0xDF,0x75,0x05,0x00},
    skullIcon{0x7E,0xFF,0x99,0x99,0xE7,0x7E,0x5A,0x00};
// One for every Tide Boon, in the order the rules list them.
inline constexpr std::array<Icon,boons.size()> boonIcons{{
    {0x3c,0x42,0x99,0xa5,0xa1,0x9e,0x40,0x3e}, {0x1c,0x02,0xfe,0x00,0xff,0x00,0xf8,0x04},
    {0x10,0x18,0x3c,0x3c,0x7e,0x7e,0x7e,0x3c}, {0x88,0xcc,0x66,0x33,0x66,0xcc,0x88,0x00},
    {0x07,0x0f,0x1e,0xbc,0xf0,0x70,0xb0,0xc8}, flameIcon, shieldIcon,
    {0x1e,0x3f,0x73,0x61,0xe0,0xf0,0xfe,0xff}, {0x78,0x78,0x38,0x38,0x7c,0x7f,0xff,0xdf}, boltIcon
}};
void icon(const Canvas& cv, Vec p, const Icon& bits, float unit, Color c);
void landmark(const Canvas& cv, int site, Vec at, bool open, bool lit, float time);
void keyIcon(const Canvas& cv, Vec p, float scale, Color color);
void warpstoneIcon(const Canvas& cv, Vec p, float scale);
// The chart is painted at the resolution of the art, up to the edge of the panel beside it.
constexpr int artChartWidth=356;
std::vector<Color> paintMap(int region);
void weather(const Canvas& cv, const Battle& battle, bool subdued);
float lightning(const Battle& battle, bool reduced);
void lightningBolt(const Canvas& cv, const Battle& battle, float flash);
void fog(const Canvas& cv, float time);
void markerSparks(const Canvas& cv, Vec floor, float time, Color tint, float spread, float height);
const char* enemyName(EnemyType value);
int playerStyle(Character character);
Color heroHue(int style);
int enemyStyle(EnemyType type);
void figure(const Canvas& cv, const Fighter& actor, int style, bool gore, float size=1.f, bool showHealth=true);
void drake(const Canvas& cv, const Fighter& actor, const Surge* fire, bool gore, bool showHealth);
// Where a weapon was a moment ago: the end that cuts, the end that is held, and whether the body hid it.
struct Swipe { Vec tip, grip; bool behind=false; };
void smear(const Canvas& cv, const Swipe* path, int count, Color hue, float breadth=.74f, bool behind=false);
void thrust(const Canvas& cv, Vec from, Vec to, Color hue, float fade, float breadth=1);
void hits(const Canvas& cv, const Battle& battle, const Fighter& hero, bool finishing);
void rift(const Canvas& cv, const Battle& battle, bool over);
void footwork(const Canvas& cv, const Battle& battle, const Fighter& hero, bool over);
// Fighters as they are drawn. The rules move a body in one step when a blow lands. On screen it
// flies into its own swing and slides away from a hit.
Fighter staged(const Battle& battle);
Fighter staged(const Battle& battle, const Enemy& enemy);
float swingStart(const Attack& attack);
float swingGlide(const Attack& attack, float timer);
float swingTravel(const Attack& attack, float timer);
void attackCrest(const Canvas& cv, Vec p, float progress);
void warningArc(const Canvas& cv, const Fighter& actor);
// What strikes, spells and hazards are made of.
Color dustTone(const Battle& battle);
void puff(const Canvas& cv, Vec p, float size, float progress, Color tone);
void stones(const Canvas& cv, Vec from, float spread, float force, int count, float age, int salt, Color tone);
void blast(const Canvas& cv, Vec center, float r, float burst);
void comet(const Canvas& cv, Vec head, Vec back, float span, float width, float time);
void lick(const Canvas& cv, Vec base, float height, float width, float sway, float heat);
// A jet of fire leaves a mouth or a hand in the air and bends into the lane it burns on the ground.
struct Jet { Vec start, aim, mouth; float radius, reach, bend; };
void flameJet(const Canvas& cv, const Jet& jet, float time, float fade);
void fireBreath(const Canvas& cv, const Surge& fire, Vec mouth);
void fireLane(const Canvas& cv, const Surge& fire);
void gazeLane(const Canvas& cv, const Surge& surge);
void currentLane(const Canvas& cv, const Surge& surge);
void surgeRing(const Canvas& cv, const Surge& surge);
void diveRing(const Canvas& cv, const Fighter& drake);
// A spell is drawn in turns: what lies on the floor or stands at the back, what towers behind its caster,
// and what stands in front of everyone.
enum class Turn { Floor, Behind, Front };
void spell(const Canvas& cv, const Battle& battle, Turn turn);
void stains(const Canvas& cv, const Battle& battle);
// Debris on the floor is drawn under the fighters, and what is still flying over them.
void debris(const Canvas& cv, const Battle& battle, bool gore, bool subdued, bool flying);

struct FinisherCue {
    bool swinging = false, connected = false;
    float timer = 0, impact = 0, activeEnd = 0, advance = 0, since = 0;
    Vec focus{};
    Color hue{};
};
FinisherCue finisherCue(const Battle& battle);
float finisherZoom(const FinisherCue& cue);
void dodgeTrail(const Canvas& cv, const Fighter& hero, int style);
void finisherWindup(const Canvas& cv, const Fighter& hero, const FinisherCue& cue, int style);
void finisherImpact(const Canvas& cv, const Fighter& hero, const FinisherCue& cue, const Fighter* const* struck,
                    std::size_t struckCount, int playerStyle, const int* styles, bool gore);
float figureScale(int style);
bool bleeds(int style);
bool execution(const Canvas& cv, const Fighter& actor, int style, bool gore, float size);
void executionAftermath(const Canvas& cv, const Fighter& actor, int style, bool gore);
const Fighter* finalVictim(const Battle& battle);
float finalBlowFall(float fall);
void finalBlowBanner(const Canvas& cv, const Fighter& victim, Color hue, float middle);

} // namespace tideward::drawing
