#include "view.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace tideward {
namespace {

using Color = SDL_Color;
constexpr Color ink{10, 20, 24, 255};
constexpr Color pane{14, 28, 33, 248};
constexpr Color cream{233, 226, 198, 255};
constexpr Color muted{161, 181, 176, 255};
constexpr Color moss{100, 153, 143, 255};
constexpr Color teal{128, 226, 194, 255};
constexpr Color amber{249, 183, 109, 255};
constexpr Color coral{239, 112, 95, 255};
constexpr Color rule{56, 83, 87, 255};
constexpr std::array<Color,regionCount> courtKeyColors{amber,coral,teal,Color{199,185,249,255}};
constexpr float pi = 3.1415926536f;

Color alpha(Color c, Uint8 a) { c.a = a; return c; }

Color blend(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto channel = [t](Uint8 x, Uint8 y) { return static_cast<Uint8>(x + (y - x) * t); };
    return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b), channel(a.a,b.a)};
}

Color impactLight(Color base, const Fighter& fighter) {
    return blend(base,{255,246,223,255},.76f*fighter.impactFlash/Fighter::impactFlashDuration);
}

struct Canvas {
    SDL_Renderer* r;
    Vec shift{};

    void color(Color c) const { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

    void rect(float x, float y, float w, float h, Color c) const {
        color(c);
        const SDL_FRect bounds{x+shift.x, y+shift.y, w, h};
        SDL_RenderFillRectF(r, &bounds);
    }

    void frame(float x, float y, float w, float h, Color c) const {
        color(c);
        const SDL_FRect bounds{x+shift.x, y+shift.y, w, h};
        SDL_RenderDrawRectF(r, &bounds);
    }

    void line(Vec a, Vec b, Color c) const {
        color(c);
        a+=shift;
        b+=shift;
        SDL_RenderDrawLineF(r, a.x, a.y, b.x, b.y);
    }

    void facet(Vec a, Vec b, Vec c, Color light, Color mid, Color dark) const {
        const SDL_Vertex vertices[]{
            {{a.x+shift.x,a.y+shift.y},light,{}},
            {{b.x+shift.x,b.y+shift.y},mid,{}},
            {{c.x+shift.x,c.y+shift.y},dark,{}}
        };
        SDL_RenderGeometry(r,nullptr,vertices,3,nullptr,0);
    }

    void polygon(std::initializer_list<Vec> points, Color c) const {
        const auto start=points.begin();
        if (points.size()<3) return;
        const auto vertex=[&](Vec p) { return SDL_Vertex{{p.x+shift.x,p.y+shift.y},c,{}}; };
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

    void disk(Vec center, float rx, float ry, Color c, bool filled = true) const {
        color(c);
        center+=shift;
        if (filled) {
            for (int y = -static_cast<int>(ry); y <= static_cast<int>(ry); ++y) {
                const float f = static_cast<float>(y) / ry;
                const float x = rx * static_cast<float>(std::sqrt(std::max(0.0, 1.0 - f * f)));
                SDL_RenderDrawLineF(r, center.x - x, center.y + y, center.x + x, center.y + y);
            }
            return;
        }
        Vec previous{center.x + rx, center.y};
        for (int i = 1; i <= 48; ++i) {
            const float a = i * (2 * pi / 48);
            const Vec next{center.x + rx * std::cos(a), center.y + ry * std::sin(a)};
            SDL_RenderDrawLineF(r, previous.x, previous.y, next.x, next.y);
            previous = next;
        }
    }

    void diamond(Vec center, float size, Color c) const {
        polygon({{center.x, center.y-size}, {center.x+size, center.y},
                 {center.x, center.y+size}, {center.x-size, center.y}}, c);
    }

    void segment(Vec a, Vec b, float thickness, Color c) const {
        const Vec d = unit(b - a) * (thickness * .5f);
        const Vec n{-d.y, d.x};
        polygon({a + n, b + n, b - n, a - n}, c);
    }
};

void keyIcon(const Canvas& cv, Vec p, float scale, Color color) {
    const auto at=[&](float x,float y) { return p+Vec{x,y}*scale; };
    cv.diamond(at(-4,0),5*scale,color);
    cv.diamond(at(-4,0),2*scale,ink);
    cv.segment(at(0,0),at(9,0),2*scale,color);
    cv.segment(at(4,0),at(4,2.5f),2*scale,color);
    cv.segment(at(8,0),at(8,4),2*scale,color);
}

constexpr Color warpstoneColor{192,175,250,255};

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

void text(const Canvas& cv, Vec position, std::string_view value, int scale, Color c) {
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

std::uint32_t hash(int x, int y) {
    std::uint32_t n = static_cast<std::uint32_t>(x) * 0x85ebca6bu + static_cast<std::uint32_t>(y) * 0xc2b2ae35u;
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    return n;
}
float random(int x, int y) { return static_cast<float>(hash(x, y) & 65535u) / 65535.f; }

float noise(float x, float y) {
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const auto smooth = [](float t) { return t * t * (3 - 2 * t); };
    const float a = smooth(x - ix), b = smooth(y - iy);
    const float top = random(ix, iy) * (1-a) + random(ix+1, iy) * a;
    const float bottom = random(ix,iy+1) * (1-a) + random(ix+1,iy+1) * a;
    return top * (1-b) + bottom * b;
}

float terrain(float x, float y) {
    return .57f * noise(x, y) + .28f * noise(x*2.2f+32, y*2.1f+32) + .15f * noise(x*5, y*5);
}

Color chartPixel(int px, int py, int region) {
    const float x = px * 2.f, y = py * 2.f;
    const float rough = terrain(x*.011f+6+region*14, y*.013f+8);
    const float coast = 570 + 36 * std::sin(y*.018f) - 87 * std::sin(y*.042f+.6f)
        + 85 * std::cos(y*.007f) + (rough-.5f)*201;
    const float island = std::min(std::hypot((x-625)*.85f,(y-231)*1.12f)-75.f,
                                  std::hypot((x-479)*.84f,(y-403)*1.25f)-57.f);
    float distance = std::min(x - coast, island + (rough-.5f)*84);
    if (region==1) distance=std::min(distance, std::abs(y-300+std::sin(x*.012f)*67)-94);
    if (region==2) distance=std::min(distance+155, std::abs(y-272+std::sin(x*.016f)*92)-54+(rough-.56f)*90);
    if (region==3) distance=std::min(distance,(std::abs(y-283)-(92+std::sin(x*.012f)*72))*.8f);
    constexpr std::array<Color,regionCount> landLow{{{28,61,57,255},{64,43,47,255},{32,49,78,255},{59,72,59,255}}};
    constexpr std::array<Color,regionCount> landHigh{{{77,98,76,255},{112,77,65,255},{65,97,103,255},{136,126,82,255}}};
    constexpr std::array<Color,regionCount> seaLow{{{15,37,48,255},{39,31,43,255},{13,27,51,255},{25,44,37,255}}};
    constexpr std::array<Color,regionCount> seaHigh{{{24,63,69,255},{71,46,54,255},{31,64,87,255},{53,85,58,255}}};
    if (distance < 0 && x < 722) {
        const float elevation = .65f * rough + .35f * terrain(x*.021f, y*.028f);
        Color land = blend(landLow[region],landHigh[region],elevation * 1.15f);
        if (distance > -5) land = blend(land, moss, .32f);
        if (std::fmod(elevation*24, 1.f) < .10f) land = blend(land, ink, .36f);
        return blend(land, cream, random(px,py) * .026f);
    }
    Color water = blend(seaLow[region],seaHigh[region],rough);
    if (std::fmod(y + rough*37, 14.f) < 1.3f) water = blend(water, moss, .13f);
    if (distance >= 0 && distance < 10) water = blend(water, teal, .17f * (1 - distance/10));
    return water;
}

Color landscapePixel(int px, int py, int theme) {
    const float x = px * 2.f, y = py * 2.f;
    const bool title = theme == 4;
    const float horizon = title ? 306.f : 213.f;
    constexpr std::array<Color, firstChartTexture> zenith{{
        {13,31,44,255},{23,31,48,255},{14,41,43,255},{22,32,49,255},{8,24,39,255},
        {40,22,32,255},{29,22,28,255},{10,25,50,255},{12,24,35,255},{42,52,49,255},{21,38,33,255}
    }};
    constexpr std::array<Color, firstChartTexture> dusk{{
        {174,121,99,255},{144,111,135,255},{117,154,124,255},{195,105,82,255},{185,135,103,255},
        {218,112,62,255},{231,133,66,255},{78,152,174,255},{110,165,161,255},{188,163,105,255},{135,179,93,255}
    }};
    const float hill = horizon - 12 - 43 * terrain(x*.009f+11, theme*.9f+3);
    const float ridge = horizon - 6 - 72 * terrain(x*.009f+41, theme*.9f+21) + 32*std::sin(x*.006f-1);
    const float grain = random(px,py);
    const float low = terrain(x*.008f + 2, y*.058f + 4);
    const bool forge=theme==5 || theme==6;
    const bool deep=theme==7 || theme==8;
    const bool ivory=theme>=9;
    const float lightX=theme%2==0 ? 315.f : 640.f;
    const Color skyLight=deep ? Color{153,250,231,255} : ivory ? Color{249,232,174,255}
        : forge ? Color{255,176,96,255} : Color{255,208,157,255};
    Color color;
    if (y < horizon) {
        color = blend(zenith[theme], dusk[theme], std::pow(y/horizon, 1.9f) * .92f);
        color = blend(color, dusk[theme], std::max(0.f,low-.39f) * .69f);
        if (y < 110 && grain > .996f) color = blend(color, cream, .37f);
        if (title) {
            const float dx=x-746, dy=y-174;
            const float distance=std::sqrt(static_cast<double>(dx*dx+dy*dy));
            const float halo=std::max(0.f,1.f-distance/168.f);
            color=blend(color,{143,178,171,255},halo*halo*.67f);
            if (distance<112) {
                const float surface=terrain(dx*.029f+71,dy*.031f+71);
                const float cloud=std::max(0.f,low-.59f)*1.6f;
                const auto moon=blend({87,128,134,255},{224,216,169,255},
                    surface*.62f+(1.f-dx/112.f)*.21f+std::max(0.f,(distance-103)*.031f));
                color=blend(moon,color,cloud);
            }
        }
        if (!title) {
            const float dx=x-lightX, dy=y-(deep ? 114.f : 136.f);
            const float radius=std::sqrt(dx*dx+dy*dy);
            const float veil=std::clamp((low-.41f)*2.8f,0.f,.85f);
            const float glow=std::max(0.f,1.f-radius/190);
            color=blend(color,skyLight,glow*glow*.52f);
            if (deep) {
                const float ribbon=117+22*std::sin(x*.009f)+13*std::sin(x*.017f+theme);
                const float curtain=std::clamp(1.f-std::abs(y-ribbon)/42,0.f,1.f);
                color=blend(color,skyLight,curtain*curtain*(.12f+.55f*noise(x*.031f,theme)));
            } else {
                const float disc=std::clamp((forge ? 19.f : ivory ? 32.f : 25.f)-radius,0.f,1.f);
                color=blend(color,skyLight,disc*(1-veil)*.93f);
                if (ivory && radius<27) color=blend(color,zenith[theme],.82f);
            }
            // A distant inhabited shoreline, partly lost behind the nearer hills.
            const int tower=static_cast<int>(x)/48;
            const float span=std::abs(std::fmod(x,48.f)-24);
            const float towerTop=178-random(tower,theme+82)*32;
            const float roof=towerTop+(forge ? 0.f : span*(deep ? 2.6f : 1.4f));
            if (span<6+random(tower,theme+59)*9 && y>roof) {
                color=blend(color,zenith[theme],.57f);
                if (y>towerTop+18 && y<towerTop+24 && span>2 && span<4)
                    color=blend(color,skyLight,.39f);
            }
        }
        if (y > ridge) color = blend(color, {30,43,59,255}, .73f);
        if (y > hill) color = blend(color, {22,41,47,255}, .92f);
    } else {
        const float depth = (y-horizon)/(height-horizon);
        const float ripple = noise(x*.019f+depth*56, y*.58f);
        color = blend(blend(dusk[theme], zenith[theme], .59f), {14,38,44,255}, depth);
        color = blend(color, cream, std::max(0.f, ripple-.47f)* (.62f-depth*.29f));
        if (!title) {
            const float path=std::max(0.f,1.f-std::abs(x-lightX)/(43+240*depth));
            color=blend(color,skyLight,path*path*std::max(0.f,ripple-.29f)*1.13f);
        }
        const float edge = title ? (511 - 4 * (y-333) + 66*terrain(x*.015f,y*.018f))
            : (259 + 15*std::sin(x*.007f + theme) + 35*terrain(x*.015f, y*.023f));
        const bool ground = title ? (x > edge && y > 320 + std::sin(x*.014f)*25) : (y > edge);
        if (ground) {
            const Color earth = theme==3 || theme==5 || theme==6 ? Color{70,50,52,255}
                : theme>=9 ? Color{68,77,61,255} : theme>6 ? Color{38,62,73,255} : Color{51,61,60,255};
            color = blend(earth, {21,34,41,255}, .54f * depth + (low-.4f)*.7f);
            const float stratum = terrain(x*.03f + y*.006f,y*.077f);
            color = blend(color, dusk[theme], std::max(0.f,stratum-.49f)*.37f);
            if (!title) {
                // Project broken courses of paving into the foreground. Offset alternate rows.
                const float perspective=std::max(.18f,(y-horizon)/180);
                const float row=9.f/perspective;
                const float slab=(x-480)/(105*perspective)+.5f*(static_cast<int>(row)%2)
                    +.07f*stratum;
                const float along=slab-std::floor(slab), across=row-std::floor(row);
                const float wear=terrain(x*.011f+theme,y*.032f);
                const float block=random(static_cast<int>(std::floor(slab)),static_cast<int>(row)+theme*17);
                const float masonry=ivory ? .84f : forge ? .68f : deep ? .61f : .45f;
                color=blend(color,dusk[theme],masonry*block*.24f);
                if (along<.024f || across<.056f) color=blend(color,ink,masonry*(.55f+wear*.4f));
                else if (along<.043f || across<.105f) color=blend(color,dusk[theme],masonry*wear*.65f);
                // Shallow pools break up the stonework and catch the light across the arena.
                const float pool=std::clamp((wear+.25f*low-.64f)*7,0.f,1.f);
                const Color reflection=blend(zenith[theme],dusk[theme],.34f+.40f*ripple);
                color=blend(color,reflection,pool*.83f);
                const float gleam=std::max(0.f,1-std::abs(x-lightX)/(110+190*depth));
                color=blend(color,skyLight,pool*gleam*std::max(0.f,ripple-.48f)*.94f);
            }
            if (grain > .95f) color = blend(color, dusk[theme], .22f);
        }
    }
    return blend(color, ink, std::pow(std::abs(x-width*.51f)/(width*.62f), 3)*.26f + grain*.045f);
}

SDL_Texture* backdrop(SDL_Renderer* r, int slot) {
    constexpr int w = width/2, h = height/2;
    std::vector<Uint32> pixels(w*h);
    auto* format = SDL_AllocFormat(SDL_PIXELFORMAT_RGBA8888);
    if (!format) return nullptr;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const auto c = slot >= firstChartTexture ? chartPixel(x,y,slot-firstChartTexture) : landscapePixel(x,y,slot);
            pixels[y*w+x] = SDL_MapRGBA(format, c.r, c.g, c.b, c.a);
        }
    }
    SDL_FreeFormat(format);
    auto* texture = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (texture && SDL_UpdateTexture(texture, nullptr, pixels.data(), w * sizeof(Uint32)) < 0) {
        SDL_DestroyTexture(texture);
        return nullptr;
    }
    return texture;
}

void lighthouse(const Canvas& cv, float x, float y, float scale, bool lit) {
    const auto v = [=](float a, float b) { return Vec{x+a*scale, y+b*scale}; };
    if (lit) {
        cv.polygon({v(0,-153),v(-400,-207),v(-400,-118)}, alpha(amber, 13));
        cv.polygon({v(0,-153),v(241,-208),v(241,-109)}, alpha(amber, 10));
        for (int i = 11; i > 0; --i) cv.disk(v(0,-153), (3+i*5.f)*scale, (3+i*5.f)*scale, alpha(amber, 5));
    }
    const Color stone{31,47,53,255}, shade{15,27,36,255};
    cv.polygon({v(-24,0),v(-16,-139),v(17,-139),v(28,0)}, stone);
    cv.polygon({v(-3,-138),v(17,-139),v(28,0),v(4,0)}, shade);
    cv.polygon({v(-21,-136),v(-21,-171),v(23,-171),v(23,-136)}, shade);
    cv.polygon({v(-27,-171),v(1,-194),v(28,-171)}, stone);
    cv.segment(v(1,-193),v(1,-202),2*scale,moss);
    for (int i = -15; i <= 12; i += 13) cv.rect(x+i*scale,y-166*scale,8*scale,23*scale,lit ? amber : Color{67,88,93,255});
    cv.segment(v(-26,-137),v(26,-137),3*scale,moss);
    cv.segment(v(-21,-34),v(23,-34),2*scale,stone);
    cv.rect(x-9*scale, y-112*scale, 5*scale, 15*scale, lit ? alpha(amber,180) : shade);
    cv.rect(x-6*scale, y-64*scale, 5*scale, 14*scale, shade);
    cv.polygon({v(-36,4),v(-18,-5),v(28,-6),v(45,4)}, shade);
}

void reeds(const Canvas& cv, Vec ground, float size, int seed) {
    for (int i = 0; i < 13; ++i) {
        const float x = ground.x + (random(seed,i) -.5f) * 55 * size;
        const float sway = (random(seed+41,i)-.5f)*29*size;
        const float h = (9+random(seed+1,i)*27)*size;
        const Color plant = blend(ink, moss, random(i,seed+7)*.33f);
        cv.line({x,ground.y}, {x+sway*.52f,ground.y-h*.55f}, plant);
        cv.line({x+sway*.52f,ground.y-h*.55f}, {x+sway,ground.y-h}, plant);
    }
}

void stoneArch(const Canvas& cv, Vec spring, float radius, Color stone, Color rim) {
    // Voussoirs follow the curve, with the opening left clear for the sky behind.
    for (int i=0;i<11;++i) {
        const auto point=[&](float angle,float r) {
            return spring+Vec{std::cos(angle)*r,-std::sin(angle)*r*1.14f};
        };
        const float a=i*pi/11+.012f, b=(i+1)*pi/11-.012f;
        const float outer=radius+(i==5 ? 13.f : 9.f);
        const Vec a0=point(a,radius), b0=point(b,radius), a1=point(a,outer), b1=point(b,outer);
        const auto face=blend(stone,rim,.14f+.16f*std::sin(a));
        cv.facet(a1,b1,a0,face,rim,stone);
        cv.facet(b1,b0,a0,rim,stone,stone);
        cv.line(a0,b0,alpha(rim,129));
    }
}

void scenery(const Canvas& cv, int theme) {
    if (theme == 0) {
        cv.polygon({{626,221},{672,247},{820,242},{883,205},{872,250},{814,271},{689,264}}, Color{23,40,45,255});
        cv.segment({757,247},{748,132},6,Color{28,44,48,255});
        cv.segment({747,139},{824,233},1,moss);
        cv.segment({747,152},{668,233},1,rule);
        cv.polygon({{754,148},{768,200},{792,205},{764,214}}, Color{59,77,74,255});
        cv.segment({707,164},{787,146},4,{51,49,49,255});
        cv.facet({709,165},{747,157},{700,198},{154,128,105,255},{104,93,85,255},{66,68,67,255});
        cv.facet({747,157},{734,202},{700,198},{104,93,85,255},{78,77,75,255},{66,68,67,255});
        cv.facet({753,156},{783,149},{789,187},{150,121,99,255},{107,91,84,255},{80,76,71,255});
        cv.facet({753,156},{789,187},{766,181},{150,121,99,255},{80,76,71,255},{98,88,79,255});
        for (int i=0;i<7;++i) {
            const float t=i/7.f;
            cv.line({749+6*t,153+83*t},{749+67*t,153+82*t},alpha(muted,117));
        }
        cv.line({747,136},{814,237},rule);
        cv.segment({675,246},{821,240},3,{118,102,83,255});
        for (int i=0;i<6;++i) cv.rect(707+i*17,251-i*.6f,6,3,{105,106,88,255});
        for (int i=0;i<8;i++) cv.line({671.f+i*16,249.f},{700.f+i*17,259.f},Color{64,75,68,255});
    } else if (theme == 1) {
        for (int i=0;i<9;i++) {
            const Vec root{58.f+i*110.f,250.f-random(i,118)*22};
            const Vec crown{root.x+(random(i,120)-.5f)*66,root.y-77-random(i,119)*60};
            const auto branch=Color{27,41,49,255};
            cv.segment(root,crown,9,branch);
            cv.segment({root.x,root.y-44},{root.x-37,root.y-91},4,branch);
            cv.segment({root.x-37,root.y-91},{root.x-44,root.y-110},2,branch);
            cv.segment({root.x,root.y-50},{root.x+40,root.y-90},4,branch);
            cv.segment({root.x+24,root.y-74},{root.x+21,root.y-104},2,branch);
            for (int j=0;j<7;++j) {
                const float f=j/6.f;
                const Vec twig=root+Vec{-45+f*84,-100+25*std::sin(f*pi)};
                const Vec tip=twig+Vec{-8,15+24*random(j,i+91)};
                cv.facet(twig,twig+Vec{6,-4},tip,{68,78,79,255},branch,{45,61,65,255});
                cv.line(twig+Vec{4,0},tip+Vec{3,5},alpha(moss,86));
            }
        }
    } else if (theme == 2) {
        const Color stone{37,58,56,255};
        for (int i=0;i<3;++i) stoneArch(cv,{433.f+i*71,211},30,stone,{99,119,99,255});
        for (int i=0;i<7;i++) {
            const float x=385.f+i*71, y=182.f+random(i,32)*31;
            cv.polygon({{x,y},{x+12,y-11},{x+30,y-7},{x+33,252},{x,253}},stone);
            for (int j=0;j<4;j++) cv.line({x,y+j*13},{x+31,y+j*13-3},alpha(moss,68));
        }
        cv.segment({389,185},{624,185},9,stone);
    } else if (theme==3) {
        lighthouse(cv, 744, 247, .79f, false);
        cv.polygon({{589,250},{640,205},{779,220},{872,197},{909,214},{940,252}},Color{27,44,49,255});
        for (int i=0;i<7;i++) {
            const float x=656.f+i*35;
            cv.segment({x,218},{x+18,249},2,rule);
        }
    } else if (theme==5 || theme==6) {
        const Color iron{44,33,40,255};
        for (int i=0;i<6;i++) {
            const float x=77+i*159.f, y=theme==6 ? 92.f : 139+random(i,581)*52;
            if (i<5) {
                const Vec hearth{x+79,232};
                const Color brick{75,55,54,255};
                cv.polygon({{x+17,249},{x+21,214},{x+42,209},{x+50,194},{x+104,194},{x+116,216},{x+139,216},{x+145,249}},brick);
                cv.disk(hearth,20,27,{160,83,54,255});
                cv.disk(hearth+Vec{0,3},14,20,{233,140,68,255});
                for (int j=-2;j<=2;++j) cv.segment(hearth+Vec{j*6.f,-18},hearth+Vec{j*6.f,15},2,iron);
                stoneArch(cv,hearth,21,brick,{142,91,66,255});
                cv.rect(x+47,246,64,3,iron);
                cv.facet({x+65,252},{x+94,252},{x+53,277},alpha(amber,76),alpha(coral,50),alpha(amber,0));
            }
            cv.polygon({{x-19,245},{x-13,y+15},{x+8,y},{x+23,y+16},{x+20,248}},iron);
            cv.segment({x-8,y+18},{x-10,230},2,alpha(amber,91));
            cv.segment({x-11,y+17},{x+17,y+17},3,rule);
            if (i<5) {
                cv.segment({x+18,y+47},{x+139,y+54},6,iron);
                cv.segment({x+20,y+48},{x+140,y+53},1,alpha(amber,132));
            }
        }
        for (int i=0;i<27;i++) {
            const float x=24+random(i,512)*900,y=105+random(i,513)*126;
            cv.rect(x,y,1+random(i,52)*3,1,alpha(amber,100+i%4*25));
        }
    } else if (theme>=9) {
        const Color pillar{71,75,60,255}, stone{119,121,94,255};
        const Color seam{52,62,49,255};
        for (int i=0;i<8;i++) {
            const float x=48+i*131.f, y=116+random(i,593)*43;
            if (i<7 && i!=3) stoneArch(cv,{x+64,175},56,pillar,{151,145,106,255});
            cv.polygon({{x-18,y+12},{x-13,y},{x+12,y+7},{x+22,242},{x-23,242}},pillar);
            cv.polygon({{x-16,y+14},{x-7,y+6},{x-7,237},{x-21,237}},stone);
            for (int j=0;j<4;j++) cv.line({x-20,y+20+j*29.f},{x+14,y+23+j*29.f},seam);
            cv.rect(x-28,239,58,8,stone);
            for (int j=-1;j<=1;++j) cv.segment({x+j*8.f,y+18},{x+j*10.f,234},2,alpha(seam,174));
            cv.rect(x-22,y+7,42,6,stone);
            cv.line({x-22,y+7},{x+19,y+7},{163,157,120,255});
            if (i%2==0) {
                cv.disk({x+64,191},9,10,seam);
                cv.segment({x+64,200},{x+60,233},15,pillar);
                cv.rect(x+45,230,31,13,seam);
            }
        }
        if (theme==10) {
            for (int i=0;i<3;i++) cv.disk({748,147},31+i*11.f,31+i*11.f,alpha(amber,88-i*18),false);
            cv.diamond({748,147},14,alpha(teal,206));
        }
    } else {
        const Color drowned{22,40,56,255};
        for (int i=0;i<9;i++) {
            const float x=35+i*108.f,y=236-random(i,549)*103;
            cv.polygon({{x-20,252},{x-17,y+15},{x,y},{x+19,y+15},{x+25,252}},drowned);
            if (i<8) stoneArch(cv,{x+54,229},41,drowned,{58,99,108,255});
            cv.facet({x,y+5},{x+11,y+17},{x,y+42},{153,207,187,255},{52,110,125,255},{37,62,81,255});
            cv.facet({x,y+5},{x,y+42},{x-9,y+20},{153,207,187,255},{37,62,81,255},{82,154,151,255});
            cv.line({x-12,y+19},{x-16,238},alpha(teal,94));
            cv.diamond({x+2,y+25},4,alpha(teal,167));
            cv.segment({x+21,y+59},{x+76,y+72},3,alpha(moss,74));
        }
        if (theme==8) {
            cv.disk({745,152},43,43,alpha(teal,105),false);
            cv.disk({745,152},33,33,alpha(teal,69),false);
            cv.diamond({745,152},15,alpha(teal,97));
        }
    }
    for (int i=0;i<23;i++) {
        const Vec point{15.f+i*43.f, i%3==0 ? 460.f+random(i,9)*35 : 229.f+random(i,10)*20};
        reeds(cv, point, .42f+random(i,99)*.51f, i+theme*23);
    }
    for (int i=0;i<80;i++) {
        const float x=random(i,theme+561)*width, y=267+random(i,theme+910)*183;
        cv.line({x,y},{x+2+random(i,501)*10,y+1},alpha(moss,28));
    }
    // Frame the playable floor with near-bank silhouettes inside the outer margins.
    const bool hot=theme==5 || theme==6;
    const bool deep=theme==7 || theme==8;
    const Color rock=hot ? Color{64,43,49,255} : deep ? Color{28,54,67,255} : Color{44,56,56,255};
    const Color edge=hot ? Color{144,94,71,255} : deep ? Color{86,144,148,255} : Color{111,119,99,255};
    for (int bank=0;bank<2;++bank) {
        const auto shore=[&](float x,float y) { return Vec{bank ? width-x : x,y}; };
        for (int i=0;i<9;++i) {
            const float distance=random(i,theme+bank*29+634);
            const float x=distance*79-9, y=400+i*8.f+random(i,bank+15)*8;
            const float span=9+random(i+bank,614)*17, h=span*(.32f+random(i,theme+111)*.43f);
            const Vec left=shore(x-span,y), ridge=shore(x-span*.25f,y-h);
            const Vec right=shore(x+span,y-h*.27f), foot=shore(x+span*.43f,y+4);
            cv.facet(left,ridge,foot,rock,edge,ink);
            cv.facet(ridge,right,foot,edge,rock,ink);
            cv.line(left,ridge,alpha(edge,143));
        }
        if (hot || theme<=3) {
            Vec last{};
            for (int i=0;i<3;++i) {
                const float x=-12+i*37.f, y=428+i*8.f;
                const Vec head=shore(x,y-38+i*4.f);
                cv.segment(shore(x+2,y+5),head,9-i,ink);
                cv.segment(shore(x-2,y+1),head,3,rock);
                cv.line(head,head+Vec{4,1},edge);
                if (i>0) {
                    const Vec sag=(last+head)*.5f+Vec{0,6};
                    cv.segment(last,sag,2,rock);
                    cv.segment(sag,head,2,rock);
                }
                last=head;
            }
        } else {
            for (int i=0;i<8;++i) {
                const Vec root=shore(32,432+i%3*3.f);
                const Vec tip=shore(-14+i*10.f,392+16*random(i,theme+bank));
                const Vec rib=(root+tip)*.5f+Vec{5,-2};
                cv.facet(tip,rib,root,edge,rock,ink);
                cv.line(tip,root,alpha(edge,95));
            }
        }
    }
    cv.line({0,462},{960,462},alpha(ink,140));
}

void bar(const Canvas& cv, Vec point, float width, float ratio, Color fill, float height = 9) {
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

const char* enemyName(EnemyType value) {
    constexpr std::array<const char*,8> names{
        "RIFT RAKER", "SHELL BULWARK", "SALT WISP", "DROWNED KEEPER", "IRON REGENT", "THE TIDEHEART", "MEDUSA", "STORM DRAKE"
    };
    return names[static_cast<int>(value)];
}

constexpr Color outline{12,18,26,255};
constexpr Color blood{185,26,48,255};
constexpr Color bloodDark{82,13,28,255};
constexpr Color bone{220,198,153,255};

struct Costume {
    Color cloth, shade, plate, edge, accent;
    float scale;
};

constexpr std::array<Costume,8> costumes{{
    {{45,115,119,255},{26,58,70,255},{119,147,145,255},{202,218,191,255},{248,177,91,255},1.13f},
    {{135,65,68,255},{73,38,54,255},{162,108,102,255},{227,169,135,255},{242,117,91,255},1.06f},
    {{94,87,68,255},{56,49,44,255},{150,135,103,255},{215,192,137,255},{231,133,83,255},1.22f},
    {{66,96,116,255},{38,55,80,255},{99,151,154,255},{176,236,217,255},{103,233,206,255},1.02f},
    {{96,53,76,255},{48,35,55,255},{131,114,112,255},{209,177,151,255},{244,105,107,255},1.39f},
    {{103,55,35,255},{50,33,29,255},{121,91,64,255},{232,157,94,255},{255,109,66,255},1.53f},
    {{48,87,115,255},{32,35,68,255},{97,146,153,255},{184,227,217,255},{94,248,199,255},1.48f},
    {{77,113,67,255},{37,52,42,255},{140,151,98,255},{218,204,147,255},{215,246,112,255},1.38f},
}};
constexpr int drakeStyle=1+static_cast<int>(EnemyType::Drake);
constexpr int princessStyle=drakeStyle+1;
constexpr int wardenStyle=princessStyle+1;
constexpr int wizardStyle=wardenStyle+1;
constexpr int sorceressStyle=wizardStyle+1;
constexpr Costume princessCostume{
    {166,51,85,255}, {65,34,65,255}, {181,147,177,255}, {244,218,217,255}, {255,199,105,255}, 1.10f
};
constexpr Costume wardenCostume{
    {43,73,112,255}, {29,36,64,255}, {137,167,196,255}, {216,244,249,255}, {157,216,253,255}, 1.53f
};

constexpr Costume wizardCostume{
    {57,83,128,255}, {31,39,73,255}, {120,154,180,255}, {191,221,219,255}, {142,208,255,255}, 1.12f
};
constexpr Costume sorceressCostume{
    {145,47,63,255}, {65,26,47,255}, {196,117,91,255}, {246,180,140,255}, {255,153,103,255}, 1.08f
};
constexpr std::array playerStyles{0,princessStyle,wizardStyle,sorceressStyle};
constexpr std::array characterNames{"KNIGHT","WAR PRINCESS","WIZARD","SORCERESS"};

int playerStyle(Character character) { return playerStyles[static_cast<std::size_t>(character)]; }

Vec interpolate(Vec a, Vec b, float t) { return a + (b-a)*t; }

float ease(float progress) {
    const float t=std::clamp(progress,0.f,1.f);
    return t*t*(3-2*t);
}

struct Pose {
    Vec hand{20,-39};
    float bend=0, drop=0, blade=-.83f;
};

Pose blendPose(const Pose& a, const Pose& b, float t) {
    return {interpolate(a.hand,b.hand,t),a.bend+(b.bend-a.bend)*t,a.drop+(b.drop-a.drop)*t,
            a.blade+(b.blade-a.blade)*t};
}

Pose pose(const Fighter& fighter, float stride, int style) {
    Pose p;
    p.hand.x-=stride*.37f;
    p.hand.y+=stride*.1f;
    p.bend=fighter.pace*4;
    const Pose enemyCoil=style==1 ? Pose{{-22,-30},-12,16,-2.62f}
        : style==3 ? Pose{{-10,-49},-7,-11,-1.62f}
        : style==7 ? Pose{{-23,-65},-16,-5,-2.91f}
        : Pose{{-18,-71},-12,9,-2.78f};
    const Pose enemyHit=style==1 ? Pose{{46,-34},22,14,.08f}
        : style==3 ? Pose{{44,-51},13,4,.02f}
        : style==7 ? Pose{{44,-43},19,8,.44f}
        : Pose{{38,-35},13,10,.64f};
    if (fighter.action==Action::Idle && fighter.shieldRaise>0) {
        const float rebound=fighter.shieldImpact;
        return blendPose(p,{{10-6*rebound,-47},-5-8*rebound,5+5*rebound,-1.32f},ease(fighter.shieldRaise));
    }
    switch (fighter.action) {
    case Action::Light:
    case Action::Heavy:
    case Action::Crosscut:
    case Action::Finisher: {
        const auto& attack=*attackProfile(fighter.action);
        const bool reverse=fighter.action==Action::Crosscut;
        const bool finisher=fighter.action==Action::Finisher;
        const float start=attack.impact*(attack.heavy ? .69f : .49f);
        const Vec coil=reverse ? Vec{-9,-27} : Vec{-13,finisher ? -85.f : attack.heavy ? -70.f : -49.f};
        const Vec end=reverse ? Vec{41,-54} : Vec{finisher ? 53.f : attack.heavy ? 48.f : 34.f,attack.heavy ? -33.f : -43.f};
        const Pose anticipation{coil,-(attack.heavy ? 14.f : 8.f),attack.heavy ? 7.f : 3.f,reverse ? 2.65f : -2.83f};
        const Pose contact{end,attack.heavy ? 18.f : 11.f,attack.heavy ? 11.f : 4.f,
                           reverse ? -1.32f : finisher ? .91f : .42f};
        const float reachEnd=attack.impact+.018f;
        if (fighter.timer<start) return blendPose(p,anticipation,ease(fighter.timer/start));
        if (fighter.timer<attack.activeEnd)
            return blendPose(anticipation,contact,ease((fighter.timer-start)/(reachEnd-start)));
        return blendPose(contact,p,ease((fighter.timer-attack.activeEnd)/(attack.recovery-attack.activeEnd)));
    }
    case Action::Lunge: {
        const auto& attack=*attackProfile(fighter.action);
        const Pose coil{{0,-42},-9,9,-.15f}, thrust{{57,-47},25,10,-.04f};
        const float start=attack.impact*.64f;
        if (fighter.timer<start) return blendPose(p,coil,ease(fighter.timer/start));
        if (fighter.timer<attack.activeEnd)
            return blendPose(coil,thrust,ease((fighter.timer-start)/(attack.impact+.014f-start)));
        return blendPose(thrust,p,ease((fighter.timer-attack.activeEnd)/(attack.recovery-attack.activeEnd)));
    }
    case Action::Windup: {
        return blendPose(p,enemyCoil,ease(fighter.windup));
    }
    case Action::Strike: {
        return blendPose(enemyCoil,enemyHit,ease(.64f+fighter.timer/.14f));
    }
    case Action::Recover: {
        return fighter.previousAction==Action::Strike
            ? blendPose(enemyHit,p,ease(fighter.timer/.36f)) : p;
    }
    case Action::Dodge: {
        const float tuck=std::sin(pi*std::clamp(fighter.timer/.25f,0.f,1.f));
        return blendPose(p,{{10,-27},20,26,-.37f},tuck);
    }
    case Action::Stagger:
        return blendPose({{8,-27},-23,13,-1.65f},p,ease(fighter.timer/.29f));
    default:
        return p;
    }
}

void stains(const Canvas& cv, const Battle& battle) {
    for (const auto& stain : battle.stains) {
        const Vec p=stain.position;
        const float r=stain.size;
        cv.disk(p,r,r*.44f,alpha(bloodDark,205));
        cv.disk(p+Vec{1,-1},r*.77f,r*.28f,alpha(blood,124));
        for (int i=0;i<5 && r>7;i++) {
            const float u=random(i,static_cast<int>(stain.pattern & 0x7fffffffu));
            const Vec fleck=p+Vec{(u-.5f)*r*3, (random(i+7,static_cast<int>(stain.pattern & 0xffffu))-.5f)*r};
            cv.disk(fleck,1+u*3,1+u,alpha(bloodDark,185));
        }
    }
}

void debris(const Canvas& cv, const Battle& battle, bool gore) {
    for (const auto& part : battle.particles) {
        if (!gore && (part.kind==Debris::Head || part.kind==Debris::Gore || part.kind==Debris::Blood)) continue;
        const Vec ground=part.position;
        const Vec p=ground+Vec{0,-std::max(0.f,part.lift)};
        const float r=part.size;
        const float fade=std::min(1.f,(part.lifetime-part.age)*4);
        const Vec twist{std::cos(part.age*part.spin),std::sin(part.age*part.spin)};
        const Vec cross{-twist.y,twist.x};
        switch (part.kind) {
        case Debris::Head:
            cv.disk(ground,8,3,alpha(outline,145));
            cv.polygon({p+twist*r,p+cross*r,p-twist*r,p-cross*r},alpha(bloodDark,static_cast<Uint8>(255*fade)));
            cv.disk(p+twist*2,r*.76f,r*.65f,bone);
            cv.segment(p-cross*2,p+twist*5-cross*2,2,outline);
            cv.line(p-twist*4,p+cross*6,blood);
            break;
        case Debris::Gore:
            cv.polygon({p+twist*r,p+cross*r*.72f,p-twist*r*.66f,p-cross*r*.62f},bloodDark);
            cv.segment(p-twist*r*.42f,p+twist*r*.62f,2,blood);
            break;
        case Debris::Blood: {
            const Vec trail=unit(part.velocity+Vec{0,-part.rise*.62f});
            cv.segment(p-trail*r*2.7f,p,r,alpha(blood,static_cast<Uint8>(255*fade)));
            cv.rect(p.x-1,p.y-1,2,2,{230,60,74,255});
            break;
        }
        case Debris::Spark:
            cv.segment(p,p-unit(part.velocity)*r*3.5f,1.8f,alpha(amber,static_cast<Uint8>(235*fade)));
            cv.rect(p.x-1,p.y-1,2,2,alpha(cream,static_cast<Uint8>(255*fade)));
            break;
        case Debris::Brine:
            cv.diamond(p,r,alpha(teal,static_cast<Uint8>(180*fade)));
            break;
        case Debris::Shell:
            cv.polygon({p+twist*r,p+cross*r,p-twist*r},alpha(costumes[2].edge,static_cast<Uint8>(232*fade)));
            break;
        case Debris::Dust: {
            const float progress=part.age/part.lifetime;
            const float radius=r*(.70f+.95f*progress);
            const Color tint=sites[battle.node].region==1 ? amber : muted;
            cv.disk(p,radius,radius*.48f,alpha(tint,static_cast<Uint8>(99*(1-progress))));
            cv.disk(p+Vec{radius*.42f,-radius*.21f},radius*.57f,radius*.37f,
                    alpha(cream,static_cast<Uint8>(51*(1-progress))));
            break;
        }
        }
    }
}

void slash(const Canvas& cv, const Fighter& fighter, bool player) {
    const auto* attack=attackProfile(fighter.action);
    const bool heavy=attack && attack->heavy;
    const bool enemyStrike=fighter.action==Action::Strike;
    if (!attack && !enemyStrike) return;
    const float since=fighter.timer-(attack ? attack->impact : .014f);
    if (since<0 || since>.15f) return;
    const float length=(attack ? attack->reach-9.f : 82.f)+(fighter.charged ? 9.f : 0.f);
    const float angle=static_cast<float>(std::atan2(static_cast<double>(fighter.aim.y),fighter.aim.x));
    const auto at=[&](float a,float r) {
        return fighter.position+Vec{std::cos(a)*r,-32+std::sin(a)*r*.57f};
    };
    const float active=attack ? attack->activeEnd-attack->impact : .032f;
    const float fade=1-ease((since-active)/(.15f-active));
    const Color hue=fighter.charged ? teal : fighter.action==Action::Finisher ? amber : player ? cream : coral;
    if (fighter.action==Action::Lunge) {
        const Vec tip=at(angle,length);
        const Vec side{-std::sin(angle),std::cos(angle)*.57f};
        const float spread=10*fade;
        const Vec origin=at(angle,18);
        cv.polygon({origin+side*spread,tip,origin-side*spread},alpha(hue,static_cast<Uint8>(125*fade)));
        cv.segment(origin,tip,2,alpha(hue,static_cast<Uint8>(236*fade)));
        cv.segment(interpolate(origin,tip,.54f),tip,1,alpha(cream,static_cast<Uint8>(237*fade)));
        return;
    }
    const bool wide=fighter.action==Action::Crosscut || fighter.action==Action::Finisher;
    const float step=wide ? .18f : .133f;
    for (int i=0;i<14;i++) {
        const float a=angle-step*7+i*step;
        const float r=length-9.f*std::abs(i-7)/7;
        const float thickness=(heavy ? 16.f : 10.f)*std::sin((i+1)*pi/15)*fade;
        const auto edge=alpha(hue,static_cast<Uint8>(218*fade));
        if (heavy) {
            const float echoRadius=r-thickness-6.f;
            cv.line(at(a-.12f,echoRadius),at(a+step-.12f,echoRadius),
                    alpha(hue,static_cast<Uint8>(94*fade*std::sin((i+1)*pi/15))));
        }
        cv.polygon({at(a,r-thickness),at(a,r),at(a+step,r),at(a+step,r-thickness*.85f)},
                   alpha(hue,static_cast<Uint8>(83*fade)));
        cv.polygon({at(a,r-thickness*.46f),at(a,r),at(a+step,r),at(a+step,r-thickness*.40f)},
                   alpha(hue,static_cast<Uint8>(77*fade)));
        cv.segment(at(a,r),at(a+step,r),2.f,edge);
        const float shine=std::max(0.f,1-std::abs(i-(4+since*34))/4);
        cv.line(at(a,r-1),at(a+step,r-1),alpha(cream,static_cast<Uint8>(184*fade*shine)));
    }
}

void warningArc(const Canvas& cv, const Fighter& actor) {
    if (actor.action!=Action::Windup || actor.health<=0) return;
    const float half=std::acos(actor.warningCone), reach=actor.warningReach;
    const float charge=ease(actor.windup);
    const Color hot=blend(coral,{255,226,153,255},charge);
    const Vec origin=actor.position, side{-actor.aim.y,actor.aim.x};
    const auto radial=[&](float a) { return actor.aim*std::cos(a)+side*std::sin(a); };
    const float sweep=reach*(.16f+.84f*charge);
    Vec prior=radial(-half);
    for (int i=1;i<=24;++i) {
        const Vec dir=radial(half*(i/12.f-1));
        const Vec left=origin+prior*reach, right=origin+dir*reach;
        cv.facet(origin,left,right,alpha(coral,11),alpha(coral,65),alpha(coral,65));
        cv.segment(left,right,4,alpha(ink,204));
        cv.segment(left,right,1.8f,hot);
        cv.polygon({origin+prior*(sweep-5),origin+prior*sweep,origin+dir*sweep,origin+dir*(sweep-5)},
                   alpha(hot,static_cast<Uint8>(82+102*charge)));
        if (i%4==0 && i<24) cv.segment(right,origin+dir*(reach-(i==12 ? 10 : 5)),2,hot);
        prior=dir;
    }
    for (float a : {-half,half}) cv.segment(origin,origin+radial(a)*reach,1.7f,coral);
}

void attackCrest(const Canvas& cv, Vec p, float progress) {
    p.y=std::max(108.f,p.y);
    const Color rim=blend(coral,cream,ease(progress));
    cv.diamond(p,14,alpha(coral,46));
    cv.diamond(p,11,rim);
    cv.diamond(p,9,ink);
    cv.polygon({p+Vec{-2,-6},p+Vec{2,-6},p+Vec{1,2},p+Vec{-1,2}},cream);
    cv.diamond(p+Vec{0,5},1.6f,rim);
    for (float side : {-1.f,1.f}) {
        const Vec tip=p+Vec{side*(11+7*(1-progress)),0};
        cv.facet(tip,tip+Vec{side*5,-3},tip+Vec{side*5,3},cream,alpha(coral,50),alpha(coral,50));
    }
}

constexpr Color fireRed{240,68,31,255};
constexpr Color fireGold{255,161,53,255};
constexpr Color fireCore{255,234,159,255};
constexpr Color gazeJade{179,232,99,255};
constexpr Color currentBlue{114,215,223,255};
constexpr Color floodBlue{113,212,225,255};

void fireReflection(const Canvas& cv, const Surge& surge) {
    const float elapsed=surge.age-surge.warning();
    if (elapsed<0 || (surge.kind!=TerrainHazard::Fire && surge.kind!=TerrainHazard::Cinders)) return;
    const float glow=1-ease(elapsed/Surge::afterglow);
    const auto warm=[&](float strength) { return alpha(fireGold,static_cast<Uint8>(strength*glow)); };
    if (surge.kind==TerrainHazard::Cinders) {
        const float reach=surge.radius*1.35f;
        const auto rim=[&](int i) {
            const float a=i*2*pi/32;
            return surge.position+Vec{std::cos(a),std::sin(a)}*reach;
        };
        for (int i=0;i<32;++i)
            cv.facet(surge.position,rim(i),rim(i+1),warm(92),warm(0),warm(0));
        return;
    }

    const Vec side{-surge.aim.y,surge.aim.x};
    const auto at=[&](float along,float across) { return surge.position+surge.aim*along+side*across; };
    const float spread=surge.radius+35.f;
    for (float distance=0;distance<1100;distance+=44) {
        const float next=distance+44;
        const auto shine=[&](float x) {
            const float shimmer=.85f+.15f*std::sin(x*.057f-elapsed*29);
            return warm(141*shimmer*ease((x+22)/95));
        };
        const auto front=shine(distance), back=shine(next);
        for (float edge : {-spread,spread}) {
            cv.facet(at(distance,0),at(next,0),at(next,edge),front,back,warm(0));
            cv.facet(at(distance,0),at(next,edge),at(distance,edge),front,warm(0),warm(0));
        }
    }
}

void fireLane(const Canvas& cv, const Surge& fire) {
    const bool lit=fire.age>=fire.warning();
    const float warning=std::min(fire.age/fire.warning(),1.f);
    const Vec side{-fire.aim.y,fire.aim.x};
    const auto at=[&](float x,float y) { return fire.position+fire.aim*x+side*y; };
    const float radius=fire.radius;
    cv.polygon({at(0,-radius),at(1100,-radius),at(1100,radius),at(0,radius)},alpha(fireRed,lit ? 72 : 40));
    for (float edge : {-radius,radius}) {
        cv.segment(at(0,edge),at(1100,edge),5,alpha(ink,218));
        cv.segment(at(0,edge),at(1100,edge),lit ? 3.f : 2.f,lit ? fireCore : fireGold);
    }
    if (lit) return;
    const float charge=ease(warning);
    for (float x=8+std::fmod(fire.age*95,56.f);x<1080;x+=56) {
        for (float sign : {-1.f,1.f}) {
            const float edge=sign*(radius-2);
            cv.facet(at(x,edge),at(x+24,edge),at(x+12,edge*(.68f-.36f*charge)),
                     alpha(fireRed,50),fireGold,alpha(fireCore,184));
        }
        cv.facet(at(x+7,-2),at(x+20,0),at(x+7,2),alpha(coral,55),fireCore,alpha(coral,55));
    }
}

void gazeLane(const Canvas& cv, const Surge& surge) {
    constexpr Color jade=gazeJade, gold{248,234,157,255};
    const bool live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning());
    const Vec side{-surge.aim.y,surge.aim.x};
    const auto at=[&](float x,float y) { return surge.position+surge.aim*x+side*y; };
    const float r=surge.radius;
    cv.polygon({at(0,-r),at(1100,-r),at(1100,r),at(0,r)},alpha(jade,live ? 94 : 39));
    for (float edge : {-r,r}) {
        cv.segment(at(0,edge),at(1100,edge),5,alpha(ink,218));
        cv.segment(at(0,edge),at(1100,edge),live ? 3.f : 2.f,live ? gold : jade);
        cv.line(at(0,edge*.90f),at(1100,edge*.90f),alpha(gold,122));
    }
    if (live) {
        cv.segment(at(0,0),at(1100,0),12,alpha(jade,161));
        cv.segment(at(0,0),at(1100,0),3,gold);
    }
    // The eyelids open along the beam as the gaze charges.
    for (float x=68;x<1080;x+=102) {
        const float h=4+charge*11;
        for (float sign : {-1.f,1.f}) {
            const Vec lid=at(x,sign*h);
            cv.facet(at(x-24,0),lid,at(x+24,0),alpha(jade,91),alpha(ink,222),alpha(jade,91));
            cv.segment(at(x-24,0),lid,1.8f,jade);
            cv.segment(lid,at(x+24,0),1.8f,jade);
        }
        cv.polygon({at(x,-h*.83f),at(x+3,0),at(x,h*.83f),at(x-3,0)},gold);
    }
}

void currentLane(const Canvas& cv, const Surge& surge) {
    const bool live=surge.age>=surge.warning();
    const float charge=ease(surge.age/surge.warning()), r=surge.radius;
    const Color crest=blend(currentBlue,cream,charge*.8f);
    const auto at=[&](float along,float across) {
        return surge.vertical ? Vec{surge.position.x+across,247+along} : Vec{106+along,surge.position.y+across};
    };
    const float span=surge.vertical ? 197.f : 748.f;
    cv.polygon({at(0,-r),at(span,-r),at(span,r),at(0,r)},alpha(teal,live ? 89 : 39));
    for (float sign : {-1.f,1.f}) {
        const float edge=sign*r;
        cv.segment(at(0,edge),at(span,edge),5,alpha(ink,218));
        cv.segment(at(0,edge),at(span,edge),live ? 3.f : 2.f,live ? cream : currentBlue);
        cv.line(at(0,edge*(.23f+.77f*charge)),at(span,edge*(.23f+.77f*charge)),alpha(cream,162));
    }
    cv.line(at(0,-r),at(0,r),crest);
    cv.line(at(span,-r),at(span,r),crest);
    // Crests travel along the current while the outer banks stay fixed.
    for (float x=std::fmod(surge.age*72,44.f);x+17<span;x+=44) {
        for (float side : {-1.f,1.f}) {
            const float y=side*r*.50f;
            cv.facet(at(x,y-7),at(x+17,y),at(x+8,y+1),alpha(teal,61),crest,alpha(teal,149));
            cv.line(at(x+17,y),at(x+3,y+6),alpha(crest,195));
        }
    }
}

void surgeRing(const Canvas& cv, const Surge& surge) {
    const bool cinders=surge.kind==TerrainHazard::Cinders;
    const bool live=surge.age>=surge.warning();
    const float progress=ease(surge.age/surge.warning());
    const float burst=ease((surge.age-surge.warning())/Surge::afterglow);
    const float r=surge.radius;
    const Color hue=cinders ? fireGold : floodBlue;
    const Color rim=blend(hue,cream,.72f*progress);
    const Vec center=surge.position;
    cv.disk(center,r,r,alpha(hue,live ? 67 : 28));
    cv.disk(center,r+1,r+1,alpha(ink,209),false);
    cv.disk(center,r,r,live ? cream : rim,false);
    cv.disk(center,r-1,r-1,live ? rim : hue,false);
    cv.disk(center,r-3,r-3,alpha(hue,148),false);
    const float sweep=r*(live ? 1-.67f*burst : .12f+.88f*progress);
    cv.disk(center,sweep,sweep,alpha(rim,static_cast<Uint8>(190-130*burst)),false);
    for (int i=0;i<8;++i) {
        const float a=i*pi/4;
        const Vec dir{std::cos(a),std::sin(a)}, side{-dir.y,dir.x};
        const Vec tip=center+dir*(r-8);
        cv.facet(tip,center+dir*(r-1)+side*3,center+dir*(r-1)-side*3,cream,hue,alpha(hue,75));
    }
    if (cinders) {
        if (!live) {
            const Vec head=center+Vec{20,-80}*(1-progress);
            const Vec tail=head+Vec{11,-33}*(.45f+.55f*progress);
            cv.facet(tail,head+Vec{-5,1},head+Vec{5,0},alpha(coral,0),fireGold,fireRed);
            cv.facet(interpolate(tail,head,.36f),head+Vec{-2,1},head+Vec{2,2},alpha(fireGold,72),cream,fireCore);
            cv.diamond(head,3.8f,fireCore);
        }
        for (int i=0;i<7;++i) {
            const float a=i*2*pi/7+.32f;
            const Vec dir{std::cos(a),std::sin(a)};
            const Vec target=center+dir*(r*(live ? .16f+.64f*burst : .49f-.27f*progress));
            const Vec ember=target+Vec{8,-27}*(1-progress);
            cv.facet(ember+Vec{-2,1},ember+Vec{2,1},ember+Vec{6,-14},hue,cream,alpha(coral,8));
            cv.diamond(ember,2+progress,fireCore);
        }
    } else {
        for (int i=0;i<3;++i) {
            Vec previous=center;
            for (int j=0;j<=10;++j) {
                const float t=j/10.f, a=i*(2*pi/3)+progress*1.6f+t*1.8f;
                const Vec end=center+Vec{std::cos(a),std::sin(a)}*(r*(.16f+.53f*t));
                if (j>0) cv.segment(previous,end,1+2*t,alpha(rim,static_cast<Uint8>(60+140*t)));
                previous=end;
            }
        }
        if (live) {
            const float height=std::sin(pi*burst);
            for (int i=0;i<9;++i) {
                const Vec dir{std::cos(i*2*pi/9),std::sin(i*2*pi/9)};
                const Vec base=center+dir*r*(.30f+burst*.42f);
                const Vec tip=base+dir*(10*height)+Vec{0,-height*(16+14*random(i,813))};
                cv.facet(base+Vec{-4,0},base+Vec{4,0},tip,alpha(hue,25),alpha(hue,97),alpha(cream,219));
                cv.diamond(tip+Vec{0,-3}*height,2*height,rim);
            }
        }
    }
}

void fireBreath(const Canvas& cv, const Surge& fire, Vec mouth) {
    const Vec side{-fire.aim.y,fire.aim.x};
    if (fire.age<fire.warning()) {
        const float charge=ease(fire.age/fire.warning());
        cv.disk(mouth,9+charge*15,7+charge*11,alpha(fireRed,static_cast<Uint8>(126*charge)));
        cv.disk(mouth,4+charge*6,3+charge*4,alpha(fireGold,static_cast<Uint8>(225*charge)));
        for (int i=0;i<8;i++) {
            const float t=std::fmod(fire.age*(1+random(i,406))+random(i,410),1.f);
            const Vec spark=mouth+fire.aim*(10+22*t)+side*((random(i,422)-.5f)*13*t)+Vec{0,-12*t};
            cv.diamond(spark,1.4f+charge*1.6f,alpha(fireGold,static_cast<Uint8>(220*charge*(1-t))));
        }
        return;
    }
    const float time=fire.age-fire.warning();
    const float fade=1-ease((time-.17f)/(Surge::afterglow-.17f));
    const Vec fromGround=mouth-fire.position;
    const float lead=fromGround.x*fire.aim.x+fromGround.y*fire.aim.y;
    const Vec lift=fromGround-fire.aim*lead;
    const auto at=[&](float x,float y) {
        // The airborne jet bends into the lane marked on the ground.
        const float curl=std::sin(x*.029f-time*21)*5*ease(x/145)*fade;
        return fire.position+fire.aim*(lead+x)+side*(y+curl)+lift*(1-ease(x/182));
    };
    const auto plume=[&](float x) {
        const float swell=.85f+.15f*std::sin(x*.057f-time*29);
        return (5+fire.radius*.70f*ease(x/130)*swell)*(.55f+.45f*fade);
    };
    constexpr float step=20;
    for (float x=0;x<1100;x+=step) {
        const float a=plume(x), b=plume(x+step);
        cv.polygon({at(x,-a),at(x+step,-b),at(x+step,b),at(x,a)},alpha(fireRed,static_cast<Uint8>(189*fade)));
        cv.polygon({at(x,-a*.45f),at(x+step,-b*.45f),at(x+step,b*.45f),at(x,a*.45f)},
                   alpha(fireGold,static_cast<Uint8>(240*fade)));
        cv.polygon({at(x,-a*.26f),at(x+step*.45f,-b*.25f),at(x+step*1.8f,0),at(x+step*.26f,a*.24f)},
                   alpha(fireCore,static_cast<Uint8>(223*fade)));
    }
    for (int i=0;i<72;i++) {
        const float x=8+std::fmod(random(i,530)*1100+time*(620+random(i,531)*730),1100.f);
        const float y=(random(i,544)-.5f)*plume(x)*2.65f;
        const float length=14+random(i,550)*40;
        const Vec base=at(x,y);
        const Vec tip=at(x+length,y*.68f)+Vec{0,-random(i,551)*12};
        cv.polygon({base-side*4,base+side*5,tip},alpha(i%3==0 ? fireCore : fireGold,static_cast<Uint8>(222*fade)));
        if (i%2==0) cv.diamond(tip+Vec{0,-8*random(i,521)},1.4f+random(i,522)*2.5f,alpha(amber,static_cast<Uint8>(214*fade)));
    }
}

void drake(const Canvas& cv, const Fighter& actor, const Surge* fire, bool showHealth) {
    const bool dead=actor.health<=0;
    const float fall=dead ? ease(actor.fall/.43f) : 0;
    const float face=actor.facing.x<0 ? -1.f : 1.f;
    const float pulse=std::sin(actor.gait*.74f)*(1-fall);
    const float stride=actor.pace*std::cos(actor.gait)*(1-fall);
    const float charge=fire ? ease(fire->age/fire->warning()) : 0;
    const bool flying=airborne(actor.action);
    const float liftOff=actor.action==Action::Takeoff ? ease(actor.timer/DrakeDive::tracking) : 0;
    const float descent=actor.action==Action::Dive ? ease((actor.timer/DrakeDive::warning-.55f)/.45f) : 0;
    const float bound=actor.action==Action::Landed ? std::clamp((actor.timer-DrakeDive::recovery
        +DrakeDive::leapBack)/DrakeDive::leapBack,0.f,1.f) : 0;
    const float altitude=62*(actor.action==Action::Dive ? 1-descent : liftOff)+21*std::sin(pi*bound);
    const float wingbeat=flying ? 29*std::sin(actor.timer*15)*altitude/62 : 0;
    const float flap=wingbeat+(1-fall)*(pulse*(5+14*actor.pace)+13*charge);
    float lean=0, lift=0, jaw=2;
    if (flying) {
        lean=descent*17;
        lift=-8*liftOff+13*descent;
        jaw=4+6*descent;
    } else if (actor.action==Action::Landed) {
        lift=9*(1-ease(actor.timer/DrakeDive::recovery));
        lean=12;
    } else if (fire) {
        const float shot=ease((fire->age-fire->warning()+.035f)/.075f);
        const float falloff=ease((fire->age-fire->warning()-.18f)/.27f);
        lean=(-11*charge+27*shot)*(1-falloff);
        lift=(-9*charge+8*shot)*(1-falloff);
        jaw=2+(8*charge+9*shot)*(1-falloff);
    } else if (actor.action==Action::Strike) {
        const float hit=ease(.45f+actor.timer/.085f);
        lean=-10+26*hit;
        jaw=3+9*hit;
    } else if (actor.action==Action::Windup) {
        lean=-10*ease(actor.windup);
        lift=-6*ease(actor.windup);
    } else if (actor.action==Action::Recover && actor.previousAction==Action::Strike) {
        const float remaining=1-ease(actor.timer/.38f);
        lean=16*remaining;
        jaw=2+10*remaining;
    }
    const float bob=-3.7f*std::abs(std::sin(actor.gait))*actor.pace+1.6f*pulse;
    const auto joint=[&](float x,float y) {
        const float weight=std::clamp((-y-8)/55,0.f,1.f);
        return actor.position+Vec{(x+17*fall)*face,y*(1-fall*.77f)+bob*weight-altitude};
    };
    const auto head=[&](float x,float y) { return joint(x+lean,y+lift); };
    const auto lit=[&](Color color) { return impactLight(blend(color,cream,std::min(.28f,actor.flash)),actor); };
    const Color hide=lit({45,83,98,255}), scale=lit({68,117,131,255}), edge{141,187,172,255};
    const Color shadow{27,49,65,255}, bone{177,180,143,255};

    const Vec groundShadow=joint(-11,3)+Vec{0,altitude};
    cv.disk(groundShadow,88-altitude*.53f,17,alpha(outline,89));
    cv.disk(groundShadow,73-altitude*.53f,10,alpha(outline,170));
    Vec tail=joint(-29,-40);
    for (int i=1;i<=7;++i) {
        const float t=i/7.f;
        const float curl=std::sin(actor.gait*.74f-i*.61f)*(1-fall);
        const Vec tip=joint(-29-14.4f*i,-39+24*t-19*t*t*t+curl*(3+11*t));
        const float thickness=17-13*t;
        cv.segment(tail,tip,thickness+3,outline);
        cv.segment(tail,tip,thickness,hide);
        cv.segment(interpolate(tail,tip,.23f)+Vec{0,-2},tip+Vec{0,-2},thickness*.42f,scale);
        if (i>1) cv.polygon({tail+Vec{-3*face,1},tail+Vec{-8*face,-10+t*3},tip+Vec{4*face,2}},edge);
        tail=tip;
    }
    cv.polygon({tail+Vec{7*face,1},tail+Vec{-12*face,-12},tail+Vec{-6*face,2},tail+Vec{-14*face,8}},outline);
    cv.polygon({tail+Vec{4*face,0},tail+Vec{-9*face,-8},tail+Vec{-6*face,3}},edge);
    for (int i=0;i<4;i++) {
        const float x=-74-i*11.f, y=-34+i*2.f+5*pulse;
        cv.polygon({joint(x+6,y),joint(x-3,y-9+i),joint(x-7,y+3)},edge);
    }

    const auto wing=[&](Vec root, Vec wrist, const std::array<Vec,4>& tips, Color membrane, Color rib) {
        cv.polygon({root,wrist,tips.front()},membrane);
        for (std::size_t i=0;i+1<tips.size();i++) {
            const Vec notch=interpolate(tips[i],tips[i+1],.53f)+Vec{11*face,-11}*(1-fall);
            const Color tint=blend(membrane,shadow,static_cast<float>(i)*.16f);
            const auto inner=blend(tint,Color{144,181,165,255},.56f);
            cv.facet(wrist,tips[i],notch,inner,tint,blend(tint,shadow,.45f));
            cv.facet(wrist,notch,tips[i+1],inner,blend(tint,shadow,.45f),blend(tint,rib,.42f));
            const Vec marking=interpolate(wrist,notch,.67f);
            cv.facet(interpolate(wrist,tips[i],.58f),marking,interpolate(wrist,tips[i+1],.58f),
                     alpha(edge,36),alpha(edge,163),alpha(edge,22));
            cv.line(tips[i],notch,outline);
            cv.line(notch,tips[i+1],outline);
        }
        cv.polygon({wrist,tips.back(),root},blend(membrane,shadow,.4f));
        for (std::size_t i=0;i<tips.size();++i) {
            const Vec tip=tips[i];
            const Vec knuckle=interpolate(wrist,tip,.53f)+Vec{2*face,-3*(1-fall)};
            cv.segment(wrist,knuckle,3.8f,outline);
            cv.segment(wrist,knuckle,2.4f,rib);
            cv.segment(knuckle,tip,1.8f,rib);
            if (i+1<tips.size()) {
                const Vec next=tips[i+1];
                cv.segment(knuckle,interpolate(tip,next,.29f),1.2f,alpha(rib,130));
                cv.line(interpolate(wrist,tip,.36f),interpolate(tip,next,.5f),alpha(rib,78));
            }
        }
        cv.segment(root,wrist,11,outline);
        cv.segment(root,wrist,6,rib);
    };
    wing(joint(10,-54),joint(40,-103+flap*.55f),
         {joint(39,-142+flap*.55f),joint(14,-119+flap*.45f),joint(-11,-102+flap*.28f),joint(-21,-77)},
         {43,57,79,255},{82,111,126,255});

    const auto leg=[&](float x,float weight,bool far) {
        const float z=far ? -7.f : 0.f;
        const Vec shoulder=joint(x,-42+z), knee=joint(x-13+weight*.4f,-20+z);
        const Vec foot=joint(x+9+weight,-3+z-std::max(0.f,weight*.35f));
        cv.segment(shoulder,knee,19,outline);
        cv.segment(knee,foot,14,outline);
        cv.segment(shoulder,knee,14,far ? shadow : hide);
        cv.segment(knee,foot,9,far ? hide : scale);
        for (int i=0;i<3;i++) {
            const Vec toe=foot+Vec{-3*face,i*2.f};
            cv.polygon({toe+Vec{0,-2},toe+Vec{(16-i*3.f)*face,2},toe+Vec{2*face,5}},far ? scale : bone);
        }
    };
    leg(-31,stride*16,true);
    leg(16,-stride*18,true);
    cv.polygon({joint(-55,-43),joint(-40,-63),joint(-10,-72),joint(25,-63),head(53,-51),
                joint(26,-28),joint(-7,-22),joint(-46,-27)},outline);
    cv.polygon({joint(-50,-43),joint(-35,-60),joint(-10,-67),joint(23,-59),head(47,-49),
                joint(23,-33),joint(-8,-27),joint(-42,-30)},hide);
    cv.polygon({joint(-47,-38),joint(-14,-50),joint(29,-55),joint(22,-34),joint(-8,-27),joint(-39,-30)},scale);
    for (int i=0;i<6;i++) {
        const float x=-47+i*12.f, y=-59-8*std::sin(i*.57f);
        cv.polygon({joint(x,y),joint(x-9,y-12+i*.6f),joint(x+8,y+2)},edge);
        cv.segment(joint(x+4,-48),joint(x-3,-31+i*.25f),3,hide);
    }
    for (int i=0;i<7;++i) {
        const float x=-36+i*8.f, y=-34-3*std::sin(i*.67f);
        cv.polygon({joint(x-5,y-5),joint(x+1,y-7),joint(x+5,y-2),joint(x+1,y+1)},hide);
        cv.line(joint(x-4,y-5),joint(x+1,y-7),edge);
    }
    leg(-35,-stride*18,false);
    leg(20,stride*21,false);
    wing(joint(17,-60),joint(-23,-109-flap),
         {joint(-101,-130-flap),joint(-105,-83-flap*.76f),joint(-70,-55-flap*.40f),joint(-27,-50)},
         {87,71,109,255},scale);
    cv.polygon({joint(-23,-110-flap),joint(-33,-122-flap),joint(-13,-107-flap)},edge);

    cv.polygon({joint(15,-35),joint(21,-62),head(42,-83),head(65,-77),head(61,-57),joint(31,-32)},outline);
    cv.polygon({joint(20,-40),joint(26,-61),head(44,-79),head(60,-75),head(56,-58),joint(30,-37)},scale);
    for (int i=0;i<3;i++) cv.segment(head(42+i*5.f,-72-i*4.f),joint(30+i*4.f,-52+i*3.f),3,hide);
    if (fire && fire->age>=fire->warning()) fireBreath(cv,*fire,head(87,-65));
    cv.polygon({head(52,-80),head(40,-102),head(61,-92),head(69,-82)},outline);
    cv.polygon({head(53,-83),head(43,-100),head(65,-87)},bone);
    cv.polygon({head(46,-74),head(60,-91),head(80,-83),head(98,-73),head(95,-64),head(73,-62),head(53,-59)},outline);
    cv.polygon({head(51,-74),head(61,-86),head(77,-79),head(93,-73),head(91,-68),head(72,-66),head(55,-64)},hide);
    cv.polygon({head(57,-76),head(67,-84),head(84,-77),head(69,-74)},scale);
    cv.polygon({head(53,-66),head(69,-63+jaw),head(86,-65+jaw),head(91,-68+jaw),
                head(84,-59+jaw),head(65,-56+jaw)},outline);
    cv.segment(head(62,-59+jaw),head(85,-62+jaw),3,scale);
    cv.polygon({head(74,-66),head(79,-67),head(77,-62+std::min(jaw,6.f))},bone);
    cv.polygon({head(86,-68),head(91,-69),head(88,-65+std::min(jaw,5.f))},bone);
    cv.segment(head(66,-77),head(76,-77),3,fire ? fireCore : amber);
    cv.line(head(70,-81),head(81,-78),edge);
    cv.line(head(77,-75),head(87,-73),scale);
    cv.disk(head(72,-77),1.35f,1.35f,fire ? cream : outline);
    cv.disk(head(88,-73),2,2,outline);
    if (fire && fire->age<fire->warning()) fireBreath(cv,*fire,head(95,-67));
    if (!dead && actor.action==Action::Windup) attackCrest(cv,head(63,-111),actor.windup);
    if (!dead && showHealth) bar(cv,{actor.position.x-47,actor.position.y+16},94,actor.health/actor.maxHealth,coral,4);
}

void caster(const Canvas& cv, const Fighter& actor, Character character, float size) {
    const bool wizard=character==Character::Wizard;
    const auto& c=wizard ? wizardCostume : sorceressCostume;
    const float scale=c.scale*size;
    const float side=actor.facing.x<0 ? -1.f : 1.f;
    const float collapse=actor.health<=0 ? ease(actor.fall/.43f) : 0;
    const float roll=actor.action==Action::Dodge ? ease(actor.timer/.25f) : 0;
    const float turn=side*(roll*2*pi-collapse*1.52f);
    const float cs=std::cos(turn), sn=std::sin(turn);
    const float stride=actor.pace*std::cos(actor.gait);
    const float bob=2*std::sin(actor.gait*.63f)-2*std::abs(stride);
    const auto* attack=attackProfile(actor.action,character);
    const float charge=attack ? ease(actor.timer/attack->impact) : 0;
    const float release=attack && actor.timer>=attack->impact
        ? 1-ease((actor.timer-attack->impact)/(attack->recovery-attack->impact)) : 0;
    const float guard=ease(actor.shieldRaise);
    const float bend=actor.flash*actor.recoil.x*side*29+actor.pace*5-charge*5+release*14;
    const Vec base=actor.position+Vec{-side*25*collapse,scale*(-29+17*collapse)};
    const auto at=[&](float x,float y) {
        const float u=side*(x+bend*std::clamp(-y/85.f,0.f,1.f))*scale;
        const float v=(y+29+bob)*scale;
        return base+Vec{u*cs-v*sn,u*sn+v*cs};
    };
    const auto lit=[&](Color color) { return impactLight(blend(color,cream,actor.flash*1.55f),actor); };
    const auto seam=[&](Vec a,Vec b,float width,Color color) { cv.segment(a,b,width*scale,lit(color)); };
    const float hem=std::sin(actor.gait*.83f)*3+stride*7;
    cv.disk(actor.position+Vec{0,3},33*scale,8*scale,alpha(outline,153));
    for (float foot : {-1.f,1.f}) {
        const Vec ankle=at(foot*(10+stride*12),-3);
        cv.segment(at(foot*8,-29),ankle,9*scale,outline);
        cv.segment(ankle,ankle+Vec{side*7*scale,0},7*scale,lit(c.shade));
    }

    const Vec collar=at(-4,-69), leftHem=at(-32-hem,-15), rightHem=at(21-hem,-13);
    cv.polygon({at(-20,-69),at(15,-67),at(11,-44),rightHem,at(-1-hem,-6),leftHem,at(-18,-45)},outline);
    cv.polygon({at(-18,-67),at(13,-65),at(8,-43),at(17-hem,-15),at(-1-hem,-9),at(-28-hem,-16),at(-15,-45)},lit(c.cloth));
    cv.facet(collar,at(-28-hem,-16),at(-8-hem,-12),lit(c.shade),lit(c.shade),lit(c.plate));
    cv.facet(collar,at(8,-43),at(17-hem,-15),lit(c.plate),lit(c.cloth),lit(c.shade));
    seam(at(-28-hem,-16),at(-1-hem,-9),1.5f,c.plate);
    seam(at(-1-hem,-9),at(17-hem,-15),1.5f,c.plate);
    seam(at(-15,-44),at(9,-43),3,c.shade);
    cv.diamond(at(1,-44),3.7f*scale,c.accent);
    seam(collar,at(1,-47),1.4f,c.edge);

    if (wizard) {
        cv.polygon({at(-15,-92),at(12,-94),at(17,-80),at(9,-70),at(-9,-70)},outline);
        cv.polygon({at(-10,-91),at(10,-92),at(14,-80),at(6,-76),at(-7,-78)},lit(bone));
        cv.polygon({at(-8,-81),at(4,-81),at(15,-82),at(14,-71),at(6,-62),at(-7,-73)},lit(c.edge));
        seam(at(-3,-75),at(5,-66),1.8f,c.plate);
        seam(at(8,-85),at(11,-85),1.4f,outline);
        cv.polygon({at(-26,-89),at(-14,-95),at(-11,-111),at(4,-123),at(3,-106),
                    at(15,-95),at(27,-91),at(14,-86),at(-13,-85)},outline);
        cv.polygon({at(-12,-94),at(-9,-109),at(2,-120),at(0,-105),at(12,-94)},lit(c.cloth));
        cv.facet(at(-9,-109),at(2,-120),at(0,-98),lit(c.plate),lit(c.edge),lit(c.cloth));
        seam(at(-23,-89),at(24,-91),3,c.plate);
        seam(at(-11,-96),at(11,-97),2,c.accent);
    } else {
        cv.polygon({at(-16,-83),at(-10,-99),at(6,-105),at(21,-90),at(17,-75),
                    at(21,-62),at(6,-67),at(-12,-64),at(-22,-59)},outline);
        cv.polygon({at(-14,-83),at(-7,-97),at(5,-101),at(18,-89),at(13,-76),
                    at(17,-66),at(5,-70),at(-9,-67),at(-18,-64)},lit(c.shade));
        cv.facet(at(-9,-89),at(-18,-67),at(-3,-73),lit(c.plate),lit(c.cloth),lit(c.shade));
        cv.polygon({at(-3,-90),at(11,-92),at(13,-85),at(16,-81),at(10,-78),at(6,-72),at(-4,-77)},lit(bone));
        cv.polygon({at(-16,-86),at(-21,-98),at(-7,-93),at(-4,-108),at(4,-96),
                    at(13,-106),at(12,-94),at(17,-91),at(3,-91)},lit(c.plate));
        seam(at(-15,-87),at(13,-92),2,c.edge);
        cv.diamond(at(4,-94),3.8f*scale,c.accent);
        seam(at(9,-84),at(12,-84),1.5f,outline);
        cv.diamond(at(-3,-75),2.3f*scale,c.accent);
    }

    const Vec hand=at(23-guard*10-charge*8+release*21,-41-guard*13-charge*12+release*4);
    const Vec elbow=at(15+release*6,-46);
    seam(at(8,-63),elbow,13,outline);
    seam(elbow,hand,11,outline);
    seam(at(8,-62),elbow,9,c.cloth);
    seam(elbow,hand,7,c.plate);
    cv.disk(hand,4*scale,4*scale,lit(bone));
    Vec focus;
    if (wizard) {
        const Vec axis=unit(at(17+release*33,-100+release*31)-at(16,-42));
        focus=hand+axis*(53*scale);
        const Vec end=hand-axis*(36*scale);
        seam(end,focus,6,outline);
        seam(end,focus,3,c.plate);
        cv.diamond(focus,9*scale,outline);
        cv.diamond(focus,6.6f*scale,c.accent);
        cv.diamond(focus+Vec{-side*1.5f,-2}*scale,2.4f*scale,cream);
    } else {
        focus=hand+(at(14,-10)-at(0,0));
        const float r=(5+charge*6+release*4)*scale;
        cv.disk(focus,r+4,r+4,alpha(c.accent,62));
        cv.diamond(focus,r,lit(c.accent));
        cv.diamond(focus,r*.42f,cream);
        for (int i=0;i<3;i++) {
            const float a=actor.gait+i*2*pi/3;
            cv.diamond(focus+Vec{std::cos(a),std::sin(a)}*(r+5),1.5f*scale,c.accent);
        }
    }
    if (guard>0) {
        const Vec ward=at(28,-44);
        const float radius=(13+guard*14)*scale;
        const Uint8 glow=static_cast<Uint8>(guard*(actor.guard==1 || actor.shieldImpact>0 ? 245 : 155));
        cv.disk(ward,radius*.7f,radius,alpha(c.accent,glow/4));
        cv.disk(ward,radius*.7f,radius,alpha(c.accent,glow),false);
        for (int i=0;i<6;i++) {
            const float a=i*pi/3;
            cv.diamond(ward+Vec{std::cos(a)*.7f,std::sin(a)}*radius,2.2f*scale,alpha(c.edge,glow));
        }
    }
    if (attack && actor.timer<attack->impact)
        cv.disk(focus,10+charge*8,10+charge*8,alpha(c.accent,static_cast<Uint8>(80+charge*100)),false);
}

void spell(const Canvas& cv, const Battle& battle) {
    if (!castsSpells(battle.character)) return;
    const auto& player=battle.player;
    const auto* attack=attackProfile(player.action,battle.character);
    if (!attack || player.timer>=attack->activeEnd+.12f) return;
    const Vec origin=player.position, dir=player.aim, side{-dir.y,dir.x};
    const bool released=player.timer>=attack->impact;
    const float flare=released ? 1-ease((player.timer-attack->impact)/(attack->activeEnd+.12f-attack->impact)) : 0;
    const float charge=ease(player.timer/attack->impact);
    const auto opacity=[&](float strength) { return static_cast<Uint8>(strength*(released ? flare : charge)); };
    if (battle.character==Character::Wizard) {
        const auto color=wizardCostume.accent;
        const Vec end=origin+dir*attack->reach;
        cv.segment(origin,end,attack->laneWidth*2,alpha(color,opacity(released ? 55 : 26)));
        for (float edge : {-1.f,1.f}) {
            const Vec offset=side*(edge*attack->laneWidth);
            cv.line(origin+offset,end+offset,alpha(color,opacity(released ? 145 : 73)));
        }
        if (!released) return;

        const int strands=attack->heavy || player.action==Action::Crosscut ? 3 : 1;
        for (int j=0;j<strands;j++) {
            Vec previous=origin+Vec{0,-39};
            const float width=j==0 ? (attack->heavy ? 8.f : 5.f) : 2.f;
            for (int i=1;i<=9;i++) {
                const float t=i/9.f;
                const float zigzag=(i==9 ? 0.f : random(i+j*9,74)-.5f)*attack->laneWidth;
                const Vec next=origin+(end-origin)*t+Vec{0,-39}+side*(zigzag*(attack->heavy ? 1.f : .35f)+(j%2 ? -1 : 1)*j*4*t);
                cv.segment(previous,next,width+7,alpha(color,opacity(95)));
                cv.segment(previous,next,width,alpha(j==0 ? cream : color,opacity(242)));
                if (!attack->heavy) cv.diamond(next,3.8f*flare,alpha(color,opacity(231)));
                previous=next;
            }
        }
        return;
    }

    const auto color=sorceressCostume.accent;
    const float halfArc=attack->heavy ? pi : std::acos(attack->cone);
    const int steps=attack->heavy ? 32 : 16;
    Vec previous=origin+dir*(std::cos(-halfArc)*attack->reach)+side*(std::sin(-halfArc)*attack->reach);
    for (int i=1;i<=steps;i++) {
        const float a=-halfArc+2*halfArc*i/steps;
        const Vec radial=dir*std::cos(a)+side*std::sin(a);
        const Vec edge=origin+radial*attack->reach;
        cv.facet(origin,previous,edge,alpha(color,0),alpha(color,opacity(released ? 90 : 30)),alpha(color,opacity(released ? 90 : 30)));
        cv.line(previous,edge,alpha(color,opacity(released ? 220 : 105)));
        if (released) {
            const Vec flame=origin+radial*(attack->reach*(.52f+.44f*random(i,63)));
            const Vec tip=flame+radial*(flare*12)+Vec{0,-flare*(20+42*random(i,52))};
            cv.facet(flame-side*8,tip,flame+side*7,alpha(coral,opacity(205)),alpha(color,0),alpha(color,opacity(222)));
            cv.facet(flame-side*3,tip+Vec{0,8},flame+side*3,alpha(color,opacity(235)),
                     alpha(amber,opacity(102)),alpha(cream,opacity(194)));
        }
        previous=edge;
    }
}

void figure(const Canvas& cv, const Fighter& actor, int style, bool gore, float size=1.f, bool showHealth=true) {
    if (style==wizardStyle || style==sorceressStyle) {
        caster(cv,actor,style==wizardStyle ? Character::Wizard : Character::Sorceress,size);
        return;
    }
    const bool princess=style==princessStyle;
    const bool knight=style==0, raker=style==1, bulwark=style==2, wisp=style==3;
    const bool drowned=style==4, regent=style==5, tideheart=style==6, warden=style==wardenStyle;
    const bool keeper=drowned || tideheart, shell=bulwark || regent || warden, player=knight || princess;
    const bool gorgon=style==7;
    const bool dead=actor.health<=0;
    const bool warning=actor.action==Action::Windup && !dead;
    const float collapse=dead ? ease(actor.fall/.43f) : 0;
    const auto& c=princess ? princessCostume : warden ? wardenCostume : costumes[style];
    const float scale=c.scale*size;
    const float front=actor.facing.x<0 ? -1.f : 1.f;
    const float pace=actor.pace*(1-collapse);
    const float stride=pace*std::cos(actor.gait);
    const float floatHeight=wisp ? 15+6*std::sin(actor.gait*.66f) : 0;
    const auto p=pose(actor,stride*25,style);
    const float bounce=-pace*std::abs(std::sin(actor.gait))*3.6f+(1-pace)*std::sin(actor.gait*.63f)*2.1f;
    const float fallSide=std::abs(actor.recoil.x)>.1f ? std::copysign(1.f,actor.recoil.x) : -front;
    const bool rolling=!dead && actor.action==Action::Dodge;
    const float roll=rolling ? ease(actor.timer/.25f) : 0;
    const float rollSide=std::abs(actor.aim.x)>.1f ? std::copysign(1.f,actor.aim.x) : front;
    const float turn=fallSide*collapse*1.48f+rollSide*roll*2*pi;
    const float cs=std::cos(turn), sn=std::sin(turn);
    const Vec base=actor.position+Vec{18*collapse*fallSide,-32*scale+24*collapse};
    const auto joint=[&](float x,float y) {
        const float a=x*front*scale;
        const float b=(y+32-floatHeight*(1-collapse))*scale;
        return base+Vec{a*cs-b*sn,a*sn+b*cs};
    };
    const float lift=(p.drop+bounce)*(1-collapse)+std::sin(pi*collapse)*10;
    const float lean=(p.bend+actor.recoil.x*front*actor.flash*35)*(1-collapse)+(raker ? 7.f : 0.f);
    const auto top=[&](float x,float y) { return joint(x+lean,y+lift); };
    const auto lit=[&](Color color) {
        if (dead && actor.death==Death::Burn) return blend(color,outline,.64f);
        return impactLight(blend(color,cream,std::min(.34f,actor.flash*1.1f)),actor);
    };
    const auto limb=[&](Vec from,Vec bend,Vec end,float width) {
        cv.segment(from,bend,width+3,outline); cv.segment(bend,end,width+3,outline);
        cv.segment(from,bend,width,lit(c.shade)); cv.segment(bend,end,width-2,lit(c.cloth));
        cv.segment(interpolate(from,bend,.19f),interpolate(from,bend,.79f),width*.29f,lit(c.cloth));
        cv.disk(bend,width*.25f,width*.25f,lit(c.plate));
        cv.segment(interpolate(bend,end,.25f),interpolate(bend,end,.69f),width*.25f,lit(c.plate));
    };
    if (rolling) {
        for (int i=3;i>0;i--)
            cv.disk(actor.position-actor.aim*(i*16.f)+Vec{0,3},27-i*4.f,5,alpha(moss,27-i*4));
    }
    const Vec shadow=actor.position+Vec{19*collapse*fallSide,3};
    cv.disk(shadow,35*scale+14*collapse,10*scale,alpha(outline,68));
    cv.disk(shadow,27*scale+14*collapse,6*scale,alpha(outline,wisp ? 112 : 174));
    if (dead && wisp && collapse>.78f) {
        cv.disk(actor.position,20,6,alpha(c.accent,65),false);
        return;
    }
    const float clothPhase=actor.gait*1.28f;
    const float flutter=(6*std::sin(clothPhase)+9*pace+.38f*p.bend)*(1-collapse);
    // Taper the free hem and carry a travelling fold out from the fixed clasp.
    const auto streamer=[&](Vec clasp,float reach,float drop,float breadth,float phase,Color silk,Color trim) {
        Vec upper=top(clasp.x,clasp.y), lower=top(clasp.x,clasp.y+breadth*.35f);
        for (int i=1;i<=9;++i) {
            const float t=i/9.f;
            const float sway=std::sin(clothPhase*.68f+phase-6*t)*t*(4+5*pace)*(1-collapse);
            const float x=clasp.x-(reach+pace*6)*t;
            const float y=clasp.y+drop*t-std::sin(t*pi)*8+sway;
            const Vec high=top(x,y), low=top(x+2*t,y+breadth*(1-t)*(.4f+std::sin(t*pi)));
            const auto ridge=lit(blend(silk,trim,.21f+.14f*std::sin(phase+t*8)));
            const auto fold=lit(blend(silk,outline,.44f));
            cv.facet(upper,high,lower,ridge,ridge,fold);
            cv.facet(high,low,lower,ridge,fold,fold);
            cv.line(upper,high,alpha(trim,185));
            upper=high;
            lower=low;
        }
    };
    const bool headVisible=!gore || !dead || actor.death!=Death::Cleave;
    if (knight && headVisible) {
        streamer({-2,-83},41,10,9,.4f,{27,130,131,255},c.edge);
        streamer({-3,-82},31,17,7,1.8f,c.cloth,c.accent);
    } else if (princess) {
        streamer({-13,-58},45,22,17,.4f,c.cloth,c.accent);
        streamer({-13,-57},43,36,12,2.1f,{119,45,91,255},c.edge);
    } else if (wisp) {
        for (int i=0;i<3;++i)
            streamer({-7.f,-69.f+10*i},34+i*4.f,20+i*4.f,7,.9f*i,c.cloth,c.accent);
    } else if (raker) {
        for (int i=0;i<5;++i) {
            const float y=-74+i*6.f;
            const Vec root=top(-9,y), barb=top(-24-i*2.f,y-10+flutter*.26f);
            cv.facet(root,barb,top(-14,y+11),c.edge,c.accent,lit(c.shade));
            cv.line(root,barb,lit(c.edge));
        }
    } else if (warden || regent || keeper) {
        streamer({-17,-65},41,30,19,1.7f,c.shade,c.plate);
        streamer({-16,-62},31,41,12,.3f,c.cloth,c.edge);
    }
    if (gorgon && headVisible) {
        // A flared cobra hood frames the moving snakes without covering the face.
        for (float side : {-1.f,1.f}) {
            const Vec crown=top(2,-81), lip=top(2+side*23,-77), cheek=top(2+side*27,-65);
            const Vec clasp=top(1,-41);
            cv.facet(crown,lip,clasp,c.plate,lit(c.edge),c.shade);
            cv.facet(lip,cheek,clasp,lit(c.edge),c.cloth,c.shade);
            cv.segment(lip,cheek,1.4f*scale,c.accent);
            for (int j=0;j<3;++j) {
                const Vec scaleTip=top(2+side*(20-2*j),-70+6*j);
                cv.diamond(scaleTip,(3.4f-j*.4f)*scale,c.shade);
                cv.diamond(scaleTip,1.35f*scale,c.edge);
            }
        }
    }
    if (princess) {
        cv.polygon({top(-19,-56),top(3,-53),joint(7,-14),joint(-20-flutter,-6),joint(-36-flutter,-16)},outline);
        cv.polygon({top(-17,-54),top(0,-51),joint(3,-16),joint(-20-flutter,-9),joint(-32-flutter,-17)},lit(c.cloth));
        cv.polygon({top(-17,-54),top(-10,-52),joint(-12-flutter,-17),joint(-32-flutter,-17)},lit(c.shade));
        cv.segment(joint(-31-flutter,-17),joint(-20-flutter,-9),1.6f*scale,c.accent);
        cv.segment(joint(-20-flutter,-9),joint(3,-16),1.6f*scale,c.accent);
    } else if (knight) {
        const float tip=-43-flutter, hem=-14-3*std::cos(clothPhase)-2*pace;
        cv.polygon({top(-17,-60),top(3,-53),joint(-8,-26),joint(tip+19,hem-4),
                    joint(tip,hem),joint(tip+12,-35)},outline);
        cv.polygon({top(-17,-56),top(-3,-53),joint(-11,-28),joint(tip+18,hem-6),joint(tip+4,hem-4)},lit(c.cloth));
        cv.polygon({top(-16,-55),top(-9,-54),joint(tip+18,hem-6),joint(tip+4,hem-4)},lit(c.shade));
        cv.segment(joint(tip+6,hem-5),joint(tip+20,hem-7),1.6f*scale,lit(c.edge));
    } else if (keeper || wisp) {
        const float tail=wisp ? 7.f : keeper ? 14.f : 2.f;
        for (int i=0;i<3;i++) {
            const float x=-20+i*11.f, y=-11+i*3.f;
            cv.polygon({top(x,-56),top(x+14,-53),joint(x+9,y),joint(x-flutter*.84f,y+tail),
                        joint(x-11-flutter,y-12)},i%2==0 ? c.shade : c.cloth);
            cv.line(top(x+4,-50),joint(x-3-flutter*.7f,y+tail-4),alpha(c.edge,137));
        }
    }
    if (gorgon) {
        Vec previous=top(-7,-33);
        for (int i=1;i<=11;i++) {
            const float wave=std::sin(actor.gait*.92f-i*.61f)*(6+5*pace)*(1-collapse);
            const Vec end=joint(-5-i*5.45f,-27+i*2.85f+wave);
            const float width=24-i*1.82f;
            cv.segment(previous,end,width+3,outline);
            cv.segment(previous,end,width,lit(c.shade));
            cv.segment(previous,end,width*.78f,lit(c.cloth));
            const Vec along=unit(end-previous), across{-along.y,along.x};
            const Vec center=interpolate(previous,end,.53f);
            cv.segment(center-across*(width*.31f),center+across*(width*.11f),width*.22f,lit(c.plate));
            cv.line(center,center+across*(width*.31f),lit(c.edge));
            previous=end;
        }
    } else if (!wisp) {
        for (int i : {-1,1}) {
            const float open=std::abs(p.bend)*.29f;
            const float step=stride*(raker ? 24.f : shell ? 14.f : 20.f)*i;
            const float footLift=std::max(0.f,std::sin(actor.gait)*i)*(raker ? 13.f : 10.f)*pace;
            const float footX=i*(9+open)+step;
            const float footY=-footLift-std::max(0.f,p.drop-12)*.48f+i*1.5f-1.5f;
            const Vec foot=joint(footX,footY);
            const Vec knee=joint(footX*.72f+6+lean*.27f,-16+p.drop*.30f-footLift*.40f);
            const float armorWidth=(keeper || shell ? 11.f : 8.5f)*scale;
            limb(top(i*8-lean*.70f,-28),knee,foot,armorWidth);
            cv.segment(knee,interpolate(knee,foot,.68f),4.4f*scale,lit(i<0 ? c.cloth : c.plate));
            cv.diamond(knee,3.8f*scale,lit(i<0 ? c.plate : c.edge));
            cv.polygon({joint(footX-4,footY-3),joint(footX+4,footY-4),joint(footX+11,footY-1),
                        joint(footX+11,footY+3),joint(footX-5,footY+3)},outline);
            cv.segment(joint(footX-2,footY),joint(footX+8,footY+1),2.5f*scale,lit(i<0 ? c.cloth : c.plate));
        }
    } else {
        for (int i=0;i<5;i++) {
            const Vec root=top(-19+i*9.f,-40);
            const Vec tip=joint(-26+i*10.f+std::sin(actor.gait+i)*11,-8+i%2*13.f);
            cv.polygon({root,root+Vec{9*front,2},tip},alpha(c.cloth,204));
            cv.segment(interpolate(root,tip,.45f),tip,2*scale,alpha(c.edge,133));
        }
    }

    if (princess && headVisible) {
        const Vec braid=top(-19-flutter*.44f,-63);
        const Vec tail=top(-24-flutter*.9f,-42);
        cv.segment(top(-9,-75),braid,11*scale,outline);
        cv.segment(braid,tail,9*scale,outline);
        cv.segment(top(-10,-74),braid,7*scale,{94,53,53,255});
        cv.segment(braid,tail,5*scale,{127,69,55,255});
        for (int i=0;i<5;++i) {
            const Vec braidKnot=interpolate(braid,tail,(i+.5f)/5);
            cv.line(braidKnot+Vec{-2*front,-1}*scale,braidKnot+Vec{2*front,2}*scale,{174,108,66,255});
        }
        cv.diamond(tail,3*scale,c.accent);
    }
    if (bulwark) {
        cv.polygon({top(1,-73),top(-23,-75),top(-41,-55),top(-38,-31),top(-23,-19),top(-4,-25)},outline);
        cv.polygon({top(-3,-69),top(-22,-71),top(-36,-54),top(-33,-33),top(-22,-24),top(-7,-29)},lit(c.shade));
        for (int i=0;i<4;++i) {
            const float y=-67+i*10.f, edge=-22-11*std::sin((i+.4f)*.76f);
            cv.polygon({top(-9,y-6),top(edge,y-4),top(edge-4,y+1),top(edge+4,y+6),top(-11,y+3)},
                       lit(i%2==0 ? c.plate : c.cloth));
            cv.segment(top(edge-2,y),top(-12,y-4),1.4f*scale,lit(c.edge));
            cv.facet(top(edge-2,y+1),top(-13,y-4),top(edge+4,y+5),lit(c.edge),lit(c.plate),lit(c.shade));
            cv.line(top(edge+4,y),top(edge+9,y-2),lit(c.accent));
        }
    }
    if (princess) {
        cv.polygon({top(-20,-55),top(1,-64),top(19,-53),top(12,-36),top(18,-23),top(-19,-26),top(-13,-38)},outline);
        cv.facet(top(-16,-54),top(1,-60),top(-1,-39),lit(c.edge),lit(c.plate),lit(c.cloth));
        cv.facet(top(1,-60),top(15,-51),top(-1,-39),lit(c.plate),lit(c.edge),lit(c.shade));
        cv.polygon({top(-21,-54),top(-16,-62),top(-5,-56),top(-12,-47)},lit(c.plate));
        cv.polygon({top(8,-57),top(17,-57),top(23,-51),top(16,-44)},lit(c.plate));
        cv.segment(top(-13,-54),top(1,-45),2*scale,c.edge);
        cv.segment(top(1,-45),top(12,-52),2*scale,c.edge);
        cv.polygon({top(-13,-50),top(0,-43),top(13,-49),top(8,-39),top(-8,-39)},lit(c.shade));
        cv.segment(top(-13,-50),top(0,-43),1.2f*scale,c.accent);
        cv.segment(top(0,-43),top(13,-49),1.2f*scale,c.accent);
        cv.diamond(top(0,-45),2.3f*scale,lit(c.edge));
        cv.polygon({top(-11,-37),top(11,-37),top(14,-26),top(2,-23),top(-15,-29)},lit(c.cloth));
        cv.segment(top(-12,-36),top(11,-36),2*scale,c.accent);
        cv.diamond(top(1,-35),3.2f*scale,c.accent);
    } else {
        cv.polygon({top(-24,-57),top(3,-65),top(22,-52),top(17,-32),top(5,-23),top(-20,-34)},outline);
        cv.polygon({top(-21,-55),top(3,-61),top(18,-51),top(13,-34),top(4,-27),top(-17,-36)},lit(c.cloth));
    }
    if (shell) {
        for (int i=0;i<4;i++) {
            const float y=-59+i*8.f;
            cv.polygon({top(-25+i*2.f,y),top(-13,y-8),top(13,y-3),top(22-i*2.f,y+3),top(-13,y+8)},lit(i%2==0 ? c.plate : c.cloth));
            cv.line(top(-24+i*2.f,y),top(11,y-3),c.edge);
            cv.segment(top(-11,y+6),top(14,y+3),1.8f*scale,lit(c.shade));
            cv.diamond(top(12,y-2),1.55f*scale,lit(c.edge));
        }
        if (regent || warden) {
            const float width=warden ? 9.f : 6.f;
            cv.polygon({top(-8,-57),top(0,-63),top(9,-54),top(0,-34)},outline);
            cv.polygon({top(-width,-55),top(0,-60),top(width,-53),top(0,-39)},lit(c.shade));
            cv.segment(top(0,-58),top(2,-50),2*scale,c.accent);
            cv.segment(top(2,-50),top(-1,-46),2*scale,c.accent);
            cv.segment(top(-1,-46),top(0,-41),1.7f*scale,c.accent);
        }
    } else if (raker) {
        for (int i=0;i<4;i++) {
            const float y=-59+i*6.f;
            cv.polygon({top(-18,y+4),top(-30,y-7),top(-11,y-1)},lit(i%2==0 ? c.edge : c.plate));
            cv.segment(top(-14,y+4),top(2,y+7),2*scale,c.shade);
            cv.segment(top(2,y+7),top(17,y),2*scale,lit(c.plate));
        }
    } else if (!princess) {
        cv.polygon({top(-24,-56),top(-15,-63),top(14,-56),top(18,-49),top(-6,-43)},lit(c.plate));
        cv.line(top(-21,-55),top(-14,-60),c.edge);
        cv.segment(top(11,-53),top(-9,-32),4*scale,c.shade);
        cv.segment(top(-17,-34),top(14,-32),4*scale,outline);
        cv.diamond(top(0,-34),3*scale,c.accent);
        for (int i=0;i<3;i++) cv.diamond(top(-10+i*7.f,-47-i*2.f),1.25f*scale,c.edge);
        if (knight) {
            cv.polygon({top(-16,-54),top(-4,-59),top(14,-53),top(8,-38),top(-7,-41)},lit(c.plate));
            cv.polygon({top(0,-57),top(14,-53),top(8,-38),top(1,-43)},lit(c.cloth));
            cv.facet(top(-4,-59),top(1,-43),top(-12,-52),lit(c.edge),lit(c.shade),lit(c.plate));
            cv.facet(top(-4,-59),top(14,-53),top(1,-43),lit(c.edge),lit(c.plate),lit(c.cloth));
            cv.segment(top(-13,-53),top(-4,-57),2*scale,lit(c.edge));
            cv.segment(top(-4,-57),top(9,-54),1.6f*scale,lit(c.edge));
            cv.segment(top(-7,-40),top(8,-36),2*scale,lit(c.shade));
            cv.diamond(top(0,-49),3*scale,c.accent);
            cv.diamond(top(0,-49),1.4f*scale,c.edge);
        } else if (tideheart || wisp) {
            const Vec core=top(5,-48);
            cv.disk(core,13*scale,11*scale,alpha(c.accent,31));
            cv.diamond(core,9*scale,outline);
            cv.diamond(core,6.6f*scale,c.accent);
            cv.diamond(core+Vec{-1,-2}*scale,2.4f*scale,cream);
        } else if (drowned) {
            for (int i=0;i<3;++i)
                cv.segment(top(-12,-47+i*3.f),top(12,-51+i*3.f),1.35f*scale,lit(c.edge));
        } else if (gorgon) {
            cv.segment(top(-14,-57),top(0,-43),2*scale,lit(c.edge));
            cv.segment(top(0,-43),top(15,-54),2*scale,lit(c.edge));
            cv.diamond(top(0,-43),3.7f*scale,c.accent);
        }
    }
    if (player) {
        const Vec split=joint(0,-14), left=top(-9,-32), right=top(10,-32);
        const Vec tail=joint(-9-flutter*.43f,-9), hem=joint(5-flutter*.24f,-12);
        cv.facet(left,right,split,lit(c.plate),lit(c.shade),lit(c.cloth));
        cv.facet(left,split,tail,lit(c.cloth),lit(c.shade),lit(c.cloth));
        cv.facet(split,right,hem,lit(c.shade),lit(c.plate),lit(c.cloth));
        cv.line(left,tail,lit(c.accent));
        cv.line(tail,split,lit(c.accent));
        cv.segment(top(-10,-33),top(11,-33),2.6f*scale,lit(c.shade));
        cv.diamond(top(1,-33),2.2f*scale,lit(c.accent));
    }
    if (gore && actor.wounds>0) {
        for (int i=0;i<actor.wounds;i++) {
            const Vec a=top(-14+i*7.f,-40-i%2*12.f);
            cv.segment(a,a+Vec{4*front,12},3.f*scale,bloodDark);
            cv.line(a,a+Vec{3*front,7},blood);
        }
    }

    if (princess && headVisible) {
        const Color skin{198,130,96,255};
        cv.disk(top(1,-71),12*scale,13*scale,outline);
        cv.polygon({top(-6,-76),top(8,-78),top(11,-70),top(14,-66),top(10,-64),top(8,-58),top(-2,-59),top(-7,-66)},lit(skin));
        cv.polygon({top(-7,-70),top(1,-73),top(1,-63),top(8,-60),top(3,-58),top(-2,-59),top(-7,-66)},lit({148,84,76,255}));
        cv.line(top(7,-66),top(12,-66),lit({244,179,128,255}));
        cv.line(top(5,-61),top(9,-62),lit({116,54,67,255}));
        cv.polygon({top(-11,-69),top(-10,-78),top(-3,-83),top(9,-81),top(12,-75),top(1,-75),top(-5,-66),top(-8,-61)},lit({93,48,53,255}));
        cv.polygon({top(-10,-76),top(-7,-82),top(-3,-78),top(3,-86),top(7,-78),top(12,-82),top(12,-74),top(-6,-73)},lit(c.accent));
        cv.facet(top(3,-86),top(7,-77),top(1,-76),cream,lit(c.accent),lit({152,79,49,255}));
        cv.segment(top(-7,-74),top(12,-76),1.7f*scale,lit({164,100,58,255}));
        cv.diamond(top(3,-78),2.1f*scale,c.cloth);
        cv.facet(top(2,-70),top(8,-67),top(1,-63),lit({230,160,119,255}),lit(skin),lit({169,95,80,255}));
        cv.segment(top(5,-70),top(10,-71),1.5f*scale,outline);
        cv.line(top(7,-69),top(9,-69),c.edge);
        cv.segment(top(-3,-65),top(-4,-60),1.3f*scale,c.accent);
        cv.diamond(top(-4,-60),1.7f*scale,c.accent);
    } else if (headVisible && wisp) {
        const Vec halo=top(1,-71);
        cv.disk(halo,22*scale,20*scale,alpha(c.accent,39));
        cv.polygon({top(-20,-60),top(-12,-83),top(3,-88),top(18,-77),top(19,-61),top(8,-57)},outline);
        cv.polygon({top(-17,-62),top(-10,-81),top(3,-85),top(15,-75),top(17,-63),top(4,-59)},lit(c.plate));
        cv.polygon({top(-8,-71),top(4,-79),top(13,-72),top(12,-63),top(2,-61)},outline);
        cv.segment(top(5,-70),top(12,-70),2*scale,c.accent);
        const float charge=warning ? actor.windup : .35f;
        for (int i=0;i<5;++i) {
            const float a=actor.gait*.78f+i*2*pi/5;
            const Vec mote=top(-2+26*std::cos(a),-62+20*std::sin(a));
            cv.diamond(mote,(1.2f+1.4f*charge)*scale,alpha(c.accent,143+i*16));
        }
    } else if (headVisible) {
        const Vec head=top(raker ? 12.f : 2.f,-67);
        cv.disk(head,13*scale,(wisp ? 13 : 11)*scale,outline);
        cv.polygon({top(-9,-66),top(-7,-77),top(7,-79),top(14,-70),top(15,-63),top(2,-56)},lit(c.plate));
        cv.polygon({top(-6,-72),top(12,-70),top(14,-64),top(5,-61),top(-1,-64)},outline);
        cv.segment(top(3,-69),top(12,-68),2.3f*scale,c.accent);
        cv.line(top(-4,-75),top(6,-77),c.edge);
        if (raker) {
            cv.polygon({top(-5,-66),top(-21,-87),top(-9,-85),top(4,-76)},outline);
            cv.polygon({top(-6,-70),top(-17,-83),top(-8,-81),top(1,-75)},lit(c.plate));
            cv.polygon({top(2,-64),top(13,-73),top(27,-67),top(24,-58),top(11,-54)},outline);
            cv.polygon({top(5,-64),top(15,-70),top(25,-65),top(19,-61),top(12,-60)},lit(c.edge));
            cv.segment(top(7,-73),top(16,-71),2.2f*scale,c.accent);
            for (int i=0;i<3;++i)
                cv.polygon({top(12+4*i,-62),top(15+4*i,-62),top(14+4*i,-57)},bone);
        }
        if (gorgon) {
            for (int i=0;i<7;i++) {
                const float f=static_cast<float>(i);
                const float flick=std::sin(actor.gait*.82f-f*.92f)*(1-collapse);
                const float spread=warning ? actor.windup*5 : 0;
                const Vec root=top(-11+f*3.7f,-74);
                const Vec bend=top(-28+f*7.7f,-82-std::sin(f*.53f)*14+4*flick);
                const Vec neck=top(-34+f*10.1f+(f-3)*spread*.30f,-87-std::sin(f*.5f)*16+8*flick);
                const Vec jaw=unit(neck-bend+Vec{front*(i<3 ? -9.f : 9.f),5});
                const Vec end=neck+jaw*(6*scale);
                cv.segment(root,bend,6.6f*scale,outline);
                cv.segment(bend,neck,6.3f*scale,outline);
                cv.segment(root,bend,3.9f*scale,lit(c.cloth));
                cv.segment(bend,neck,3.7f*scale,lit(i%2==0 ? c.plate : c.cloth));
                cv.disk(bend,1.8f*scale,1.8f*scale,lit(c.cloth));
                cv.segment(neck,end,6.3f*scale,outline);
                cv.segment(neck,end,4.4f*scale,lit(c.plate));
                cv.diamond(interpolate(neck,end,.61f),1.5f*scale,c.accent);
            }
            cv.polygon({top(-8,-74),top(5,-82),top(14,-74),top(12,-67),top(16,-64),top(9,-58),
                        top(0,-57),top(-7,-64)},outline);
            cv.polygon({top(-5,-73),top(5,-79),top(11,-73),top(10,-66),top(13,-64),top(7,-60),
                        top(0,-60),top(-4,-65)},lit(c.plate));
            cv.polygon({top(-5,-73),top(3,-76),top(3,-69),top(1,-64),top(7,-60),top(0,-60),top(-4,-65)},
                       lit(c.cloth));
            cv.segment(top(-6,-74),top(7,-78),2.4f*scale,lit(c.edge));
            cv.diamond(top(5,-76),2.4f*scale,c.accent);
            cv.segment(top(4,-71),top(11,-72),2.6f*scale,outline);
            cv.line(top(7,-70),top(10,-71),warning ? cream : c.accent);
            cv.line(top(6,-67),top(10,-66),c.edge);
            cv.line(top(7,-62),top(11,-63),c.shade);
        }
        if (shell || keeper) {
            if (warden || regent || tideheart) {
                for (int i=0;i<5;++i) {
                    const float x=-15+i*7.2f, y=-94+std::abs(i-2)*4.f;
                    const Vec tip=top(x+(i-2)*(tideheart ? 4.5f : 1.5f),y-(warden ? 6.f : 0.f));
                    cv.polygon({top(x-5,-76),tip,top(x+4,-77)},outline);
                    cv.polygon({top(x-3,-77),interpolate(tip,top(x,-81),.14f),top(x+3,-77)},
                               lit(i%2==0 ? c.plate : c.edge));
                }
            } else {
                cv.polygon({top(-8,-72),top(-21,-91),top(1,-78)},lit(c.plate));
                cv.polygon({top(5,-76),top(17,-91),top(13,-74)},lit(c.edge));
            }
            cv.segment(top(-6,-72),top(13,-70),3.7f*scale,outline);
            cv.segment(top(3,-71),top(12,-70),1.9f*scale,c.accent);
            if (drowned || regent) {
                for (int i=0;i<3;++i)
                    cv.segment(top(-1+i*3.f,-64),top(-2+i*3.f,-59),1.25f*scale,lit(c.shade));
            }
            if (warden) {
                cv.polygon({top(-4,-69),top(4,-67),top(13,-69),top(9,-58),top(1,-56)},lit(c.cloth));
                cv.polygon({top(4,-67),top(13,-69),top(9,-58),top(5,-57)},lit(c.plate));
                cv.line(top(4,-67),top(5,-57),c.edge);
            }
        }
        if (knight) {
            cv.polygon({top(-17,-73),top(-12,-81),top(1,-88),top(13,-79),top(14,-66),
                        top(9,-57),top(-9,-56),top(-15,-63)},outline);
            cv.polygon({top(-13,-73),top(-9,-80),top(1,-84),top(10,-77),top(11,-67),
                        top(7,-60),top(-8,-59),top(-12,-64)},lit(c.plate));
            cv.facet(top(1,-84),top(10,-77),top(-2,-66),lit(c.edge),lit(c.plate),lit(c.shade));
            cv.facet(top(-12,-69),top(-2,-66),top(-8,-59),lit(c.plate),lit(c.edge),lit(c.shade));
            cv.polygon({top(-9,-79),top(1,-84),top(10,-77),top(-1,-77),top(-6,-69),top(-12,-70)},lit(c.edge));
            cv.polygon({top(-2,-74),top(12,-72),top(11,-65),top(5,-63),top(-2,-67)},lit(c.shade));
            cv.segment(top(0,-71),top(11,-70),2*scale,outline);
            cv.line(top(5,-71),top(10,-70),c.accent);
            cv.segment(top(-1,-74),top(13,-72),1.7f*scale,lit(c.edge));
            cv.facet(top(12,-68),top(8,-59),top(1,-63),lit(c.plate),lit(c.shade),lit(c.edge));
            for (int i=0;i<3;++i) cv.line(top(i*3,-64),top(i*3-1,-61),c.shade);
            cv.disk(top(-9,-68),1.65f*scale,1.65f*scale,c.accent);
        }
    } else {
        cv.disk(top(1,-58),9*scale,4*scale,bloodDark);
        cv.segment(top(-6,-58),top(8,-57),2*scale,blood);
    }

    const float raised=ease(actor.shieldRaise)*(1-collapse);
    const float rebound=actor.shieldImpact*raised;
    const Vec elbow=interpolate({-22,-43},{4,-43},raised);
    const Vec offhand=interpolate({-23-stride*4-p.bend*.35f,-28-p.drop*.27f},{24-7*rebound,-48},raised);
    const Vec farElbow=top(elbow.x,elbow.y);
    const Vec farHand=player ? top(offhand.x,offhand.y) : top(-19,-24);
    limb(top(-14,-54),farElbow,farHand,7*scale);
    if (player) {
        const Vec lamp=top(11,-24);
        cv.segment(top(11,-33),lamp,2,outline);
        for (int i=3;i>0;i--) cv.disk(lamp,5.f+i*4,5.f+i*4,alpha(amber,8));
        cv.rect(lamp.x-5,lamp.y-6,10,12,outline);
        cv.rect(lamp.x-3,lamp.y-4,6,8,amber);
        cv.line(lamp+Vec{-3,-5},lamp+Vec{3,-5},cream);
    }
    const Vec grip=joint(p.hand.x,p.hand.y+lift);
    const Vec elbowNear=top(18+(p.hand.x-20)*.56f,-45+(p.hand.y+39)*.40f);
    limb(top(15,-53),elbowNear,grip,(shell || keeper ? 11.f : 8.f)*scale);
    if (player || shell || keeper) {
        cv.polygon({top(8,-55),top(13,-63),top(23,-59),top(27,-52),top(18,-45)},outline);
        cv.polygon({top(11,-55),top(14,-60),top(22,-56),top(23,-52),top(18,-48)},lit(c.plate));
        cv.segment(top(14,-60),top(22,-56),1.46f*scale,lit(c.edge));
        cv.facet(top(14,-60),top(22,-56),top(17,-49),lit(c.edge),lit(c.plate),lit(c.shade));
        cv.facet(top(9,-54),top(17,-49),top(14,-46),lit(c.plate),lit(c.accent),lit(c.shade));
        cv.diamond(top(17,-53),1.5f*scale,lit(c.edge));
    }
    if (wisp) {
        const float pulse=.5f+.5f*std::sin(actor.gait*2.7f);
        const float radius=8+4*pulse+(warning ? 7*actor.windup : 0);
        cv.disk(grip,radius*scale,radius*.84f*scale,alpha(c.accent,37));
        cv.disk(grip,radius*.6f*scale,radius*.55f*scale,alpha(c.accent,130),false);
        cv.diamond(grip,(4+pulse)*scale,c.edge);
    } else {
        const float length=keeper || regent ? 59.f : knight || warden ? 46.f : raker ? 23.f : 41.f;
        const Vec tip=joint(p.hand.x+std::cos(p.blade)*length,p.hand.y+lift+std::sin(p.blade)*length);
        const Vec basePoint=interpolate(grip,tip,.20f);
        const Vec axis=unit(tip-grip), normal{-axis.y,axis.x};
        const auto blade=[&](float x,float y) { return tip+(axis*x+normal*y)*scale; };
        if (raker) {
            for (float claw : {-1.f,0.f,1.f}) {
                const Vec knuckle=grip+normal*(claw*3*scale);
                const Vec hook=tip+normal*(claw*5*scale)+axis*((1-std::abs(claw))*4*scale);
                cv.polygon({knuckle-normal*2,knuckle+normal*2,hook+normal*2,hook-axis*(4*scale)},outline);
                cv.segment(knuckle,hook,2.1f*scale,lit(bone));
            }
        } else if (bulwark || regent || keeper) {
            cv.segment(grip-axis*(10*scale),tip,6*scale,outline);
            cv.segment(grip-axis*(8*scale),tip,2.6f*scale,lit(c.plate));
            cv.segment(basePoint,basePoint+axis*(5*scale),3.7f*scale,lit(c.accent));
            if (tideheart) {
                cv.segment(blade(-10,-8),blade(-10,8),5*scale,outline);
                cv.segment(blade(-10,-8),blade(-10,8),2.3f*scale,lit(c.plate));
                for (float tine : {-1.f,0.f,1.f}) {
                    const float y=tine*8;
                    const Vec point=blade(6-std::abs(tine)*4,y);
                    cv.polygon({blade(-14,y-3),point,blade(-14,y+3)},outline);
                    cv.segment(blade(-12,y),point,1.8f*scale,lit(c.edge));
                }
            } else if (drowned) {
                cv.disk(blade(-3,0),5*scale,5*scale,outline);
                cv.disk(blade(-3,0),3*scale,3*scale,lit(c.plate),false);
                for (float side : {-1.f,1.f}) {
                    cv.polygon({blade(-21,side*12),blade(-14,side*14),blade(-7,side*9),blade(-5,side*3),
                                blade(-12,side*3),blade(-14,side*9)},outline);
                    cv.segment(blade(-18,side*11),blade(-13,side*11),2.8f*scale,lit(c.edge));
                    cv.segment(blade(-13,side*11),blade(-8,side*4),3.3f*scale,lit(c.plate));
                }
            } else {
                const float width=bulwark ? 10.f : 13.f;
                cv.polygon({blade(-16,-width*.79f),blade(-4,-width),blade(5,-width*.61f),blade(5,width*.58f),
                            blade(-5,width),blade(-16,width*.71f)},outline);
                cv.polygon({blade(-13,-width*.62f),blade(-4,-width*.79f),blade(2,-width*.53f),blade(2,width*.48f),
                            blade(-5,width*.78f),blade(-13,width*.55f)},lit(c.plate));
                cv.polygon({blade(-12,-width*.51f),blade(-4,-width*.72f),blade(-4,width*.65f),blade(-12,width*.48f)},
                           lit(c.shade));
                cv.segment(blade(1,-width*.49f),blade(1,width*.45f),2*scale,lit(c.edge));
                cv.diamond(blade(-7,0),2.5f*scale,c.accent);
            }
        } else {
            const Vec wide=interpolate(basePoint,tip,.72f);
            const float width=(princess ? 3.2f : gorgon ? 5.7f : 4.7f)*scale;
            const Vec end=gorgon ? tip-normal*(6*scale) : tip;
            cv.segment(grip-axis*(5*scale),basePoint,6*scale,outline);
            cv.segment(grip-axis*(4*scale),basePoint,3*scale,lit(c.shade));
            cv.diamond(grip-axis*(6*scale),2.8f*scale,c.accent);
            cv.polygon({basePoint-normal*(width+2),wide-normal*(width+2),end+axis*(2*scale),
                        wide+normal*(width+2),basePoint+normal*(width+2)},outline);
            cv.polygon({basePoint-normal*width,wide-normal*width,end,wide+normal*width,basePoint+normal*width},lit(c.plate));
            cv.polygon({basePoint,wide,end,wide+normal*width,basePoint+normal*width},lit(c.cloth));
            cv.segment(basePoint-normal*(width*.7f),end,actor.charged ? 3 : 1.65f*scale,actor.charged ? teal : c.edge);
            cv.segment(basePoint+axis*(4*scale),wide,1.1f*scale,lit(c.edge));
            cv.segment(basePoint-normal*(8*scale),basePoint+normal*(8*scale),4.6f*scale,outline);
            cv.segment(basePoint-normal*(7*scale),basePoint+normal*(7*scale),2.3f*scale,c.accent);
            if (gore && actor.stainedBlade) cv.segment(wide+normal*2,end,2,alpha(blood,190));
        }
    }
    if (player) {
        const float tilt=-.20f+.27f*raised-.19f*rebound;
        const float cTilt=std::cos(tilt), sTilt=std::sin(tilt);
        const auto shield=[&](float x,float y) {
            return top(offhand.x+x*cTilt-y*sTilt,offhand.y+x*sTilt+y*cTilt);
        };
        const Color rim=blend(princess ? c.accent : Color{177,133,78,255},cream,rebound*.82f);
        const Color face=blend(princess ? c.cloth : Color{42,94,99,255},
                               princess ? c.edge : Color{100,153,155,255},rebound*.65f);
        cv.polygon({shield(-17,-18),shield(0,-23),shield(17,-18),shield(17,4),
                    shield(11,14),shield(0,22),shield(-11,14),shield(-17,4)},outline);
        cv.polygon({shield(-15,-16),shield(0,-20),shield(15,-16),shield(15,4),
                    shield(9,12),shield(0,19),shield(-9,12),shield(-15,4)},rim);
        cv.polygon({shield(-12,-13),shield(0,-16),shield(12,-13),shield(12,3),
                    shield(7,10),shield(0,15),shield(-7,10),shield(-12,3)},face);
        cv.facet(shield(-12,-13),shield(0,-16),shield(0,14),blend(face,c.edge,.44f),face,blend(face,outline,.46f));
        cv.facet(shield(0,-16),shield(12,-13),shield(0,14),face,blend(face,outline,.38f),blend(face,outline,.46f));
        if (princess) {
            for (int i=0;i<8;++i) {
                const float a=i*pi/4, ray=i%2==0 ? 11.f : 7.f;
                cv.facet(shield(ray*std::cos(a),ray*std::sin(a)),shield(2.5f*std::cos(a+.8f),2.5f*std::sin(a+.8f)),
                         shield(0,0),lit(c.edge),rim,lit(c.plate));
            }
        } else {
            cv.facet(shield(0,-10),shield(-10,-5),shield(-2,-6),cream,rim,face);
            cv.facet(shield(0,-10),shield(10,-5),shield(2,-6),cream,rim,face);
            cv.facet(shield(0,-8),shield(4,8),shield(-4,8),cream,rim,lit(c.plate));
            cv.segment(shield(-6,10),shield(6,10),1.4f*scale,rim);
        }
        cv.diamond(shield(0,0),4*scale,actor.guard==1 ? teal : rim);
        cv.diamond(shield(0,0),1.6f*scale,cream);
        for (float side : {-1.f,1.f}) {
            cv.disk(shield(12*side,-13),1.45f*scale,1.45f*scale,cream);
            cv.disk(shield(13*side,1),1.22f*scale,1.22f*scale,rim);
            cv.disk(shield(6*side,11),1.12f*scale,1.12f*scale,rim);
        }
    }
    if (!dead) slash(cv,actor,player);
    if (warning) attackCrest(cv,top(0,keeper || shell || gorgon ? -116.f : -101.f),actor.windup);
    if (!player && !dead && showHealth)
        bar(cv,{actor.position.x-23,actor.position.y+13},46,actor.health/actor.maxHealth,warning ? coral : amber,4);
}

void atmosphere(const Canvas& cv, float time, int theme) {
    const bool embers=theme==5 || theme==6;
    const bool spray=theme==7 || theme==8;
    const Color tint=embers ? amber : spray ? teal : muted;
    const float lightX=theme%2==0 ? 315.f : 640.f;
    for (int i=0;i<24;++i) {
        const float phase=time*(.7f+random(i,443))+i*3.1f;
        const float glint=std::max(0.f,std::sin(phase));
        const float y=216+random(i,theme+43)*53;
        const float x=lightX+(random(i,53)-.5f)*(y-189)*3+3*std::cos(phase);
        cv.line({x,y},{x+(2+random(i,34)*13)*glint,y},alpha(spray ? teal : cream,static_cast<Uint8>(glint*65)));
    }
    for (int i=0;i<38;i++) {
        const float u=random(i,431+theme);
        const float x=std::fmod(random(i,435)*width+time*(7+u*19),static_cast<float>(width));
        const float y=339-std::fmod(random(i,439)*231+time*((embers || spray) ? 18+18*u : 3+u*5),231.f);
        if (embers || spray) cv.diamond({x,y},1+u*1.4f,alpha(tint,static_cast<Uint8>(40+u*60)));
        else cv.line({x,y},{x+2+u*15,y},alpha(tint,static_cast<Uint8>(17+u*31)));
    }
}

} // namespace

