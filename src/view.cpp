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
        if (y > ridge) color = blend(color, {30,43,59,255}, .73f);
        if (y > hill) color = blend(color, {22,41,47,255}, .92f);
    } else {
        const float depth = (y-horizon)/(height-horizon);
        const float ripple = noise(x*.019f+depth*56, y*.58f);
        color = blend(blend(dusk[theme], zenith[theme], .59f), {14,38,44,255}, depth);
        color = blend(color, cream, std::max(0.f, ripple-.47f)* (.62f-depth*.29f));
        const float edge = title ? (511 - 4 * (y-333) + 66*terrain(x*.015f,y*.018f))
            : (259 + 15*std::sin(x*.007f + theme) + 35*terrain(x*.015f, y*.023f));
        const bool ground = title ? (x > edge && y > 320 + std::sin(x*.014f)*25) : (y > edge);
        if (ground) {
            const Color earth = theme==3 || theme==5 || theme==6 ? Color{70,50,52,255}
                : theme>=9 ? Color{68,77,61,255} : theme>6 ? Color{38,62,73,255} : Color{51,61,60,255};
            color = blend(earth, {21,34,41,255}, .54f * depth + (low-.4f)*.7f);
            const float stratum = terrain(x*.03f + y*.006f,y*.077f);
            color = blend(color, dusk[theme], std::max(0.f,stratum-.49f)*.37f);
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

void scenery(const Canvas& cv, int theme) {
    if (theme == 0) {
        cv.polygon({{626,221},{672,247},{820,242},{883,205},{872,250},{814,271},{689,264}}, Color{23,40,45,255});
        cv.segment({757,247},{748,132},6,Color{28,44,48,255});
        cv.segment({747,139},{824,233},1,moss);
        cv.segment({747,152},{668,233},1,rule);
        cv.polygon({{754,148},{768,200},{792,205},{764,214}}, Color{59,77,74,255});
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
        }
    } else if (theme == 2) {
        const Color stone{37,58,56,255};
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
            cv.polygon({{x-18,y+12},{x-13,y},{x+12,y+7},{x+22,242},{x-23,242}},pillar);
            cv.polygon({{x-16,y+14},{x-7,y+6},{x-7,237},{x-21,237}},stone);
            for (int j=0;j<4;j++) cv.line({x-20,y+20+j*29.f},{x+14,y+23+j*29.f},seam);
            cv.rect(x-28,239,58,8,stone);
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
constexpr Costume princessCostume{
    {148,47,83,255}, {65,34,65,255}, {161,138,172,255}, {236,213,225,255}, {255,195,99,255}, 1.10f
};

int playerStyle(Character character) { return character==Character::WarPrincess ? princessStyle : 0; }
const char* characterName(Character character) { return character==Character::WarPrincess ? "WAR PRINCESS" : "KNIGHT"; }

Vec interpolate(Vec a, Vec b, float t) { return a + (b-a)*t; }

float ease(float progress) {
    const float t=std::clamp(progress,0.f,1.f);
    return t*t*(3-2*t);
}

struct Pose {
    Vec hand{20,-39};
    float bend=0, drop=0, blade=-.83f;
};

Pose pose(const Fighter& fighter, float stride) {
    Pose p;
    p.hand.x-=stride*.37f;
    p.bend=fighter.pace*4;
    if (fighter.action==Action::Idle && fighter.shieldRaise>0) {
        const float raised=ease(fighter.shieldRaise);
        return {interpolate(p.hand,{10,-47},raised),
                p.bend+(-5-p.bend)*raised,5*raised,p.blade+(-1.32f-p.blade)*raised};
    }
    switch (fighter.action) {
    case Action::Light:
    case Action::Heavy:
    case Action::Crosscut:
    case Action::Finisher: {
        const auto& attack=*attackProfile(fighter.action);
        const bool reverse=fighter.action==Action::Crosscut;
        const bool finisher=fighter.action==Action::Finisher;
        const float start=attack.heavy ? .10f : .038f;
        const Vec coil=reverse ? Vec{-9,-27} : Vec{-13,finisher ? -85.f : attack.heavy ? -70.f : -49.f};
        const Vec end=reverse ? Vec{41,-54} : Vec{finisher ? 53.f : attack.heavy ? 48.f : 34.f,attack.heavy ? -33.f : -43.f};
        const float wind=reverse ? 2.65f : -2.83f;
        const float edge=reverse ? -1.32f : finisher ? .82f : .43f;
        if (fighter.timer<start) {
            const float t=ease(fighter.timer/start);
            return {interpolate(p.hand,coil,t),-9*t,4*t,p.blade+(wind-p.blade)*t};
        }
        const float swing=ease((fighter.timer-start)/(attack.impact+.055f-start));
        const float reset=ease((fighter.timer-attack.impact-.055f)/(attack.recovery-attack.impact-.055f));
        const auto hand=interpolate(coil,end,swing);
        return {interpolate(hand,p.hand,reset),(-9+24*swing)*(1-reset),4*swing*(1-reset),
                (wind+(edge-wind)*swing)*(1-reset)+p.blade*reset};
    }
    case Action::Lunge: {
        const float t=ease((fighter.timer-.07f)/.16f);
        const float settle=ease((fighter.timer-.28f)/.26f);
        return {interpolate(interpolate({3,-38},{56,-42},t),p.hand,settle),
                (-4+28*t)*(1-settle),8*t*(1-settle),p.blade*settle-.08f*(1-settle)};
    }
    case Action::Windup: {
        const float t=ease(fighter.windup);
        return {interpolate(p.hand,{-18,-64},t),-11*t,7*t,-.83f-1.95f*t};
    }
    case Action::Strike: {
        const float t=ease(fighter.timer/.10f);
        return {interpolate({-18,-64},{37,-40},t),-11+22*t,8, -2.78f+3.15f*t};
    }
    case Action::Recover: {
        const float t=ease(fighter.timer/.25f);
        return {interpolate({37,-40},p.hand,t),11*(1-t),8*(1-t),.37f-1.2f*t};
    }
    case Action::Dodge: {
        const float tuck=std::sin(pi*std::clamp(fighter.timer/.25f,0.f,1.f));
        return {{14,-32},16*tuck,26*tuck,-.41f};
    }
    case Action::Stagger:
        return {{12,-32},-17*(1-ease(fighter.timer/.33f)),10,-1.45f};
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
    const float fade=attack && fighter.timer<=attack->activeEnd ? 1.f : 1-since/.15f;
    const Color hue=fighter.charged ? teal : fighter.action==Action::Finisher ? amber : player ? cream : coral;
    if (fighter.action==Action::Lunge) {
        const Vec tip=at(angle,length);
        const Vec side{-std::sin(angle),std::cos(angle)*.57f};
        const float spread=10*fade;
        const Vec origin=at(angle,18);
        cv.polygon({origin+side*spread,tip,origin-side*spread},alpha(hue,static_cast<Uint8>(125*fade)));
        cv.segment(origin,tip,2,alpha(hue,static_cast<Uint8>(236*fade)));
        return;
    }
    const bool wide=fighter.action==Action::Crosscut || fighter.action==Action::Finisher;
    const float step=wide ? .18f : .133f;
    for (int i=0;i<14;i++) {
        const float a=angle-step*7+i*step;
        const float r=length-9.f*std::abs(i-7)/7;
        const float thickness=(heavy ? 16.f : 10.f)*std::sin((i+1)*pi/15)*fade;
        const auto edge=alpha(hue,static_cast<Uint8>(218*fade));
        cv.polygon({at(a,r-thickness),at(a,r),at(a+step,r),at(a+step,r-thickness*.85f)},
                   alpha(hue,static_cast<Uint8>(83*fade)));
        cv.segment(at(a,r),at(a+step,r),2.f,edge);
    }
}

void warningArc(const Canvas& cv, const Fighter& actor) {
    if (actor.action!=Action::Windup || actor.health<=0) return;
    const Color c=alpha(coral,static_cast<Uint8>(28+45*actor.windup));
    const float angle=static_cast<float>(std::atan2(static_cast<double>(actor.aim.y),actor.aim.x));
    const float half=static_cast<float>(std::acos(static_cast<double>(actor.warningCone)));
    Vec prior=actor.position+Vec{std::cos(angle-half),std::sin(angle-half)}*actor.warningReach;
    for (int i=1;i<=12;++i) {
        const float a=angle-half+half*i/6;
        const Vec end=actor.position+Vec{std::cos(a),std::sin(a)}*actor.warningReach;
        cv.polygon({actor.position,prior,end},c);
        cv.line(prior,end,alpha(coral,162));
        prior=end;
    }
}

constexpr Color fireRed{240,68,31,255};
constexpr Color fireGold{255,161,53,255};
constexpr Color fireCore{255,234,159,255};

void fireLane(const Canvas& cv, const Surge& fire) {
    const bool lit=fire.age>=fire.warning();
    const float warning=std::min(fire.age/fire.warning(),1.f);
    const Vec side{-fire.aim.y,fire.aim.x};
    const auto at=[&](float x,float y) { return fire.position+fire.aim*x+side*y; };
    const float radius=fire.radius;
    cv.polygon({at(0,-radius),at(1100,-radius),at(1100,radius),at(0,radius)},alpha(fireRed,lit ? 72 : 40));
    for (float edge : {-radius,radius}) cv.segment(at(0,edge),at(1100,edge),2,alpha(lit ? fireGold : coral,lit ? 184 : 202));
    if (lit) return;
    for (int x=36;x<1100;x+=48) {
        const auto color=alpha(coral,static_cast<Uint8>(77+120*warning));
        cv.segment(at(x,-12),at(x+15,0),2,color);
        cv.segment(at(x+15,0),at(x,12),2,color);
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

void drake(const Canvas& cv, const Fighter& actor, const Surge* fire) {
    const bool dead=actor.health<=0;
    const float fall=dead ? ease(actor.fall/.43f) : 0;
    const float face=actor.facing.x<0 ? -1.f : 1.f;
    const float pulse=std::sin(actor.gait*.74f);
    const float stride=actor.pace*std::sin(actor.gait);
    const float flap=(1-fall)*(pulse*(5+14*actor.pace)+(fire ? 10 : 0));
    float lean=0, lift=0, jaw=2;
    if (fire) {
        const bool firing=fire->age>=fire->warning();
        const float charge=ease(fire->age/fire->warning());
        lean=firing ? 16.f : -11*charge;
        lift=firing ? -1.f : -9*charge;
        jaw=firing ? 17.f : 3+7*charge;
    } else if (actor.action==Action::Strike) {
        lean=16;
        jaw=8;
    } else if (actor.action==Action::Windup) {
        lean=-10*actor.windup;
    }
    const auto joint=[&](float x,float y) { return actor.position+Vec{(x+17*fall)*face,y*(1-fall*.77f)}; };
    const auto head=[&](float x,float y) { return joint(x+lean,y+lift); };
    const auto lit=[&](Color color) { return blend(color,cream,std::min(.28f,actor.flash)); };
    const Color hide=lit({45,83,98,255}), scale=lit({68,117,131,255}), edge{141,187,172,255};
    const Color shadow{27,49,65,255}, bone{177,180,143,255};

    cv.disk(joint(-11,3),83,14,alpha(outline,185));
    warningArc(cv,actor);
    cv.segment(joint(-25,-39),joint(-69,-31+4*pulse),18,outline);
    cv.segment(joint(-69,-31+4*pulse),joint(-106,-24+6*pulse),13,outline);
    cv.segment(joint(-106,-24+6*pulse),joint(-132,-35+8*pulse),8,outline);
    cv.segment(joint(-25,-40),joint(-69,-32+4*pulse),12,hide);
    cv.segment(joint(-69,-32+4*pulse),joint(-106,-25+6*pulse),8,scale);
    cv.polygon({joint(-107,-23+6*pulse),joint(-125,-40+8*pulse),joint(-141,-44+8*pulse),joint(-130,-29+8*pulse)},scale);
    for (int i=0;i<4;i++) {
        const float x=-74-i*11.f, y=-34+i*2.f+5*pulse;
        cv.polygon({joint(x+6,y),joint(x-3,y-9+i),joint(x-7,y+3)},edge);
    }

    const auto wing=[&](Vec root, Vec wrist, const std::array<Vec,4>& tips, Color membrane, Color rib) {
        cv.polygon({root,wrist,tips.front()},membrane);
        for (std::size_t i=0;i+1<tips.size();i++) {
            const Vec notch=interpolate(tips[i],tips[i+1],.53f)+Vec{11*face,-11}*(1-fall);
            const Color tint=blend(membrane,shadow,static_cast<float>(i)*.16f);
            cv.polygon({wrist,tips[i],notch},tint);
            cv.polygon({wrist,notch,tips[i+1]},blend(tint,rib,.12f));
            cv.line(tips[i],notch,outline);
            cv.line(notch,tips[i+1],outline);
        }
        cv.polygon({wrist,tips.back(),root},blend(membrane,shadow,.4f));
        for (const Vec tip : tips) cv.segment(wrist,tip,2.7f,rib);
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
    leg(-35,-stride*18,false);
    leg(20,stride*21,false);
    wing(joint(17,-60),joint(-23,-109-flap),
         {joint(-101,-130-flap),joint(-105,-83-flap*.76f),joint(-70,-55-flap*.40f),joint(-27,-50)},
         {87,71,109,255},scale);
    cv.polygon({joint(-23,-110-flap),joint(-33,-122-flap),joint(-13,-107-flap)},edge);

    cv.polygon({joint(15,-35),joint(21,-62),head(42,-83),head(65,-77),head(61,-57),joint(31,-32)},outline);
    cv.polygon({joint(20,-40),joint(26,-61),head(44,-79),head(60,-75),head(56,-58),joint(30,-37)},scale);
    for (int i=0;i<3;i++) cv.segment(head(42+i*5.f,-72-i*4.f),joint(30+i*4.f,-52+i*3.f),3,hide);
    if (fire) fireBreath(cv,*fire,head(87,-65));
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
    cv.disk(head(88,-73),2,2,outline);
    if (!dead) bar(cv,{actor.position.x-47,actor.position.y+16},94,actor.health/actor.maxHealth,coral,4);
}

void figure(const Canvas& cv, const Fighter& actor, int style, bool gore, float size=1.f) {
    const bool princess=style==princessStyle;
    const bool player=style==0 || princess, raker=style==1, shell=style==2 || style==5, wisp=style==3;
    const bool keeper=style==4 || style==6;
    const bool gorgon=style==7;
    const bool dead=actor.health<=0;
    const bool warning=actor.action==Action::Windup && !dead;
    const float collapse=dead ? ease(actor.fall/.43f) : 0;
    const auto& c=princess ? princessCostume : costumes[style];
    const float scale=c.scale*size;
    const float front=actor.facing.x<0 ? -1.f : 1.f;
    const float stride=actor.pace*std::sin(actor.gait);
    const float floatHeight=wisp ? 12+5*std::sin(actor.gait*.8f) : 0;
    const auto p=pose(actor,stride*25);
    const float bounce=std::sin(actor.gait*2)*actor.pace*2.f+(1-actor.pace)*std::sin(actor.gait)*1.4f;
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
        return blend(color,cream,std::min(.34f,actor.flash*1.1f));
    };
    const auto limb=[&](Vec from,Vec bend,Vec end,float width) {
        cv.segment(from,bend,width+3,outline); cv.segment(bend,end,width+3,outline);
        cv.segment(from,bend,width,lit(c.shade)); cv.segment(bend,end,width-2,lit(c.cloth));
    };
    if (rolling) {
        for (int i=3;i>0;i--)
            cv.disk(actor.position-actor.aim*(i*16.f)+Vec{0,3},27-i*4.f,5,alpha(moss,27-i*4));
    }
    cv.disk(actor.position+Vec{19*collapse*fallSide,3},29*scale+14*collapse,8*scale,alpha(outline,171));
    if (dead && wisp && collapse>.78f) {
        cv.disk(actor.position,20,6,alpha(c.accent,65),false);
        return;
    }
    if (warning) {
        warningArc(cv,actor);
        cv.disk(actor.position,29*scale,10*scale,alpha(coral,147),false);
    }
    const float flutter=(5*std::sin(actor.gait*1.4f)+8*actor.pace)*(1-collapse);
    if (princess) {
        cv.polygon({top(-19,-56),top(3,-53),joint(7,-14),joint(-20-flutter,-6),joint(-36-flutter,-16)},outline);
        cv.polygon({top(-17,-54),top(0,-51),joint(3,-16),joint(-20-flutter,-9),joint(-32-flutter,-17)},lit(c.cloth));
        cv.polygon({top(-17,-54),top(-10,-52),joint(-12-flutter,-17),joint(-32-flutter,-17)},lit(c.shade));
        cv.segment(joint(-31-flutter,-17),joint(-20-flutter,-9),1.6f*scale,c.accent);
        cv.segment(joint(-20-flutter,-9),joint(3,-16),1.6f*scale,c.accent);
    } else if (player || keeper || wisp) {
        const float tail=wisp ? 7.f : keeper ? 14.f : 2.f;
        for (int i=0;i<3;i++) {
            const float x=-20+i*11.f, y=-11+i*3.f;
            cv.polygon({top(x,-56),top(x+14,-53),joint(x+9,y),joint(x-flutter*.84f,y+tail),
                        joint(x-11-flutter,y-12)},i%2==0 ? c.shade : c.cloth);
            cv.line(top(x+4,-50),joint(x-3-flutter*.7f,y+tail-4),alpha(c.edge,100));
        }
    }
    if (gorgon) {
        Vec previous=top(-7,-33);
        for (int i=1;i<=9;i++) {
            const Vec end=joint(-5-i*5.2f,-27+i*3.4f+std::sin(actor.gait+i*.65f)*9);
            const float width=23-i*1.95f;
            cv.segment(previous,end,width+3,outline);
            cv.segment(previous,end,width,lit(c.cloth));
            cv.segment(interpolate(previous,end,.42f),end,width*.42f,lit(c.plate));
            previous=end;
        }
    } else if (!wisp) {
        for (int i : {-1,1}) {
            const float step=stride*16*i;
            const Vec foot=joint(i*10+step,-std::max(0.f,step*.43f));
            const Vec knee=joint(i*10+step*.65f+4,-15+p.drop*.40f);
            limb(top(i*8-lean*.55f,-29),knee,foot,(keeper || shell ? 10.f : 8.f)*scale);
            cv.segment(knee,interpolate(knee,foot,.65f),4*scale,lit(c.plate));
            cv.segment(foot,foot+Vec{9*front*scale,0},5*scale,outline);
            cv.line(foot,foot+Vec{7*front*scale,-1},c.plate);
        }
    } else {
        for (int i=0;i<5;i++) {
            const Vec root=top(-19+i*9.f,-40);
            const Vec tip=joint(-26+i*10.f+std::sin(actor.gait+i)*11,-8+i%2*13.f);
            cv.polygon({root,root+Vec{9*front,2},tip},alpha(c.edge,125));
        }
    }

    const bool headVisible=!gore || !dead || actor.death!=Death::Cleave;
    if (princess && headVisible) {
        const Vec braid=top(-19-flutter*.44f,-63);
        const Vec tail=top(-24-flutter*.9f,-42);
        cv.segment(top(-9,-75),braid,11*scale,outline);
        cv.segment(braid,tail,9*scale,outline);
        cv.segment(top(-10,-74),braid,7*scale,{94,53,53,255});
        cv.segment(braid,tail,5*scale,{127,69,55,255});
        cv.diamond(tail,3*scale,c.accent);
    }
    if (princess) {
        cv.polygon({top(-20,-55),top(1,-64),top(19,-53),top(12,-36),top(18,-23),top(-19,-26),top(-13,-38)},outline);
        cv.polygon({top(-16,-54),top(1,-60),top(15,-51),top(10,-38),top(-9,-38)},lit(c.plate));
        cv.polygon({top(-21,-54),top(-16,-62),top(-5,-56),top(-12,-47)},lit(c.plate));
        cv.polygon({top(8,-57),top(17,-57),top(23,-51),top(16,-44)},lit(c.plate));
        cv.segment(top(-13,-54),top(1,-45),2*scale,c.edge);
        cv.segment(top(1,-45),top(12,-52),2*scale,c.edge);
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
        }
    } else if (raker) {
        for (int i=0;i<4;i++) {
            const float y=-59+i*6.f;
            cv.polygon({top(-18,y+4),top(-30,y-7),top(-11,y-1)},lit(i%2==0 ? c.edge : c.plate));
            cv.segment(top(-10,y+6),top(13,y),2*scale,c.shade);
        }
    } else if (!princess) {
        cv.polygon({top(-24,-56),top(-15,-63),top(14,-56),top(18,-49),top(-6,-43)},lit(c.plate));
        cv.line(top(-21,-55),top(-14,-60),c.edge);
        cv.segment(top(11,-53),top(-9,-32),4*scale,c.shade);
        cv.segment(top(-17,-34),top(14,-32),4*scale,outline);
        cv.diamond(top(0,-34),3*scale,c.accent);
        for (int i=0;i<3;i++) cv.diamond(top(-10+i*7.f,-47-i*2.f),1.25f*scale,c.edge);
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
        cv.polygon({top(-11,-69),top(-10,-78),top(-3,-83),top(9,-81),top(12,-75),top(1,-75),top(-5,-66),top(-8,-61)},lit({93,48,53,255}));
        cv.polygon({top(-10,-76),top(-7,-82),top(-3,-78),top(3,-86),top(7,-78),top(12,-82),top(12,-74),top(-6,-73)},lit(c.accent));
        cv.diamond(top(3,-78),2.1f*scale,c.cloth);
        cv.segment(top(6,-70),top(10,-71),1.2f*scale,outline);
        cv.diamond(top(-3,-63),1.6f*scale,c.accent);
    } else if (headVisible) {
        const Vec head=top(raker ? 12.f : 2.f,-67);
        cv.disk(head,13*scale,(wisp ? 13 : 11)*scale,outline);
        cv.polygon({top(-9,-66),top(-7,-77),top(7,-79),top(14,-70),top(15,-63),top(2,-56)},lit(c.plate));
        cv.polygon({top(-6,-72),top(12,-70),top(14,-64),top(5,-61),top(-1,-64)},outline);
        cv.segment(top(3,-69),top(12,-68),2.3f*scale,c.accent);
        cv.line(top(-4,-75),top(6,-77),c.edge);
        if (raker) {
            cv.polygon({top(6,-65),top(14,-70),top(24,-66),top(21,-59),top(11,-56)},lit(c.edge));
            cv.polygon({top(17,-60),top(22,-60),top(20,-54)},bone);
            cv.segment(top(17,-65),top(23,-64),2,outline);
        }
        if (gorgon) {
            for (int i=0;i<7;i++) {
                const float f=static_cast<float>(i);
                const Vec root=top(-11+f*3.7f,-75);
                const Vec bend=top(-28+f*7.7f,-84-std::sin(f*.70f)*13);
                const Vec end=top(-32+f*9.2f,-90-std::sin(actor.gait+f)*8);
                cv.segment(root,bend,5*scale,outline);
                cv.segment(bend,end,5*scale,outline);
                cv.segment(root,bend,3.2f*scale,c.cloth);
                cv.segment(bend,end,3.2f*scale,c.plate);
                cv.diamond(end,3.5f*scale,c.accent);
            }
        }
        if (shell || keeper) {
            cv.polygon({top(-8,-72),top(-21,-91),top(1,-78)},c.plate);
            cv.polygon({top(5,-76),top(17,-91),top(13,-74)},c.edge);
            if (keeper) cv.polygon({top(-3,-74),top(0,-99),top(6,-78)},c.accent);
        }
        if (player) {
            cv.polygon({top(-15,-72),top(-6,-78),top(9,-77),top(-3,-73),top(-9,-61)},c.shade);
            cv.line(top(-12,-63),top(-17,-54),c.edge);
        }
    } else {
        cv.disk(top(1,-58),9*scale,4*scale,bloodDark);
        cv.segment(top(-6,-58),top(8,-57),2*scale,blood);
    }

    const float raised=ease(actor.shieldRaise)*(1-collapse);
    const float rebound=actor.shieldImpact*raised;
    const Vec elbow=interpolate({-22,-43},{4,-43},raised);
    const Vec offhand=interpolate({-23-stride*3,-28},{24-7*rebound,-48},raised);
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
    limb(top(15,-53),top(18+(p.hand.x-20)*.50f,-45),grip,(shell || keeper ? 11.f : 8.f)*scale);
    if (wisp) {
        cv.disk(grip,10*scale,10*scale,alpha(c.accent,57));
        cv.diamond(grip,5*scale,c.edge);
    } else {
        const Vec tip=joint(p.hand.x+std::cos(p.blade)*(keeper ? 62 : 38),
            p.hand.y+lift+std::sin(p.blade)*(keeper ? 62 : 38));
        const Vec basePoint=interpolate(grip,tip,.20f);
        const Vec axis=unit(tip-grip), normal{-axis.y,axis.x};
        cv.segment(grip,tip,(keeper ? 7 : 6)*scale,outline);
        cv.segment(grip,basePoint,4*scale,c.shade);
        if (shell) {
            cv.segment(basePoint,tip,3*scale,c.plate);
            cv.polygon({tip-normal*11,tip+axis*6,tip+normal*12,tip-axis*12},c.plate);
            cv.segment(tip-normal*10,tip+axis*5,2,c.edge);
        } else {
            const Vec wide=interpolate(basePoint,tip,.72f);
            cv.polygon({basePoint-normal*3,wide-normal*(raker ? 7.f : 4.f),tip,wide+normal*4,basePoint+normal*3},c.plate);
            cv.segment(basePoint-normal*2,tip,actor.charged ? 3 : 2,actor.charged ? teal : c.edge);
            cv.segment(basePoint-normal*8,basePoint+normal*8,3*scale,c.accent);
            if (gore && actor.stainedBlade) cv.segment(wide+normal*2,tip,2,alpha(blood,190));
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
        cv.polygon({shield(0,-16),shield(12,-13),shield(12,3),shield(7,10),shield(0,15)},
                    blend(face,outline,.32f));
        if (princess) {
            cv.segment(shield(-8,0),shield(8,0),1.5f*scale,rim);
            cv.segment(shield(0,-11),shield(0,10),1.5f*scale,rim);
            cv.segment(shield(-5,-6),shield(5,6),1.4f*scale,rim);
            cv.segment(shield(5,-6),shield(-5,6),1.4f*scale,rim);
        } else {
            cv.segment(shield(-9,-7),shield(0,-11),2*scale,rim);
            cv.segment(shield(0,-11),shield(9,-7),2*scale,rim);
        }
        cv.diamond(shield(0,0),4*scale,actor.guard==1 ? teal : rim);
        cv.disk(shield(-12,-13),1.5f,1.5f,cream);
        cv.disk(shield(12,-13),1.5f,1.5f,cream);
    }
    if (!dead) slash(cv,actor,player);
    if (warning) text(cv,top(-4,keeper || shell ? -109.f : -94.f),"!",2,coral);
    if (!player && !dead) bar(cv,{actor.position.x-23,actor.position.y+13},46,actor.health/actor.maxHealth,warning ? coral : amber,4);
}

void atmosphere(const Canvas& cv, float time, int theme) {
    const bool embers=theme==5 || theme==6;
    const bool spray=theme==7 || theme==8;
    const Color tint=embers ? amber : spray ? teal : muted;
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

    for (int i=0;i<static_cast<int>(playableCharacters.size());i++) {
        const auto character=playableCharacters[i];
        const bool princess=character==Character::WarPrincess;
        const bool active=menu==i;
        const float x=characterCardX+i*characterCardPitch;
        const float middle=x+characterCardWidth*.5f;
        const Color accent=princess ? amber : teal;
        cv.rect(x,characterCardY,characterCardWidth,characterCardHeight,pane);
        cv.disk({middle,223},85,85,alpha(accent,active ? 25 : 14));
        cv.disk({middle,223},92,92,alpha(accent,active ? 92 : 51),false);
        cv.disk({middle,223},95,95,alpha(accent,31),false);

        Fighter preview;
        preview.position={middle,322};
        preview.facing={princess ? -1.f : 1.f,0};
        preview.gait=time*1.7f+i;
        figure(cv,preview,playerStyle(character),false,2.0f);

        cv.rect(x,339,characterCardWidth,73,active ? blend(pane,accent,.13f) : pane);
        cv.line({x,339},{x+characterCardWidth,339},active ? accent : rule);
        center(cv,middle,353,characterName(character),3,active ? accent : cream);
        center(cv,middle,388,princess ? "FEMALE" : "MALE",1,muted);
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
    text(cv,{852,310},std::to_string(run.health)+" / 100",1,cream);
    bar(cv,{730,324},210,run.health/100.f,teal,7);
    text(cv,{730,346},"SALVAGE " + std::to_string(run.salvage),1,cream);
    text(cv,{854,346},"FLARES " + std::to_string(run.flares),1,cream);
    const auto gear=[&](Gear item,float y,const char* label) {
        const int rank=run.rank(item);
        const bool enabled=rank<2 && run.salvage>=run.price(item);
        cv.rect(730,y,210,23,enabled ? Color{27,61,62,255} : pane);
        cv.frame(730,y,210,23,enabled ? moss : rule);
        text(cv,{738,y+8},label,1,enabled ? teal : muted);
        text(cv,{840,y+8},std::to_string(rank)+"/2",1,cream);
        const auto cost=rank==2 ? std::string("MAX") : std::to_string(run.price(item))+" SALVAGE";
        text(cv,{933-textWidth(cost,1),y+8},cost,1,enabled ? amber : muted);
    };
    gear(Gear::Blade,368,"U TEMPER BLADE");
    gear(Gear::Coat,395,"I REINFORCE COAT");
    const bool replay=selected>0 && run.done(selected);
    if (lantern) {
        button(cv,730,430,210,carrying ? "DELIVER STONE" : run.warpstoneDelivered ? "BEACON LIT" : "LANTERN LOCKED",
               carrying,carrying);
    } else {
        button(cv,730,430,210,open ? "CROSS [ENTER]" : replay ? "REPLAY [ENTER]" : run.done(selected) ? "AREA SECURED"
            : keysRequired ? "COURT LOCKED" : "ROUTE CLOSED",open || replay,open || replay);
    }
    text(cv,{25,500},lantern ? (carrying ? "ARROWS SELECT  /  ENTER DELIVER" : "ARROWS SELECT")
        : "ARROWS SELECT  /  ENTER CROSS",1,cream);
    text(cv,{285,500},"R FIELD KIT - 2 SALVAGE",1,run.salvage>=2 && run.health<100 ? teal : muted);
    text(cv,{485,500},"Q/E REGIONS",1,muted);
    text(cv,{616,500},"ESC TITLE",1,muted);
    const bool nearby=trail.site>=chapter.first && trail.site<=chapter.mapEnd();
    text(cv,{730,500},nearby ? trail.hunting ? "DRAKE HUNTING" : "DRAKE PATROLLING"
        : run.highTide() ? "SURGES IN EXPOSED RUINS" : "TIDE SHIFTS EVERY 2 WINS",
        1,nearby ? (trail.hunting ? coral : teal) : run.highTide() ? coral : muted);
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
    if (options.gore) stains(world,battle);
    constexpr std::array<Color,4> powerColors{{{238,120,128,255},{138,226,194,255},{255,177,73,255},{184,189,249,255}}};
    constexpr std::array<const char*,4> powerNames{"VITALITY","STAMINA","FURY","WARD"};
    constexpr std::array<const char*,4> powerSymbols{"+","S","F","W"};
    const bool collecting=battle.collecting();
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
    if (!collecting) drawPickups();
    const Surge* fire=nullptr;
    for (const auto& surge : battle.surges) {
        if (surge.age<0) continue;
        const bool live=surge.age>=surge.warning();
        if (surge.kind==TerrainHazard::Fire) {
            fire=&surge;
            fireLane(world,surge);
            continue;
        }
        const Color c=surge.kind==TerrainHazard::Cinders ? (live ? amber : coral) : live ? teal : coral;
        const float progress=std::min(surge.age/surge.warning(),1.f);
        if (surge.beam()) {
            const Color beamColor=live ? Color{222,246,139,255} : Color{188,225,101,255};
            const Vec end=surge.position+surge.aim*1100;
            const Vec side=Vec{-surge.aim.y,surge.aim.x}*surge.radius;
            world.polygon({surge.position-side,end-side,end+side,surge.position+side},alpha(beamColor,live ? 142 : 51));
            world.line(surge.position-side,end-side,alpha(beamColor,231));
            world.line(surge.position+side,end+side,alpha(beamColor,231));
            world.segment(surge.position,surge.position+surge.aim*(160+progress*760),live ? 12 : 2,alpha(beamColor,180));
            continue;
        }
        if (surge.kind==TerrainHazard::Current) {
            const float x=surge.vertical ? surge.position.x-surge.radius : 106.f;
            const float y=surge.vertical ? 247.f : surge.position.y-surge.radius;
            const float w=surge.vertical ? surge.radius*2 : 748.f;
            const float h=surge.vertical ? 197.f : surge.radius*2;
            world.rect(x,y,w,h,alpha(c,live ? 124 : 37));
            world.frame(x,y,w,h,alpha(c,207));
            for (float j=10;j<(surge.vertical ? h : w)-12;j+=28) {
                const Vec from=surge.vertical ? Vec{x+w*.5f,y+j} : Vec{x+j,y+h*.5f};
                const Vec tip=from+(surge.vertical ? Vec{0,6+7*progress} : Vec{6+7*progress,0});
                world.line(from,tip,alpha(c,156));
            }
            continue;
        }
        world.disk(surge.position,surge.radius,surge.radius,alpha(c,live ? 70 : 23));
        world.disk(surge.position,surge.radius,surge.radius,alpha(c,180),false);
        world.disk(surge.position,std::max(1.f,surge.radius*progress),
                std::max(1.f,surge.radius*progress),alpha(c,161),false);
        if (surge.kind==TerrainHazard::Cinders && live) {
            for (int i=0;i<8;i++) {
                const float a=i*pi/4;
                const Vec p=surge.position+Vec{std::cos(a),std::sin(a)}*(surge.age-.77f)*surge.radius*1.6f;
                world.diamond(p,5-(surge.age-surge.warning())*8,amber);
            }
        }
    }
    struct Layer { const Fighter* fighter; int style; };
    std::vector<Layer> layers{{&battle.player,playerStyle(battle.character)}};
    layers.reserve(1 + battle.enemies.size());
    for (const auto& enemy : battle.enemies) layers.push_back({&enemy.body,1+static_cast<int>(enemy.type)});
    std::sort(layers.begin(),layers.end(),[](const Layer& a,const Layer& b) {
        return a.fighter->position.y < b.fighter->position.y;
    });
    if (battle.riposte>0) {
        world.disk(battle.player.position,34,11,alpha(teal,184),false);
        world.diamond(battle.player.position+Vec{0,16},3,teal);
    }
    for (const auto& layer : layers) {
        if (layer.style==drakeStyle) drake(world,*layer.fighter,fire);
        else figure(world,*layer.fighter,layer.style,options.gore);
    }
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
    text(cv,{170,16},std::to_string(static_cast<int>(std::ceil(battle.player.health)))+" / 100",1,cream);
    bar(cv,{23,30},205,battle.player.health/100,teal,8);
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
    } else if (fire) {
        center(cv,480,53,"FIRE BREATH",2,fire->age<fire->warning() ? coral : amber);
    } else if (lesson<0) {
        const auto tide=battle.rising ? "HIGH TIDE" : "LOW TIDE";
        center(cv,480,55,replay ? std::string("REPLAY / ")+tide : tide,1,battle.rising ? coral : teal);
    }
    if (battle.totalWaves>1)
        center(cv,(battle.riposte>0 || battle.followTime>0) ? 619.f : 480.f,69,
            "WAVE " + std::to_string(battle.wave) + " / " + std::to_string(battle.totalWaves),1,amber);
    if (battle.node==finalNode)
        center(cv,612,69,"PHASE "+std::to_string(battle.medusaPhase)+" / 3",1,amber);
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
            "J J K / X X Y. PRESS THE NEXT ATTACK WHEN THE BLADE HITS.",
            "LIGHT ATTACKS ARE QUICK. HEAVY ATTACKS CAN STAGGER."
        };
        cv.rect(243,113,474,62,pane);
        cv.frame(243,113,474,62,rule);
        center(cv,480,124,goals[lesson],2,teal);
        center(cv,480,151,hints[lesson],1,cream);
    }
    for (std::size_t i=battle.waveStart;i<battle.enemies.size();i++) {
        const auto& enemy=battle.enemies[i];
        const float row=static_cast<float>(i-battle.waveStart)*35;
        text(cv,{733,15+row},battle.node==mirrorWarden ? "MIRROR WARDEN" : enemyName(enemy.type),1,cream);
        bar(cv,{733,29+row},203,enemy.body.health/enemy.body.maxHealth,coral,6);
    }
    cv.rect(0,476,960,64,pane);
    cv.line({0,476},{960,476},rule);
    text(cv,{24,493},"WASD MOVE",1,cream);
    text(cv,{133,493},"J LIGHT",1,cream);
    text(cv,{224,493},"K HEAVY",1,cream);
    text(cv,{315,493},"L GUARD",1,cream);
    text(cv,{405,493},"SPACE DODGE",1,cream);
    text(cv,{546,493},"F FLARE  "+std::to_string(battle.flares),1,battle.flares>0 ? amber : muted);
    text(cv,{824,493},"ESC PAUSE",1,muted);
    text(cv,{24,515},"PAD  X LIGHT  /  Y HEAVY  /  RB GUARD  /  A DODGE  /  B FLARE",1,muted);
    text(cv,{568,515},"J J K CHAIN  /  FORWARD + HEAVY TO LUNGE",1,muted);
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