View::View(SDL_Renderer* r) : renderer(r) {
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    for (int i=0;i<static_cast<int>(backdrops.size());i++) backdrops[i]=backdrop(r,i);
}

View::~View() { for (auto* texture : backdrops) if (texture) SDL_DestroyTexture(texture); }

bool View::ready() const {
    return std::all_of(backdrops.begin(),backdrops.end(),[](auto* value) { return value != nullptr; });
}

void View::title(int menu, bool hasExpedition, Character character, float time) {
    const Canvas cv{renderer};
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
    cv.frame(22,22,916,496,alpha(moss,100));
    cv.line({52,95},{270,95},moss);
    text(cv,{52,77},"THE DROWNED COAST",2,teal);
    text(cv,{57,126},"TIDEWARD",8,alpha(ink,230));
    text(cv,{52,120},"TIDEWARD",8,cream);
    paragraph(cv,{54,198},"Carry the last light through a flooded coast. Find what keeps the waters rising.",34,cream);
    constexpr std::array<std::string_view,5> labels{"CONTINUE","NEW EXPEDITION","TRAINING","OPTIONS","QUIT"};
    for (int i=0;i<(hasExpedition ? 5 : 4);i++) {
        button(cv,53,titleMenuY+i*titleMenuPitch,267,labels[i+(hasExpedition ? 0 : 1)],menu==i);
    }
    text(cv,{53,494},"ENTER SELECT  /  ARROWS MOVE",1,muted);
}

void View::characterSelect(int menu, float time) {
    const Canvas cv{renderer};
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    atmosphere(cv,time,4);
    cv.rect(0,0,width,height,alpha(ink,172));
    cv.frame(22,22,916,496,alpha(moss,100));
    center(cv,480,53,"CHOOSE YOUR CHARACTER",4,cream);
    cv.line({characterCardX,95},{width-characterCardX,95},rule);

    constexpr std::array accents{teal,amber,wizardCostume.accent,sorceressCostume.accent};
    constexpr std::array lightAttacks{"SWORD SLASH","SWORD SLASH","FROST BOLT","FLAME FAN"};
    constexpr std::array heavyAttacks{"HEAVY SWEEP","HEAVY SWEEP","LIGHTNING LANCE","FIRE RING"};
    for (int i=0;i<static_cast<int>(playableCharacters.size());i++) {
        const auto character=playableCharacters[i];
        const bool active=menu==i;
        const float x=characterCardX+i*characterCardPitch;
        const float middle=x+characterCardWidth*.5f;
        const Color accent=accents[i];
        cv.rect(x,characterCardY,characterCardWidth,characterCardHeight,pane);
        cv.disk({middle,224},75,75,alpha(accent,active ? 25 : 14));
        cv.disk({middle,224},82,82,alpha(accent,active ? 92 : 51),false);
        cv.disk({middle,224},85,85,alpha(accent,31),false);

        Fighter preview;
        preview.position={middle,322};
        preview.facing={i%2==0 ? 1.f : -1.f,0};
        preview.gait=time*1.7f+i;
        figure(cv,preview,playerStyle(character),false,1.43f);

        cv.rect(x,339,characterCardWidth,73,active ? blend(pane,accent,.13f) : pane);
        cv.line({x,339},{x+characterCardWidth,339},active ? accent : rule);
        center(cv,middle,349,characterNames[i],2,active ? accent : cream);
        center(cv,middle,375,std::string("LIGHT / ")+lightAttacks[i],1,muted);
        center(cv,middle,391,std::string("HEAVY / ")+heavyAttacks[i],1,muted);
        cv.frame(x,characterCardY,characterCardWidth,characterCardHeight,active ? accent : rule);
    }
    button(cv,characterCardX,characterBackY,characterBackWidth,"BACK",false);
    text(cv,{414,495},"ARROWS / D-PAD MOVE   ENTER / A SELECT   ESC / B BACK",1,muted);
}

void View::chart(const Expedition& run, int selected, float time) {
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
    const auto drawRoute=[&](int from, int to, Color color) {
        const auto a=sites[from].chart, b=sites[to].chart;
        const float distance=length(b-a);
        for (float traveled=15;traveled<distance-17;traveled+=9)
            cv.segment(a+(b-a)*(traveled/distance),a+(b-a)*((traveled+4)/distance),2,color);
    };
    for (const auto& pair : routes) {
        if (sites[pair[0]].region!=region || sites[pair[1]].region!=region) continue;
        const bool active=run.done(pair[0]) && (run.reachable(pair[1]) || run.done(pair[1]));
        drawRoute(pair[0],pair[1],active ? alpha(teal,142) : alpha(moss,110));
    }
    if (region==sites[lanternNode].region)
        drawRoute(floodgate,lanternNode,carrying ? warpstoneColor : alpha(run.warpstoneDelivered ? teal : moss,142));
    for (int i=0;i<regionCount;i++) {
        const float x=chartTabX+chartTabWidth*i;
        const bool available=i<=run.activeRegion();
        cv.rect(x,93,chartTabWidth-6,29,i==region ? Color{27,61,62,255} : pane);
        cv.frame(x,93,chartTabWidth-6,29,i==region ? teal : rule);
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
        const float w=textWidth(site.name,1)+12;
        cv.rect(point.x-w/2,point.y+23,w,14,alpha(ink,214));
        center(cv,point.x,point.y+27,site.name,1,i==selected ? cream : c);
    }
    if (trail.site>=chapter.first && trail.site<=chapter.mapEnd()) {
        const Vec p=sites[trail.site].chart+Vec{31,-26+std::sin(time*5)*3};
        const auto color=trail.hunting ? coral : teal;
        cv.polygon({p,p+Vec{-19,-8},p+Vec{-13,4},p+Vec{0,8},p+Vec{13,4},p+Vec{19,-8}},color);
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
        cv.rect(chartButtonX,y,chartButtonWidth,h,enabled ? Color{27,61,62,255} : pane);
        cv.frame(chartButtonX,y,chartButtonWidth,h,enabled ? moss : rule);
        text(cv,{738,y+7},label,1,enabled ? teal : muted);
        text(cv,{854,y+7},std::to_string(rank)+"/"+std::to_string(maxUpgradeRank),1,cream);
        const auto cost=maxed ? std::string("MAX") : std::to_string(run.price(item))+" SALVAGE";
        text(cv,{933-textWidth(cost,1),y+7},cost,1,enabled ? amber : muted);
        if (item==Gear::Vitality) {
            const auto effect=maxed ? std::to_string(rank*fortifyWaveSize)+" EXTRA FOES PER BATTLE"
                : "+"+std::to_string(vitalityPerRank)+" VITALITY / +2 FOES PER BATTLE";
            text(cv,{738,y+18},effect,1,coral);
        }
    };
    upgrade(Gear::Blade,chartBladeY,chartGearHeight,castsSpells(run.character) ? "U ATTUNE FOCUS" : "U TEMPER BLADE");
    upgrade(Gear::Coat,chartCoatY,chartGearHeight,"I REINFORCE COAT");
    upgrade(Gear::Vitality,chartFortifyY,chartFortifyHeight,"V FORTIFY VITALITY");
    const bool replay=selected>0 && run.done(selected);
    if (lantern) {
        button(cv,chartButtonX,chartCrossY,chartButtonWidth,carrying ? "DELIVER STONE" : run.warpstoneDelivered ? "BEACON LIT" : "LANTERN LOCKED",
               carrying,carrying);
    } else {
        button(cv,chartButtonX,chartCrossY,chartButtonWidth,open ? "CROSS [ENTER]" : replay ? "REPLAY [ENTER]" : run.done(selected) ? "AREA SECURED"
            : keysRequired ? "COURT LOCKED" : "ROUTE CLOSED",open || replay,open || replay);
    }
    text(cv,{25,500},lantern ? (carrying ? "ARROWS SELECT  /  ENTER DELIVER" : "ARROWS SELECT")
        : "ARROWS SELECT  /  ENTER CROSS",1,cream);
    text(cv,{285,500},"R FIELD KIT - 2 SALVAGE",1,run.salvage>=2 && run.health<run.maxHealth() ? teal : muted);
    text(cv,{485,500},"Q/E REGIONS",1,muted);
    text(cv,{616,500},"ESC TITLE",1,muted);
    const bool nearby=trail.site>=chapter.first && trail.site<=chapter.mapEnd();
    text(cv,{730,500},nearby ? trail.hunting ? "DRAKE HUNTING" : "DRAKE PATROLLING"
        : run.highTide() ? "SURGES IN EXPOSED RUINS" : "TIDE SHIFTS EVERY 2 WINS",
        1,nearby ? (trail.hunting ? coral : teal) : run.highTide() ? coral : muted);
}

static void bossWarnings(const Canvas& cv, const Battle& battle, const Enemy& boss) {
    const auto warning=[&](int row, const char* label, Color hue, float remaining, const char* state) {
        const float y=13.f+row*35.f;
        text(cv,{733,y},label,2,hue);
        text(cv,{936-textWidth(state,1),y+18},state,1,cream);
        bar(cv,{733,y+19},130,remaining,hue,5);
    };
    if (airborne(boss.body.action)) {
        const bool locked=boss.body.action==Action::Dive;
        warning(0,"DRAKE DIVE",locked ? fireGold : coral,
                locked ? 1-boss.body.timer/DrakeDive::warning : 1,locked ? "MOVE CLEAR" : "TRACKING");
        return;
    }

    constexpr std::array names{"","FLOOD SURGE","CINDERS","CURRENT","GAZE","FIRE BREATH"};
    constexpr std::array hues{cream,floodBlue,fireGold,currentBlue,gazeJade,fireGold};
    std::array<const Surge*,names.size()> threats{};
    for (const auto& surge : battle.surges) {
        if (surge.age<0) continue;
        auto& next=threats[static_cast<std::size_t>(surge.kind)];
        const bool charging=surge.age<surge.warning();
        if (!next || (charging && (next->age>=next->warning() || surge.age>next->age))) next=&surge;
    }
    int row=0;
    for (std::size_t i=1;i<threats.size();++i) {
        const auto* surge=threats[i];
        if (!surge) continue;
        const bool charging=surge->age<surge->warning();
        warning(row++,names[i],hues[i],charging ? 1-surge->age/surge->warning() : 0,
                charging ? "INCOMING" : "IMPACT");
    }
}

static void bossHealth(const Canvas& cv, const Battle& battle, const Enemy& boss) {
    constexpr float x=220, span=520;
    const bool medusa=boss.type==EnemyType::Medusa;
    center(cv,480,486,battle.node==mirrorWarden && boss.type==EnemyType::Regent
        ? "MIRROR WARDEN" : enemyName(boss.type),2,cream);
    bar(cv,{x,510},span,boss.body.health/boss.body.maxHealth,coral,11);
    if (medusa) {
        const auto phase="PHASE "+std::to_string(battle.medusaPhase)+" / "+std::to_string(medusaPhaseThresholds.size()+1);
        text(cv,{x+span-textWidth(phase,1),492},phase,1,gazeJade);
        for (const float threshold : medusaPhaseThresholds) {
            const float edge=x+span*threshold;
            cv.rect(edge-1,509,3,13,ink);
            cv.rect(edge,507,1,17,cream);
        }
    }

    text(cv,{24,488},"F / B FLARE  "+std::to_string(battle.flares),1,battle.flares>0 ? amber : muted);
    text(cv,{24,505},"L / RB GUARD",1,cream);
    text(cv,{24,522},"SPACE / A DODGE",1,cream);
    text(cv,{779,488},"J / X LIGHT",1,cream);
    text(cv,{779,505},"K / Y HEAVY",1,cream);
    text(cv,{779,522},"ESC / START PAUSE",1,muted);
}

void View::field(const Battle& battle, const Options& options, int lesson, bool replay, float pulse) {
    const Canvas cv{renderer};
    const float r=options.shake ? battle.shake : 0;
    const Vec shake{r*21*std::sin(r*114),r*13*std::cos(r*157)};
    const Canvas world{renderer,shake};
    const SDL_FRect background{-3+shake.x*.42f,-3+shake.y*.42f,width+6.f,height+6.f};
    SDL_RenderCopyF(renderer,backdrops[sites[battle.node].theme],nullptr,&background);
    const int theme=sites[battle.node].theme;
    scenery(cv,theme);
    atmosphere(cv,battle.time,theme);
    for (const auto& surge : battle.surges) fireReflection(world,surge);
    if (options.gore) stains(world,battle);
    constexpr std::array<Color,4> powerColors{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
    constexpr std::array<const char*,4> powerNames{"VITALITY","STAMINA","FURY","WARD"};
    constexpr std::array<const char*,4> powerSymbols{"+","S","F","W"};
    const bool collecting=battle.collecting();
    const Enemy* boss=nullptr;
    if (battle.waveStart<battle.enemies.size()) {
        const auto& lead=battle.enemies[battle.waveStart];
        if (lead.body.health>0 && (lead.type==EnemyType::Drake
            || (battle.fightingSite() && sites[battle.node].kind==Kind::Boss))) boss=&lead;
    }
    const auto drawPickups=[&]() {
        for (const auto& pickup : battle.pickups) {
            const auto i=static_cast<int>(pickup.kind);
            const auto tint=powerColors[i];
            const auto floor=pickup.position;
            const auto p=floor+Vec{0,-12-std::sin(battle.time*5)*3};
            world.disk(floor,collecting ? 20 : 12,collecting ? 8 : 5,alpha(tint,collecting ? 211 : 155),false);
            world.diamond(p,13,outline);
            world.diamond(p,10,tint);
            center(world,p.x,p.y-3,powerSymbols[i],1,ink);
            center(world,floor.x,floor.y+10,powerNames[i],1,tint);
        }
    };
    const Surge* fire=nullptr;
    for (const auto& surge : battle.surges) {
        if (surge.age<0) continue;
        if (surge.kind==TerrainHazard::Fire) {
            fire=&surge;
            fireLane(world,surge);
            continue;
        }
        if (surge.kind==TerrainHazard::Gaze) gazeLane(world,surge);
        else if (surge.kind==TerrainHazard::Current) currentLane(world,surge);
        else surgeRing(world,surge);
    }
    for (const auto& enemy : battle.enemies) {
        const auto& body=enemy.body;
        warningArc(world,body);
        if (!airborne(body.action)) continue;
        const bool locked=body.action==Action::Dive;
        const float r=DrakeDive::radius;
        const Color edge=locked ? fireGold : coral;
        world.disk(body.position,r,r,alpha(edge,32));
        world.disk(body.position,r,r,edge,false);
        const float clock=locked ? std::max(2.f,r*(1-body.timer/DrakeDive::warning)) : r-4;
        world.disk(body.position,clock,clock,alpha(cream,200),false);
    }
    if (!collecting) drawPickups();
    struct Layer { const Fighter* fighter; int style; };
    std::vector<Layer> layers{{&battle.player,playerStyle(battle.character)}};
    layers.reserve(1 + battle.enemies.size());
    for (const auto& enemy : battle.enemies) {
        const int style=battle.node==mirrorWarden && enemy.type==EnemyType::Regent
            ? wardenStyle : 1+static_cast<int>(enemy.type);
        layers.push_back({&enemy.body,style});
    }
    std::sort(layers.begin(),layers.end(),[](const Layer& a,const Layer& b) {
        return a.fighter->position.y < b.fighter->position.y;
    });
    if (battle.riposte>0) {
        world.disk(battle.player.position,34,11,alpha(teal,184),false);
        world.diamond(battle.player.position+Vec{0,16},3,teal);
    }
    for (const auto& layer : layers) {
        const bool showHealth=!boss || layer.fighter!=&boss->body;
        if (layer.style==drakeStyle) drake(world,*layer.fighter,fire,showHealth);
        else figure(world,*layer.fighter,layer.style,options.gore,1.f,showHealth);
    }
    spell(world,battle);
    if (battle.petrified>0) {
        world.disk(battle.player.position+Vec{0,-28},30,36,alpha({195,202,162,255},128));
        center(world,battle.player.position.x,battle.player.position.y-82,"PETRIFIED",1,cream);
    }
    debris(world,battle,options.gore);
    if (collecting) drawPickups();
    const bool collectKey=battle.keyPickup.has_value();
    if (collectKey) {
        const Vec floor=*battle.keyPickup;
        const Vec p=floor+Vec{0,-26-std::sin(battle.time*5)*4};
        const auto color=courtKeyColors[sites[battle.node].region];
        world.disk(floor,27,9,alpha(color,180),false);
        world.segment(floor,p,5,alpha(color,72));
        world.disk(p,25,17,alpha(ink,220));
        keyIcon(world,p,2.1f,color);
    }
    if (battle.warpstonePickup) {
        const Vec floor=*battle.warpstonePickup;
        const Vec p=floor+Vec{0,-29-std::sin(battle.time*5)*4};
        world.disk(floor,27,9,alpha(warpstoneColor,190),false);
        world.segment(floor,p,5,alpha(warpstoneColor,90));
        world.disk(p,22,22,alpha(ink,220));
        warpstoneIcon(world,p,1.35f);
    }
    if (pulse > 0) {
        cv.disk(battle.player.position,180*(1.15f-pulse),125*(1.15f-pulse),alpha(amber,static_cast<Uint8>(100*pulse)),false);
        cv.rect(0,0,960,462,alpha(amber,static_cast<Uint8>(pulse*31)));
    }

    cv.rect(0,0,960,91,alpha(ink,221));
    cv.line({0,91},{960,91},rule);
    text(cv,{23,16},"VITALITY",1,cream);
    const auto vitality=std::to_string(static_cast<int>(std::ceil(battle.player.health)))+" / "+
        std::to_string(static_cast<int>(battle.player.maxHealth));
    text(cv,{228-textWidth(vitality,1),16},vitality,1,cream);
    bar(cv,{23,30},205,battle.player.health/battle.player.maxHealth,teal,8);
    text(cv,{23,52},"STAMINA",1,cream);
    bar(cv,{23,66},205,battle.stamina/100,amber,7);
    center(cv,480,22,lesson>=0 ? "TRAINING YARD" : sites[battle.node].name,3,cream);
    if (collecting) {
        center(cv,480,53,"AREA CLEAR",2,teal);
    } else if (battle.riposte>0) {
        center(cv,480,53,"RIPOSTE READY",2,teal);
        bar(cv,{403,74},154,battle.riposte/2.5f,teal,3);
    } else if (battle.followTime>0 && (battle.canLink() || battle.chainHits>1)) {
        const bool chain=battle.chainHits>1;
        center(cv,480,53,chain ? std::to_string(battle.chainHits)+" HIT CHAIN" : "CHAIN READY",2,amber);
        bar(cv,{403,74},154,battle.followTime/.47f,amber,3);
    } else if (lesson<0) {
        const auto tide=battle.rising ? "HIGH TIDE" : "LOW TIDE";
        center(cv,480,55,replay ? std::string("REPLAY / ")+tide : tide,1,battle.rising ? coral : teal);
    }
    if (battle.totalWaves>1)
        center(cv,(battle.riposte>0 || battle.followTime>0) ? 340.f : 480.f,69,
            "WAVE " + std::to_string(battle.wave) + " / " + std::to_string(battle.totalWaves),1,amber);
    if (collecting) {
        const auto remaining=battle.collectiblesRemaining();
        const bool onlyKey=collectKey && remaining==1;
        const auto message=battle.warpstonePickup ? "COLLECT THE WARPSTONE"
            : onlyKey ? std::string("COLLECT THE ")+battle.courtKey->name
            : std::to_string(remaining)+(remaining==1 ? " COLLECTIBLE LEFT" : " COLLECTIBLES LEFT");
        cv.rect(327,108,306,49,pane);
        cv.frame(327,108,306,49,rule);
        center(cv,480,118,message,2,battle.warpstonePickup ? warpstoneColor
            : onlyKey ? courtKeyColors[sites[battle.node].region] : amber);
        center(cv,480,140,"WALK OVER THE MARKED ITEMS",1,cream);
    } else if (battle.powerNotice>0) {
        const auto i=static_cast<int>(battle.lastPower);
        center(cv,480,111,std::string(powerNames[i])+" COLLECTED",1,powerColors[i]);
    }
    if (battle.fury>0) text(cv,{246,28},"FURY",1,powerColors[2]);
    if (battle.ward>0) text(cv,{246,55},"WARD",1,powerColors[3]);
    if (battle.nextWave>0) {
        cv.rect(320,125,320,43,pane);
        cv.frame(320,125,320,43,rule);
        center(cv,480,134,"REINFORCEMENTS APPROACHING",2,cream);
        center(cv,480,153,"VITALITY AND STAMINA RECOVERED",1,teal);
    }
    if (lesson>=0) {
        constexpr std::array<const char*,5> goals{
            "MOVE TOWARD THE SENTRY","PARRY THE SENTRY","STRIKE WHILE CHARGED","LAND A THREE HIT CHAIN","FINISH THE SENTRY"
        };
        constexpr std::array<const char*,5> hints{
            "WASD / ARROWS / LEFT STICK",
            "WAIT FOR THE WINDUP TO END. TAP L OR RB JUST BEFORE IMPACT.",
            "J OR K / X OR Y WHILE RIPOSTE READY IS LIT.",
            "J J K / X X Y. PRESS THE NEXT ATTACK AS EACH HIT LANDS.",
            "LIGHT ATTACKS ARE QUICK. HEAVY ATTACKS CAN STAGGER."
        };
        cv.rect(243,113,474,62,pane);
        cv.frame(243,113,474,62,rule);
        center(cv,480,124,goals[lesson],2,teal);
        center(cv,480,151,hints[lesson],1,cream);
    }
    cv.rect(0,476,960,64,pane);
    cv.line({0,476},{960,476},rule);
    if (boss) {
        bossWarnings(cv,battle,*boss);
        bossHealth(cv,battle,*boss);
        return;
    }
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();i++) {
        const auto& enemy=battle.enemies[i];
        const float row=static_cast<float>(i-battle.waveStart)*35;
        text(cv,{733,15+row},enemyName(enemy.type),1,cream);
        bar(cv,{733,29+row},203,enemy.body.health/enemy.body.maxHealth,coral,6);
    }
    text(cv,{24,493},"WASD MOVE",1,cream);
    text(cv,{133,493},"J LIGHT",1,cream);
    text(cv,{224,493},"K HEAVY",1,cream);
    text(cv,{315,493},"L GUARD",1,cream);
    text(cv,{405,493},"SPACE DODGE",1,cream);
    text(cv,{546,493},"F FLARE  "+std::to_string(battle.flares),1,battle.flares>0 ? amber : muted);
    text(cv,{824,493},"ESC PAUSE",1,muted);
    text(cv,{24,515},"PAD  X LIGHT  /  Y HEAVY  /  RB GUARD  /  A DODGE  /  B FLARE",1,muted);
    const auto character=static_cast<std::size_t>(battle.character);
    constexpr std::array attackHints{"J J K CHAIN  /  FORWARD + HEAVY TO LUNGE",
        "J J K CHAIN  /  FORWARD + HEAVY TO LUNGE",
        "J FROST BOLT  /  K LIGHTNING LANCE  /  J J K CHAIN",
        "J FLAME FAN  /  K FIRE RING  /  J J K CHAIN"};
    text(cv,{568,515},attackHints[character],1,muted);
}

void View::banner(Screen overlay, const Battle& battle, int menu, bool practice, bool replay) {
    const Canvas cv{renderer};
    cv.rect(0,0,960,540,alpha(ink,171));
    const bool paused=overlay==Screen::Paused;
    const bool won=overlay==Screen::Victory;
    cv.rect(274,147,412,paused ? 271 : 247,pane);
    cv.frame(274,147,412,paused ? 271 : 247,rule);
    cv.line({293,164},{667,164},moss);
    const bool recovered=won && !replay && battle.node==finalNode;
    const auto victory=practice ? "TRAINING COMPLETE" : replay ? "REPLAY CLEARED"
        : recovered ? "WARPSTONE RECOVERED" : "CROSSING SECURED";
    center(cv,480,183,paused ? "EXPEDITION PAUSED" : won ? victory : "LAMP EXTINGUISHED",3,won ? teal : cream);
    center(cv,480,222,paused ? (practice ? "TRAINING YARD" : sites[battle.node].name)
        : recovered ? "TAKE THE WARPSTONE TO LANTERN"
        : won && !replay ? (practice ? "YOUR EXPEDITION IS READY" : sites[battle.node].reward)
        : "THE CHART CHECKPOINT IS INTACT",1,muted);
    if (won && battle.courtKey)
        center(cv,480,238,std::string(battle.courtKey->name)+" RECOVERED",1,courtKeyColors[sites[battle.node].region]);
    button(cv,320,256,320,paused ? "RESUME" : recovered ? "RETURN TO THE COAST"
        : won ? "CONTINUE" : "RETRY CROSSING",menu==0);
    if (!won) button(cv,320,301,320,practice ? "RETURN TO TITLE" : "RETURN TO CHART",menu==1);
    if (paused) button(cv,320,346,320,"OPTIONS",menu==2);
    if (won) {
        const std::string summary=std::to_string(static_cast<int>(std::ceil(battle.time)))+"S   /   PARRIES "
            +std::to_string(battle.parries)+"   /   DAMAGE TAKEN "
            +std::to_string(static_cast<int>(std::ceil(battle.damageTaken)));
        center(cv,480,311,summary,1,teal);
        center(cv,480,335,"BEST CHAIN  "+std::to_string(battle.bestChain),1,amber);
    }
    center(cv,480,paused ? 400 : 367,"ENTER SELECT  /  ARROWS MOVE",1,muted);
}

void View::settings(const Options& options, int menu) {
    const Canvas cv{renderer};
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    cv.rect(0,0,width,height,alpha(ink,125));
    cv.rect(208,63,544,416,pane);
    cv.frame(208,63,544,416,rule);
    text(cv,{235,92},"OPTIONS",4,cream);
    text(cv,{235,132},"UP / DOWN SELECT   LEFT / RIGHT ADJUST",1,muted);
    constexpr std::array<const char*,6> labels{"MUSIC VOLUME","EFFECTS VOLUME","FULLSCREEN","CAMERA SHAKE","GORE","BACK"};
    const std::array<std::string,6> values{std::to_string(options.music*10)+"%",
        std::to_string(options.effects*10)+"%",options.fullscreen ? "ON" : "OFF",
        options.shake ? "ON" : "OFF",options.gore ? "ON" : "OFF",""};
    for (int i=0;i<static_cast<int>(Setting::Count);i++) {
        const float y=settingsRowY+i*settingsRowPitch;
        const bool active=i==menu;
        cv.rect(235,y,490,35,active ? Color{27,61,62,255} : pane);
        cv.frame(235,y,490,35,active ? teal : rule);
        text(cv,{249,y+10},labels[i],2,active ? teal : cream);
        if (i<2) {
            bar(cv,{480,y+13},103,(i==0 ? options.music : options.effects)/10.f,teal,7);
            text(cv,{596,y+10},"-",2,muted);
            text(cv,{691,y+10},"+",2,muted);
        }
        if (!values[i].empty()) text(cv,{679-textWidth(values[i],2),y+10},values[i],2,cream);
    }
    text(cv,{235,450},"ESC BACK   /   OPTIONS SAVE AUTOMATICALLY",1,muted);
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

void View::ending(const Expedition& expedition) {
    const Canvas cv{renderer};
    SDL_RenderCopy(renderer,backdrops[4],nullptr,nullptr);
    lighthouse(cv,721,369,1.24f,true);
    cv.rect(35,119,520,291,alpha(ink,221));
    cv.frame(35,119,520,291,rule);
    text(cv,{58,153},"THE CURSE BREAKS",4,cream);
    paragraph(cv,{61,219},"The warpstone rekindles the beacon. By dawn, the statues on the quay stir and the first boats find their way home.",35,cream);
    text(cv,{61,304},"CROSSINGS SECURED  "+std::to_string(expedition.crossings)+" / "+std::to_string(nodeCount-1),1,teal);
    button(cv,61,332,200,"TITLE [ENTER]",true);
    button(cv,276,332,250,"EXPLORE CHART [E]",false);
}

void View::draw(Screen screen, const Expedition& expedition, int selected, int menu,
                bool hasExpedition, const Battle* battle, const Options& options, int lesson, bool replay,
                float time, float pulse, std::string_view message, SaveIssue saveIssue) {
    const Canvas cv{renderer};
    cv.color(ink);
    SDL_RenderClear(renderer);
    switch (screen) {
    case Screen::Title: title(menu,hasExpedition,expedition.character,time); break;
    case Screen::CharacterSelect: characterSelect(menu,time); break;
    case Screen::Chart: chart(expedition,selected,time); break;
    case Screen::Chapter: chapter(sites[selected].region); break;
    case Screen::Ending: ending(expedition); break;
    case Screen::Settings: settings(options,menu); break;
    case Screen::Field:
    case Screen::Paused:
    case Screen::Victory:
    case Screen::Defeat:
        if (battle) {
            field(*battle,options,lesson,replay,pulse);
            if (screen!=Screen::Field) banner(screen,*battle,menu,lesson>=0,replay);
        }
        break;
    }
    if (!message.empty()) {
        const float w=textWidth(message,1)+20;
        cv.rect(480-w/2,451,w,20,pane);
        cv.frame(480-w/2,451,w,20,rule);
        center(cv,480,457,message,1,amber);
    }
    if (canRetry(saveIssue) || (saveIssue==SaveIssue::Unreadable
        && (screen==Screen::Title || screen==Screen::CharacterSelect))) {
        const auto label=saveIssue==SaveIssue::Unreadable ? "CHECKPOINT COULD NOT BE LOADED"
            : saveIssue==SaveIssue::BackupFailed ? "UNSAVED / BACKUP FAILED" : "CHECKPOINT COULD NOT BE SAVED";
        const float y=saveStatusY+7;
        cv.rect(saveStatusX,saveStatusY,saveStatusWidth,saveStatusHeight,pane);
        cv.frame(saveStatusX,saveStatusY,saveStatusWidth,saveStatusHeight,amber);
        text(cv,{saveStatusX+9,y},label,1,amber);
        if (canRetry(saveIssue)) {
            cv.line({retrySaveX,saveStatusY},{retrySaveX,saveStatusY+saveStatusHeight},rule);
            text(cv,{retrySaveX+9,y},"RETRY SAVE [F5 / LS CLICK]",1,teal);
        }
    }
}

}
