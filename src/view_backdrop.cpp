#include "view_backdrop.hpp"

// Every scene is painted by hand-written code from short color ramps. Tones are picked from the
// ramps with an ordered dither, so a gradient reads as deliberate pixel art instead of noise, and
// each place keeps to a palette of its own.
namespace tideward::drawing {

namespace {

constexpr Color rgb(std::uint32_t value) {
    return {static_cast<Uint8>(value>>16),static_cast<Uint8>(value>>8),static_cast<Uint8>(value),255};
}

float threshold(int x, int y) {
    constexpr std::array<int,16> order{0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5};
    return (order[(y&3)*4+(x&3)]+.5f)/16;
}

struct Ramp {
    std::array<Color,8> tones;

    Color pick(float tone, int x, int y, float spread=.7f) const {
        const float level=std::clamp(tone,0.f,1.f)*7+(threshold(x,y)-.5f)*spread;
        return tones[static_cast<std::size_t>(std::clamp(static_cast<int>(std::floor(level+.5f)),0,7))];
    }
    Color flat(float tone) const { return pick(tone,0,0,0); }
};

constexpr Ramp ramp(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d,
                    std::uint32_t e, std::uint32_t f, std::uint32_t g, std::uint32_t h) {
    return {{rgb(a),rgb(b),rgb(c),rgb(d),rgb(e),rgb(f),rgb(g),rgb(h)}};
}

struct Look {
    SceneLight light;
    Ramp sky, stone, floor;
    Color haze;
    float zenith, dusk, curve;    // sky tones from top to horizon
    float halo, haloRadius, disc;
    float cloud, cloudTone;       // density above which clouds form, and how bright they are
};

const std::array<Look,themeCount>& looks() {
    static const std::array<Look,themeCount> table{{
        // Silt Quay: a moonlit harbor.
        {{{157,60},{214,232,206,255},{112,128,158,255},106},
         ramp(0x0a1026,0x101b38,0x182b4d,0x204362,0x2f6377,0x558a8e,0x9bbba5,0xf3ecc6),
         ramp(0x0b1220,0x131f30,0x1c2f40,0x294654,0x3d6269,0x628781,0x9ab6a0,0xe3e6c4),
         ramp(0x0d1523,0x152232,0x203342,0x2e4753,0x436069,0x648280,0x96b1a0,0xe4e7c6),
         {44,86,104,255}, .06f,.52f,1.5f, .44f,96,17, .52f,.16f},
        // Salt Orchard: violet dusk over bleached trees.
        {{{320,52},{255,206,176,255},{132,118,160,255},106},
         ramp(0x1a1233,0x2a1b4b,0x422a66,0x653b78,0x945382,0xc9767f,0xf0a585,0xffe0b0),
         ramp(0x1a132c,0x2a2042,0x40315a,0x5d4a74,0x84709a,0xb29fb6,0xdccbcd,0xfff1e2),
         ramp(0x1b1530,0x292042,0x3a2e54,0x4f4167,0x6b5b7c,0x8f7f95,0xb9a9b1,0xefdfd6),
         {138,88,134,255}, .10f,.74f,1.25f, .32f,104,13, .50f,.13f},
        // Bell Reef: a drowned abbey in green mist.
        {{{118,52},{226,242,190,255},{112,146,136,255},106},
         ramp(0x061b20,0x0b2c30,0x124340,0x1d5e52,0x378066,0x6da87f,0xb0d49c,0xf0f6cc),
         ramp(0x07161a,0x0e2628,0x183b39,0x27544a,0x416f5b,0x679270,0x9dbd8c,0xe0ecb8),
         ramp(0x09191d,0x112a2c,0x1b3e3b,0x29534a,0x3f6a58,0x618a6c,0x92b388,0xdbe8b6),
         {60,124,104,255}, .08f,.60f,1.3f, .36f,100,15, .47f,.15f},
        // The Floodgate: a storm breaking over the dam.
        {{{320,64},{255,176,138,255},{128,120,146,255},106},
         ramp(0x12132a,0x20193c,0x3b2247,0x642c4c,0x973c4b,0xcc5c48,0xf0954f,0xffd98a),
         ramp(0x10131f,0x1b202e,0x2a3040,0x3e4454,0x59606a,0x7f8283,0xb3ab9b,0xf0dcb8),
         ramp(0x12151f,0x1d222c,0x2b313b,0x3d434c,0x55595e,0x777673,0xa79e8e,0xe9d3ae),
         {116,62,82,255}, .08f,.66f,1.2f, .30f,96,14, .44f,.05f},
        // Title: the lighthouse under a great moon.
        {{{373,87},{214,236,220,255},{124,140,164,255},153},
         ramp(0x0a1126,0x101c3a,0x17304f,0x1f4b66,0x32707f,0x5d9a97,0xa3c8ac,0xf4efca),
         ramp(0x0a121f,0x121f2f,0x1b3040,0x284855,0x3d666c,0x638c86,0x9dbaa3,0xe6e8c6),
         ramp(0x0b131f,0x122030,0x1b303f,0x284551,0x3c5f67,0x5f8280,0x94b19f,0xe3e6c4),
         {52,98,112,255}, .05f,.50f,1.6f, .40f,130,55, .53f,.17f},
        // Kiln Road: lava country.
        {{{320,60},{255,170,86,255},{140,104,112,255},106},
         ramp(0x150a16,0x280e1e,0x471424,0x761e24,0xae3822,0xe06320,0xffa233,0xffe58c),
         ramp(0x100a11,0x1d1219,0x2f1d23,0x47292a,0x673c33,0x935641,0xc98350,0xffd083),
         ramp(0x110c13,0x1b141c,0x291f27,0x3a2d33,0x524043,0x725a55,0xa07f69,0xe6bf8a),
         {150,54,36,255}, .08f,.72f,1.05f, .20f,90,12, .47f,.02f},
        // The forge halls: iron, brick and furnace light.
        {{{157,96},{255,190,104,255},{136,112,116,255},106},
         ramp(0x100b10,0x1c1217,0x2e1b20,0x472826,0x6d3b29,0xa25a2d,0xe38f38,0xffd676),
         ramp(0x0f0c11,0x1a151a,0x2a2125,0x3e302f,0x5a463c,0x82634b,0xb98d5c,0xf6cf87),
         ramp(0x100e13,0x1a181d,0x28252a,0x3a3638,0x524c49,0x736960,0xa18f77,0xe6cb99),
         {104,50,34,255}, .12f,.40f,1.f, .46f,120,0, .80f,.02f},
        // The Deep: sunken steps under a far surface.
        {{{320,-10},{170,240,224,255},{104,138,176,255},106},
         ramp(0x030c20,0x061934,0x0a2b4f,0x0f4470,0x176790,0x2f95ab,0x69c9c0,0xc6f8df),
         ramp(0x04101f,0x081e34,0x0f324d,0x194c68,0x2a6d82,0x4b9599,0x86c4ae,0xd2f4d0),
         ramp(0x06142a,0x0c243f,0x143854,0x1f5069,0x326c7e,0x528f92,0x88baa5,0xd0eec8),
         {24,86,122,255}, .56f,.24f,.8f, .30f,170,0, .90f,.05f},
        // The Sunken Court: violet water and crystal light.
        {{{157,-6},{188,226,255,255},{112,116,176,255},106},
         ramp(0x070619,0x100f2f,0x1c1c4e,0x2b3377,0x37569d,0x4a8dbc,0x82cfd4,0xdcfff2),
         ramp(0x080919,0x10122c,0x1b1f45,0x2a3361,0x414f80,0x657ca0,0x9bb6c2,0xe2f5ea),
         ramp(0x0a0b1f,0x131633,0x1f254c,0x2e3966,0x455582,0x677fa0,0x9bb5be,0xe0f2e4),
         {48,54,122,255}, .46f,.22f,.8f, .30f,160,0, .90f,.05f},
        // The Ivory Court: pale marble under an eclipse.
        {{{240,66},{255,240,206,255},{196,184,214,255},106},
         ramp(0x352f5c,0x4f477a,0x74689a,0xa08cb0,0xcbaeba,0xe9cdbd,0xf9e7c9,0xfffae4),
         ramp(0x3b3358,0x564b72,0x786b8e,0x9f90a6,0xc4b5b9,0xe0d3c6,0xf3ead5,0xfffbec),
         ramp(0x433a60,0x5d5277,0x7c7190,0x9b90a6,0xb9afb8,0xd3cac6,0xe9e1d3,0xfdf7e6),
         {206,180,190,255}, .12f,.70f,1.1f, .34f,110,16, .52f,.16f},
        // Medusa's Court: jade ruins and a green eclipse.
        {{{157,60},{214,255,150,255},{116,138,134,255},106},
         ramp(0x0d0e22,0x171937,0x212f4c,0x275257,0x38805c,0x6cb35a,0xb8de68,0xf6fbac),
         ramp(0x0a1219,0x122127,0x1c3536,0x2b4e45,0x456d53,0x6d9462,0xa6c27c,0xe9f3b4),
         ramp(0x0c151b,0x142429,0x1f3837,0x2e4f46,0x456953,0x688960,0x9bb277,0xe4eeb0),
         {52,100,84,255}, .06f,.62f,1.35f, .36f,104,17, .49f,.10f},
    }};
    return table;
}

float smooth(float t) { t=std::clamp(t,0.f,1.f); return t*t*(3-2*t); }

float noise(float x, float y, int seed=0) {
    const int ix=static_cast<int>(std::floor(x)), iy=static_cast<int>(std::floor(y));
    const float a=smooth(x-ix), b=smooth(y-iy);
    const auto at=[&](int i,int j) { return random(ix+i+seed*131,iy+j-seed*57); };
    const float top=at(0,0)*(1-a)+at(1,0)*a, bottom=at(0,1)*(1-a)+at(1,1)*a;
    return top*(1-b)+bottom*b;
}

float fractal(float x, float y, int seed=0) {
    return .56f*noise(x,y,seed)+.29f*noise(x*2.1f+17,y*2.1f+9,seed)+.15f*noise(x*4.3f+31,y*4.3f+5,seed);
}

// A layer of art pixels. Coordinates match the screen; the margin only shows when layers slide.
class Painter {
public:
    static constexpr int left=-sceneMargin, right=artWidth+sceneMargin;

    Painter() : pixels(layerWidth*layerHeight,Color{0,0,0,0}) {}

    static bool inside(int x, int y) { return x>=left && x<right && y>=0 && y<layerHeight; }
    Color at(int x, int y) const { return inside(x,y) ? pixels[index(x,y)] : Color{0,0,0,0}; }
    bool solid(int x, int y) const { return at(x,y).a>127; }
    void put(int x, int y, Color c) {
        if (c.a==0 || !inside(x,y)) return;
        auto& under=pixels[index(x,y)];
        if (c.a==255 || under.a==0) { under=c; return; }
        const float k=c.a/255.f;
        const auto mix=[k](Uint8 a,Uint8 b) { return static_cast<Uint8>(a+(b-a)*k+.5f); };
        under={mix(under.r,c.r),mix(under.g,c.g),mix(under.b,c.b),std::max(under.a,c.a)};
    }

    template <typename Shade> void area(int x0, int y0, int x1, int y1, Shade shade) {
        for (int y=std::max(0,y0);y<std::min(layerHeight,y1);++y)
            for (int x=std::max(left,x0);x<std::min(right,x1);++x) put(x,y,shade(x,y));
    }

    template <typename Shade> void shape(const std::vector<Vec>& points, Shade shade) {
        float top=1e6f, bottom=-1e6f;
        for (Vec p : points) { top=std::min(top,p.y); bottom=std::max(bottom,p.y); }
        std::vector<float> crossings;
        for (int y=std::max(0,static_cast<int>(top)-1);y<=std::min(layerHeight-1,static_cast<int>(bottom)+1);++y) {
            const float scan=y+.5f;
            crossings.clear();
            for (std::size_t i=0;i<points.size();++i) {
                const Vec a=points[i], b=points[(i+1)%points.size()];
                if ((a.y<=scan)==(b.y<=scan)) continue;
                crossings.push_back(a.x+(scan-a.y)*(b.x-a.x)/(b.y-a.y));
            }
            std::sort(crossings.begin(),crossings.end());
            for (std::size_t i=0;i+1<crossings.size();i+=2) {
                const int from=static_cast<int>(std::ceil(crossings[i]-.5f));
                const int to=static_cast<int>(std::ceil(crossings[i+1]-.5f));
                for (int x=std::max(left,from);x<std::min(right,to);++x) put(x,y,shade(x,y));
            }
        }
    }

    void clear(int x, int y) { if (inside(x,y)) pixels[index(x,y)]={0,0,0,0}; }

    template <typename Shade> void oval(Vec c, float rx, float ry, Shade shade) {
        for (int y=static_cast<int>(c.y-ry)-1;y<=c.y+ry+1;++y)
            for (int x=static_cast<int>(c.x-rx)-1;x<=c.x+rx+1;++x) {
                const float dx=(x+.5f-c.x)/rx, dy=(y+.5f-c.y)/ry;
                if (dx*dx+dy*dy<1) put(x,y,shade(x,y));
            }
    }

    template <typename Shade> void stroke(Vec a, Vec b, float from, float to, Shade shade) {
        const Vec along=unit(b-a), across{-along.y,along.x};
        shape({a+across*(from*.5f),b+across*(to*.5f),b-across*(to*.5f),a-across*(from*.5f)},shade);
    }

    void line(Vec a, Vec b, Color c) {
        const int steps=std::max(1,static_cast<int>(std::max(std::abs(b.x-a.x),std::abs(b.y-a.y))));
        for (int i=0;i<=steps;++i) {
            const Vec p=a+(b-a)*(static_cast<float>(i)/steps);
            put(static_cast<int>(std::floor(p.x)),static_cast<int>(std::floor(p.y)),c);
        }
    }

    // Light catches every edge that faces it, and the far side falls into shade.
    void rim(Vec toward, Color light, float strength, Color shade, float depth) {
        const int dx=toward.x>.3f ? 1 : toward.x<-.3f ? -1 : 0, dy=toward.y>.3f ? 1 : toward.y<-.3f ? -1 : 0;
        const auto before=pixels;
        const auto open=[&](int x,int y) { return !inside(x,y) || before[index(x,y)].a<=127; };
        for (int y=0;y<layerHeight;++y) for (int x=left;x<right;++x) {
            if (open(x,y)) continue;
            auto& c=pixels[index(x,y)];
            if ((dx!=0 && open(x+dx,y)) || (dy!=0 && open(x,y+dy))) c=alpha(blend(c,light,strength),c.a);
            else if (dx!=0 && open(x-dx,y)) c=alpha(blend(c,shade,depth),c.a);
        }
    }

    // Mist swallows whatever stands in it, thickest at the ground.
    void mist(float from, float to, Color c, float density) {
        for (int y=static_cast<int>(from);y<layerHeight;++y) for (int x=left;x<right;++x) {
            if (!solid(x,y)) continue;
            const float depth=std::clamp((y-from)/(to-from),0.f,1.f)*density;
            auto& under=pixels[index(x,y)];
            if (under.r>165 && under.r>under.b*2.2f) continue;   // a flame shines through
            const float wave=(noise(x*.035f,y*.14f,77)-.5f)*.35f*depth;
            const int level=static_cast<int>(std::floor((depth+wave)*5+threshold(x,y)));
            under=alpha(blend(under,c,level/5.f),under.a);
        }
    }

    std::vector<Color> take() { return std::move(pixels); }

private:
    static std::size_t index(int x, int y) { return static_cast<std::size_t>(y*layerWidth+x-left); }
    std::vector<Color> pixels;
};

// ---- Sky and water ----

float skyTone(const Look& look, float x, float y) {
    const float t=std::clamp(y/look.light.horizon,0.f,1.f);
    const float r=length(Vec{x,y}-look.light.source);
    const float glow=std::max(0.f,1-r/look.haloRadius);
    return look.zenith+(look.dusk-look.zenith)*std::pow(t,look.curve)+look.halo*glow*glow;
}

void clouds(Painter& p, const Look& look, int seed, float scale=1) {
    const int horizon=static_cast<int>(look.light.horizon);
    p.area(Painter::left,0,Painter::right,horizon,[&](int x,int y) {
        const float u=x*.0125f*scale, v=y*.052f*scale;
        const float away=length(look.light.source-Vec{static_cast<float>(x),static_cast<float>(y)});
        const float clear=std::clamp(1-(away-look.disc)/18,0.f,1.f)*(look.disc>0);
        const float density=fractal(u,v,seed)-clear*(y>look.light.source.y+look.disc*.45f ? .08f : .5f);
        const float body=std::clamp((density-look.cloud)*7,0.f,1.f);
        if (body<=threshold(x,y)*.35f) return Color{0,0,0,0};
        const Vec toward=unit(look.light.source-Vec{static_cast<float>(x),static_cast<float>(y)});
        const float beyond=fractal(u+toward.x*.075f,v+toward.y*.24f,seed);
        const float edge=std::clamp((density-beyond)*6,-.35f,1.f);
        const float near=std::max(0.f,1-away/210);
        return look.sky.pick(skyTone(look,x,y)*.80f+look.cloudTone*(.5f+near)+edge*(.10f+.42f*near),x,y,.5f);
    });
}

void stars(Painter& p, const Look& look, float density, int seed) {
    const int below=static_cast<int>(look.light.horizon*.72f);
    p.area(Painter::left,0,Painter::right,below,[&](int x,int y) {
        const float roll=random(x*3+seed,y*7-seed);
        if (roll<1-density*(1-.7f*y/below)) return Color{0,0,0,0};
        const float tone=skyTone(look,x,y);
        return tone>.42f ? Color{0,0,0,0} : look.sky.flat(tone+.26f+.42f*random(x,y+seed));
    });
    for (int i=0;i<9;++i) {
        const int x=static_cast<int>(random(i,seed+5)*artWidth), y=4+static_cast<int>(random(i,seed+6)*below*.8f);
        if (skyTone(look,x,y)>.36f) continue;
        const Color core=look.sky.flat(.95f), arm=look.sky.flat(skyTone(look,x,y)+.30f);
        p.put(x,y,core);
        for (const auto& d : {Vec{1,0},Vec{-1,0},Vec{0,1},Vec{0,-1}}) p.put(x+static_cast<int>(d.x),y+static_cast<int>(d.y),arm);
    }
}

void moon(Painter& p, const Look& look, float r) {
    const Vec c=look.light.source;
    p.oval(c,r,r,[&](int x,int y) {
        const Vec d{(x+.5f-c.x)/r,(y+.5f-c.y)/r};
        const float seas=fractal(d.x*2.1f+7,d.y*2.1f+3,5);
        const float limb=d.x*.34f+d.y*.30f;
        return look.sky.pick(1.02f-std::max(0.f,limb)*.30f-std::max(0.f,seas-.50f)*1.05f,x,y,.4f);
    });
}

void eclipse(Painter& p, const Look& look, float r) {
    const Vec c=look.light.source;
    p.oval(c,r*2.1f,r*2.1f,[&](int x,int y) {
        const Vec d{x+.5f-c.x,y+.5f-c.y};
        const float q=length(d)/r, angle=std::atan2(d.y,d.x);
        const float ray=noise(angle*3.4f+20,q*.6f,9)*.75f+.25f;
        const float corona=std::clamp((2.05f-q)*ray*1.1f,0.f,1.f);
        return corona<.12f+threshold(x,y)*.25f ? Color{0,0,0,0} : look.sky.pick(.62f+.42f*corona,x,y,.5f);
    });
    p.oval(c,r+1.5f,r+1.5f,[&](int,int) { return look.sky.flat(1); });
    p.oval(c+Vec{.8f,.6f},r,r,[&](int x,int y) { return look.sky.pick(.03f+.10f*noise(x*.2f,y*.2f),x,y,.4f); });
}

// Still water repeats the sky above it, broken into level strokes that shorten with distance.
void water(Painter& p, const Look& look, int from, int to, float chop, int seed) {
    const float horizon=look.light.horizon;
    p.area(Painter::left,from,Painter::right,to,[&](int x,int y) {
        const float depth=(y-horizon)/std::max(1.f,to-horizon);
        const float ripple=noise(x*(.17f-.10f*depth)+y*3.1f,y*1.7f,seed);
        const float swell=noise(x*.035f,y*.45f,seed+3);
        const float near=std::abs(x-look.light.source.x)/(11+46*depth+9*swell);
        const float path=std::max(0.f,1-near);
        float tone=(look.dusk*.62f-.16f*depth)+(ripple-.5f)*chop+(swell-.5f)*.16f;
        tone+=path*(.18f+.62f*(ripple>.42f));
        return look.sky.pick(tone,x,y,.45f);
    });
}

// ---- Building blocks ----

using Outline = std::vector<Vec>;

struct Masonry {
    float course=5, brick=9, wear=.10f;
    int seed=0;
};

// Coursed stone, lit from one side, with a dark joint around every block.
template <typename Tone>
auto masonry(const Ramp& stone, Masonry m, Tone tone) {
    return [=,&stone](int x,int y) {
        const int row=static_cast<int>(std::floor(y/m.course));
        const float along=x+(row&1)*m.brick*.5f+random(row,m.seed+3)*m.brick;
        const int block=static_cast<int>(std::floor(along/m.brick));
        const bool joint=y-row*m.course<1 || along-block*m.brick<1;
        const bool lip=!joint && y-row*m.course<2;
        const float grain=(random(block+m.seed*17,row)-.5f)*.16f+(fractal(x*.09f,y*.09f,m.seed)-.5f)*m.wear*2;
        return stone.pick(tone(x,y)+grain-(joint ? .15f : 0)+(lip ? .05f : 0),x,y,.35f);
    };
}

void ridge(Painter& p, const Ramp& tones, float base, float low, float high, float frequency, int seed,
           float tone, float hazeTone) {
    for (int x=Painter::left;x<Painter::right;++x) {
        const float top=base-low-(high-low)*fractal(x*frequency+40,seed*3.7f,seed);
        for (int y=static_cast<int>(top);y<base;++y) {
            const float fall=(y-top)/std::max(1.f,base-top);
            const float slope=(fractal(x*.07f,y*.10f,seed+4)-.5f)*.10f;
            p.put(x,y,tones.pick(tone+(hazeTone-tone)*fall*fall+slope,x,y,.6f));
        }
    }
}

struct Town {
    float base, low, high, narrow, broad;
    int seed;
    bool spires=true;
};

// Rooftops in silhouette with a few windows still lit.
void town(Painter& p, float from, float to, Town t, Color wall, Color roof, Color window) {
    int i=0;
    for (float x=from;x<to;++i) {
        const float w=t.narrow+random(i,t.seed)*(t.broad-t.narrow), h=t.low+random(i,t.seed+1)*(t.high-t.low);
        const float top=t.base-h, middle=x+w*.5f;
        p.area(static_cast<int>(x),static_cast<int>(top),static_cast<int>(x+w),static_cast<int>(t.base),[&](int,int) { return wall; });
        const float style=random(i,t.seed+2);
        if (t.spires && style>.80f) p.shape({{x-1,top},{middle,top-w*1.9f},{x+w+1,top}},[&](int,int) { return roof; });
        else if (style>.28f) p.shape({{x-1,top},{middle,top-w*.55f},{x+w+1,top}},[&](int,int) { return roof; });
        if (random(i,t.seed+3)>.45f) p.put(static_cast<int>(middle),static_cast<int>(top+h*.35f),window);
        if (random(i,t.seed+4)>.62f) p.put(static_cast<int>(middle-w*.25f),static_cast<int>(top+h*.62f),window);
        x+=w+(random(i,t.seed+5)>.75f ? 3+random(i,t.seed+6)*7 : 0);
    }
}

// Round shaft: brightest a little off its lit edge, dark on the far side, fluted if asked.
float round(float x, float middle, float half, float side) {
    const float across=std::clamp((x+.5f-middle)/half,-1.f,1.f)*side;
    return .66f-.42f*std::abs(across-.42f)-(across<-.35f ? .10f : 0);
}

void pillar(Painter& p, const Ramp& stone, float x, float top, float base, float half, float side, float tone, int seed,
            bool broken=false) {
    const float crown=broken ? 5*random(seed,71) : 0;
    p.shape({{x-half*.86f,top+crown},{x-half*.1f,top-(broken ? 3.f : 0.f)},{x+half*.86f,top+(broken ? 6-crown : 0)},{x+half,base},{x-half,base}},
            [&](int px,int py) {
                const bool flute=(px-static_cast<int>(x)+40)%3==0;
                const bool drum=(py+seed*5)%17==0;
                return stone.pick(tone-.40f+round(px,x,half,side)-(flute ? .06f : 0)-(drum ? .14f : 0)
                    +(fractal(px*.12f,py*.09f,seed)-.5f)*.18f,px,py,.35f);
            });
    const auto slab=[&](float y,float reach,float depth,float lift) {
        p.area(static_cast<int>(std::round(x-half-reach)),static_cast<int>(y),static_cast<int>(std::round(x+half+reach)),static_cast<int>(y+depth),
               [&](int px,int py) { return stone.pick(tone+lift+(py<y+1 ? .20f : -.05f)+(round(px,x,half+reach,side)-.45f)*.5f,px,py,.3f); });
    };
    if (!broken) { slab(top-4,3,2,.04f); slab(top-2,1.5f,2,-.06f); }
    slab(base-5,1.5f,2,-.02f);
    slab(base-3,3,3,.04f);
}

// Wedge-shaped stones around an opening left clear for whatever stands behind.
void arch(Painter& p, const Ramp& stone, Vec spring, float radius, float depth, float rise, float side, float tone, int seed,
          float from=0, float to=pi) {
    constexpr int wedges=13;
    const float outer=radius+depth;
    for (int y=static_cast<int>(spring.y-outer*rise)-2;y<=spring.y;++y)
        for (int x=static_cast<int>(spring.x-outer)-1;x<=spring.x+outer+1;++x) {
            const Vec d{x+.5f-spring.x,(spring.y-y-.5f)/rise};
            const float r=length(d), angle=std::atan2(d.y,d.x);
            if (d.y<0 || angle<from || angle>to) continue;
            const float turn=angle/pi*wedges;
            const int wedge=static_cast<int>(turn);
            const bool key=wedge==wedges/2;
            if (r<radius || r>=outer+(key ? 2 : 0)) continue;
            const bool joint=turn-wedge<.10f;
            const float facing=(std::cos(angle)*side+std::sin(angle)*.8f)*.14f;
            p.put(x,y,stone.pick(tone+facing+(random(wedge,seed)-.5f)*.14f-(joint ? .16f : 0)+(r>=outer-1 ? .12f : r<radius+1 ? -.12f : 0),x,y,.35f));
        }
}

void lantern(Painter& p, Vec at, Color glass, Color iron) {
    const int x=static_cast<int>(at.x), y=static_cast<int>(at.y);
    p.area(x-2,y-1,x+3,y+4,[&](int,int) { return iron; });
    p.area(x-1,y,x+2,y+3,[&](int px,int) { return px==x ? cream : glass; });
    p.put(x,y-2,iron);
}

// Bare wood that forks until it is a twig thick, lit along the side that faces the sky.
void branch(Painter& p, const Ramp& wood, Vec from, float angle, float size, float thick, float side, float tone, int seed) {
    const Vec to=from+Vec{std::cos(angle),std::sin(angle)}*size;
    const Vec bow=interpolate(from,to,.5f)+Vec{-std::sin(angle),std::cos(angle)}*((random(seed,1)-.5f)*size*.34f);
    const auto bark=[&](float lift) { return [&,lift](int x,int y) {
        return wood.pick(tone+lift+(random(x/2+seed,y/3)-.5f)*.14f,x,y,.3f); }; };
    if (thick<1.3f) {
        const Color twig=wood.flat(tone+.05f);
        p.line(from,bow,twig);
        p.line(bow,to,twig);
    } else {
        p.stroke(from,bow,thick,thick*.84f,bark(-.10f));
        p.stroke(bow,to,thick*.84f,thick*.64f,bark(-.10f));
        const Vec lit{side*thick*.24f,-thick*.12f};
        p.stroke(from+lit,bow+lit,thick*.42f,thick*.34f,bark(.24f));
        p.stroke(bow+lit,to+lit,thick*.34f,thick*.22f,bark(.24f));
    }
    if (size<5) return;
    const int forks=2+(random(seed,2)>.62f);
    for (int i=0;i<forks;++i) {
        const float turn=(i-(forks-1)*.5f)*(.62f+.5f*random(seed,3+i))+(random(seed,7+i)-.5f)*.5f;
        branch(p,wood,to,angle+turn,size*(.60f+.20f*random(seed,11+i)),thick*(.52f+.12f*random(seed,15+i)),side,tone,
               seed*3+i*7+1);
    }
}

void grass(Painter& p, const Ramp& tones, float x, float y, float size, int seed, float tone) {
    const int blades=5+static_cast<int>(random(seed,9)*5);
    for (int i=0;i<blades;++i) {
        const float root=x+(i-blades*.5f)*1.5f, bend=(random(seed,i)-.45f)*size*.8f, h=size*(.45f+.65f*random(seed+3,i));
        const Color c=tones.flat(tone+(random(seed,i+20)-.4f)*.24f);
        p.line({root,y},{root+bend*.35f,y-h*.6f},c);
        p.line({root+bend*.35f,y-h*.6f},{root+bend,y-h},c);
    }
}

void boulder(Painter& p, const Ramp& stone, Vec c, float rx, float ry, float side, float tone, int seed) {
    Outline edge;
    for (int i=0;i<9;++i) {
        const float a=pi+pi*i/8;
        const float r=.80f+.30f*random(seed,i);
        edge.push_back(c+Vec{std::cos(a)*rx*r,std::sin(a)*ry*r});
    }
    p.shape(edge,[&](int x,int y) {
        const float u=(x-c.x)/rx, v=(y-c.y)/ry;
        const float facet=std::floor((u*side-v*1.1f+(fractal(x*.13f,y*.16f,seed)-.5f)*1.3f)*2.6f)/2.6f;
        return stone.pick(tone+facet*.16f,x,y,.3f);
    });
}

// ---- Places ----

// The pier end, a wreck driven onto the bar, and mooring posts in between.
void quay(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const Color glass=rgb(0xffb14e), iron=stone.flat(.02f);

    // Wreck: everything hangs off one tilted frame.
    const Vec keel{378,113};
    const float tilt=-.13f, cs=std::cos(tilt), sn=std::sin(tilt);
    const auto at=[&](float u,float v) { return keel+Vec{u*cs-v*sn,u*sn+v*cs}; };
    const auto along=[&](int x,int y) { const Vec d{x+.5f-keel.x,y+.5f-keel.y}; return Vec{d.x*cs+d.y*sn,-d.x*sn+d.y*cs}; };
    const auto rope=[&](Vec a,Vec b) { p.line(at(a.x,a.y),at(b.x,b.y),stone.flat(.30f)); };
    const auto spar=[&](Vec a,Vec b,float from,float to) {
        p.stroke(at(a.x,a.y),at(b.x,b.y),from,to,[&](int x,int y) { return stone.pick(.16f+.05f*random(x,y/4),x,y,.3f); });
        const Vec edge{-from*.28f,0};
        p.line(at(a.x,a.y)+edge,at(b.x,b.y)+edge,stone.flat(.62f));
    };
    const auto sail=[&](const Outline& corners,int seed) {
        Outline cloth;
        for (Vec c : corners) cloth.push_back(at(c.x,c.y));
        p.shape(cloth,[&](int x,int y) {
            const Vec d=along(x,y);
            if (fractal(d.x*.15f,d.y*.13f,seed)>.64f) return Color{0,0,0,0};
            const float fold=std::sin(d.x*.62f+d.y*.10f+seed)*.12f;
            return stone.pick(.55f+fold-d.x*.0035f+(d.y+60)*.0022f,x,y,.45f);
        });
    };
    rope({-6,-88},{-62,-19});
    rope({-6,-88},{66,-32});
    rope({34,-58},{72,-37});
    rope({-46,-60},{-6,-84});
    spar({-8,-14},{-4,-90},4.4f,2.4f);
    spar({33,-18},{38,-55},3.6f,2.6f);
    spar({-46,-14},{-45,-63},3.4f,2);
    sail({{-27,-74},{17,-76},{20,-46},{9,-41},{2,-46},{-9,-39},{-24,-44}},3);
    sail({{-60,-52},{-33,-54},{-31,-31},{-44,-27},{-58,-30}},8);
    sail({{24,-49},{52,-51},{47,-34},{39,-37},{30,-30}},13);
    spar({-31,-75},{21,-77},2.4f,2);
    spar({-62,-53},{-31,-55},2,1.8f);
    spar({22,-49},{54,-52},2,1.8f);
    for (int i=0;i<5;++i) rope({-19.f+i*2,-18},{-7.f+i*.4f,-66});
    const Outline hull{at(-68,-22),at(-57,-19),at(-30,-15),at(20,-15),at(46,-21),at(68,-35),at(63,-14),at(52,0),at(40,8),at(-52,10),at(-62,-4)};
    p.shape(hull,[&](int x,int y) {
        const Vec d=along(x,y);
        const float sheer=d.y+.0045f*d.x*d.x*.9f;
        const int plank=static_cast<int>(std::floor(sheer/3.6f));
        const bool seam=sheer-plank*3.6f<1;
        const bool butt=std::fmod(d.x+random(plank,9)*40+400,31.f)<1;
        return stone.pick(.34f-(d.y+16)*.0085f-d.x*.0009f+(random(plank,5)-.5f)*.10f-(seam || butt ? .13f : 0)
            +(fractal(x*.1f,y*.12f,6)-.5f)*.16f,x,y,.3f);
    });
    p.shape({at(-16,-11),at(-3,-13),at(9,-9),at(13,0),at(4,9),at(-9,8),at(-19,1)},[&](int x,int y) { return stone.pick(.03f,x,y); });
    for (int i=0;i<4;++i) p.stroke(at(-12+i*7.f,-12+(i%2)),at(-10+i*6.f,9),1.6f,1.6f,[&](int x,int y) { return stone.pick(.26f,x,y,.2f); });
    p.stroke(at(-68,-23),at(-30,-16),1.8f,1.8f,[&](int x,int y) { return stone.pick(.52f,x,y,.3f); });
    p.stroke(at(-30,-16),at(20,-16),1.8f,1.8f,[&](int x,int y) { return stone.pick(.50f,x,y,.3f); });
    p.stroke(at(20,-16),at(68,-36),1.8f,1.8f,[&](int x,int y) { return stone.pick(.46f,x,y,.3f); });
    p.stroke(at(64,-32),at(92,-46),2.2f,1.2f,[&](int x,int y) { return stone.pick(.30f,x,y,.3f); });
    for (int i=0;i<6;++i) {
        const Vec port=at(-52+i*17.f-(i>2 ? 0 : 1),-7-(i==5 ? 3 : 0));
        if (i==2 || i==3) continue;
        p.area(static_cast<int>(port.x),static_cast<int>(port.y),static_cast<int>(port.x)+3,static_cast<int>(port.y)+3,[&](int,int py) {
            return stone.flat(py==static_cast<int>(port.y) ? .44f : .02f); });
    }
    lantern(p,at(-67,-31),glass,iron);

    // Pier end on the near left, with its lamp lit.
    const float deck=101;
    p.shape({{-14,deck},{72,deck+1},{76,deck+5},{74,123},{-14,123}},masonry(stone,{5,10,.09f,4},[&](int x,int y) {
        return .40f-(y-deck)*.010f+(x>70 ? -.10f : 0); }));
    p.area(-12,static_cast<int>(deck)-1,77,static_cast<int>(deck)+2,[&](int x,int y) { return stone.pick(y<deck ? .72f : .52f,x,y,.4f); });
    for (int i=0;i<2;++i) {
        const float x=11+i*34.f;
        p.area(static_cast<int>(x-8),112,static_cast<int>(x+9),123,[&](int px,int py) {
            const float d=length({(px-x)*1.f,(py-119.f)*1.15f});
            return py>118 || d<8 ? stone.pick(.05f+.06f*(py>119),px,py,.4f) : Color{0,0,0,0}; });
        arch(p,stone,{x,119},8,3,.9f,-1,.46f,i+3);
    }
    p.stroke({57,deck},{57,66},3,2.4f,[&](int x,int y) { return stone.pick(x<57 ? .44f : .10f,x,y,.2f); });
    p.line({57,68},{47,66},stone.flat(.30f));
    p.line({56,74},{49,67},stone.flat(.16f));
    lantern(p,{47,69},glass,iron);
    p.stroke({14,deck},{18,58},3.4f,2.4f,[&](int x,int y) { return stone.pick(x<15 ? .46f : .12f,x,y,.2f); });
    p.stroke({6,72},{48,46},2.6f,1.6f,[&](int x,int y) { return stone.pick(.20f,x,y,.3f); });
    p.line({6,71},{47,45},stone.flat(.56f));
    p.line({47,47},{47,57},stone.flat(.26f));
    p.line({6,72},{4,100},stone.flat(.26f));
    p.area(29,static_cast<int>(deck)-9,41,static_cast<int>(deck)-1,[&](int x,int y) {
        const bool edge=x==29 || x==40 || y==92 || y==99 || x-29==y-92;
        return stone.pick(edge ? .52f : .24f,x,y,.3f); });
    p.oval({24,deck-5},4.5f,5.5f,[&](int x,int y) { return stone.pick(.40f-(x-22)*.05f-(y%4==0 ? .14f : 0),x,y,.3f); });

    // Mooring posts wade out toward the wreck.
    for (int i=0;i<8;++i) {
        const float x=98+i*25.f+random(i,41)*11, top=103+random(i,42)*7, base=117+i%3*2.f;
        p.stroke({x,top},{x+(random(i,43)-.5f)*4,base},3.4f,3.8f,[&](int px,int py) {
            return stone.pick(px<x ? .46f-(py-top)*.012f : .12f,px,py,.25f); });
        if (i<7 && i%3!=2) {
            const float next=98+(i+1)*25.f+random(i+1,41)*11, end=103+random(i+1,42)*7;
            const Vec sag{(x+next)*.5f,std::max(top,end)+6};
            p.line({x,top+2},interpolate({x,top+2},sag,.6f)+Vec{0,2},stone.flat(.22f));
            p.line(interpolate({x,top+2},sag,.6f)+Vec{0,2},interpolate({next,end+2},sag,.6f)+Vec{0,2},stone.flat(.22f));
            p.line(interpolate({next,end+2},sag,.6f)+Vec{0,2},{next,end+2},stone.flat(.22f));
        }
    }
}

// Openings are cut after the wall is built, so whatever stands behind shows through.
void archway(Painter& p, const Ramp& stone, Vec spring, float radius, float base, float depth, float rise, float side, float tone, int seed) {
    for (int y=static_cast<int>(spring.y-radius*rise)-1;y<base;++y)
        for (int x=static_cast<int>(spring.x-radius);x<=spring.x+radius;++x) {
            const float dx=x+.5f-spring.x, dy=(spring.y-y-.5f)/rise;
            if (std::abs(dx)<radius && (dy<0 || dx*dx+dy*dy<radius*radius)) p.clear(x,y);
        }
    arch(p,stone,spring,radius,depth,rise,side,tone,seed);
    for (float edge : {-1.f,1.f}) {
        const int x=static_cast<int>(std::round(spring.x+edge*(radius+(edge>0 ? 0 : 1))));
        p.area(x-(edge<0),static_cast<int>(spring.y),x+(edge>0),static_cast<int>(base),[&](int px,int py) {
            return stone.pick(tone+(edge==side ? -.16f : .16f)-(py%6==0 ? .12f : 0),px,py,.2f); });
    }
}

Outline ragged(float x0, float x1, float top, float base, float bite, int seed) {
    Outline edge{{x0,base}};
    const int steps=std::max(2,static_cast<int>((x1-x0)/5));
    for (int i=0;i<=steps;++i) edge.push_back({x0+(x1-x0)*i/steps,top+bite*(random(i,seed)-.3f)});
    edge.push_back({x1,base});
    return edge;
}

// Salt has bleached the trees and hangs from every fork.
void orchard(Painter& p, const Look& look) {
    const auto& wood=look.stone;
    struct Tree { float x, size, lean; int seed; };
    for (const auto& t : {Tree{34,25,-.10f,11},Tree{112,20,.12f,27},Tree{186,23,-.06f,35},Tree{284,19,.10f,46},Tree{366,24,-.14f,58},Tree{447,26,.08f,63}}) {
        const float side=t.x<look.light.source.x ? 1.f : -1.f, thick=t.size*.27f;
        for (float root : {-1.f,1.f}) p.stroke({t.x,118},{t.x+root*thick*1.5f,124},thick*.7f,1.2f,[&](int x,int y) { return wood.pick(root==side ? .52f : .16f,x,y,.3f); });
        branch(p,wood,{t.x,122},-pi*.5f+t.lean,t.size,thick,side,.36f,t.seed);
    }
    for (int i=0;i<64;++i) {
        const int x=static_cast<int>(random(i,301)*artWidth);
        for (int y=24+static_cast<int>(random(i,302)*52);y<96;++y) {
            if (!p.solid(x,y) || p.solid(x,y+1)) continue;
            const int drop=2+static_cast<int>(random(i,303)*6);
            for (int j=1;j<=drop;++j) p.put(x,y+j,wood.flat(j==drop ? 1.f : .72f));
            break;
        }
    }
    // Drifts of salt around the trunks, and the last of the fence.
    for (int i=0;i<13;++i) {
        const float x=-6+i*41.f+random(i,311)*20, r=12+random(i,312)*17;
        p.oval({x,124},r,4+random(i,313)*4,[&](int px,int py) {
            return py>124 ? Color{0,0,0,0} : wood.pick(.86f-(py-117)*.07f-std::abs(px-x)/r*.22f+(noise(px*.4f,py*.7f,i)-.5f)*.16f,px,py,.4f); });
    }
    for (int i=0;i<9;++i) {
        const float x=140+i*13.f+random(i,321)*3, top=106+random(i,322)*5, lean=(random(i,323)-.5f)*5;
        if (i==4) continue;
        p.stroke({x,122},{x+lean,top},2.4f,2,[&](int px,int py) { return wood.pick(px>x ? .54f : .20f,px,py,.2f); });
        if (i<8 && i!=3) p.line({x+lean,top+4},{x+13,111+random(i,325)*4},wood.flat(.34f));
    }
}

// A bell tower beside the shell of a nave, its great window open to the mist.
void abbey(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const float side=-1;
    p.shape(ragged(178,330,54,124,9,71),masonry(stone,{5,11,.11f,7},[&](int,int y) { return .36f-(y-54)*.0012f; }));
    p.shape({{196,58},{213,34},{252,22},{292,37},{312,60}},masonry(stone,{5,11,.10f,8},[&](int x,int) { return .38f-(x-200)*.0006f; }));
    const Vec rose{253,57};
    p.oval(rose,17,17,[&](int x,int y) {
        const float r=length({x+.5f-rose.x,y+.5f-rose.y});
        const float a=std::atan2(y+.5f-rose.y,x+.5f-rose.x)/pi*6+20;
        const bool bar=std::abs(a-std::floor(a)-.5f)<.10f+1.0f/std::max(1.f,r);
        const bool ring=std::abs(r-7.5f)<.8f || r>15.4f || r<2.6f;
        if (bar || ring) return stone.pick(.46f+(x<rose.x ? .14f : 0),x,y,.3f);
        return look.sky.pick(.66f+(rose.y-y)*.012f+(random(static_cast<int>(a),r>7.5f)-.5f)*.22f,x,y,.4f);
    });
    arch(p,stone,{253,57},17,3,1,side,.50f,17,-pi,pi);
    for (int i=0;i<3;++i) archway(p,stone,{208.f+i*45,99},i==1 ? 14.f : 11.f,124,4,1.35f,side,.44f,20+i);
    for (float x : {183.f,230.f,276.f,323.f}) pillar(p,stone,x,74+random(static_cast<int>(x),5)*10,124,4.5f,side,.46f,static_cast<int>(x));

    // The tower still has its bell.
    p.shape(ragged(352,396,25,124,12,83),masonry(stone,{5,10,.10f,12},[&](int x,int) { return .42f-(x-352)*.0055f; }));
    archway(p,stone,{374,52},11,72,3,1.2f,side,.50f,31);
    const Color brass=rgb(0xd8a445), dark=rgb(0x5d4a2c);
    p.line({374,42},{374,49},stone.flat(.1f));
    p.shape({{371,49},{377,49},{380,60},{383,65},{365,65},{368,60}},[&](int x,int) { return x<373 ? brass : x<376 ? rgb(0xf3d27c) : dark; });
    p.area(373,65,376,68,[&](int,int) { return dark; });
    for (float y : {30.f,76.f}) p.area(349,static_cast<int>(y),399,static_cast<int>(y)+3,[&](int x,int py) {
        return p.solid(x,py) || y>70 ? stone.pick(py<y+1 ? .66f : .28f,x,py,.3f) : Color{0,0,0,0}; });
    archway(p,stone,{374,106},7,124,3,1.4f,side,.40f,33);

    // Broken nave columns on the near side.
    for (int i=0;i<4;++i) pillar(p,stone,28.f+i*39,70+random(i,91)*34,124,6,side,.42f,i+40,true);
    arch(p,stone,{47.5f,73},14,5,1.1f,side,.42f,44,pi*.42f,pi);
    for (int i=0;i<4;++i) pillar(p,stone,424.f+i*24,84+random(i,95)*28,124,5,side,.40f,i+50,true);
    // Ivy follows the joints down from every ledge.
    for (int i=0;i<46;++i) {
        const int x=static_cast<int>(random(i,331)*artWidth);
        int y=18;
        while (y<110 && !p.solid(x,y)) ++y;
        const int run=5+static_cast<int>(random(i,332)*30);
        for (int j=0;j<run;++j) {
            const int sway=static_cast<int>(std::sin(j*.5f+i)*1.2f);
            if (!p.solid(x+sway,y+j)) continue;
            p.put(x+sway,y+j,look.floor.flat(j%3==0 ? .62f : .34f));
            if (j%4==1) p.put(x+sway+1,y+j,look.floor.flat(.46f));
        }
    }
}

// The dam wall with its sluices, and the dark lighthouse that should have warned the coast.
void floodgate(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const float side=1;
    p.shape({{-14,82},{292,82},{304,124},{-14,124}},masonry(stone,{6,14,.10f,3},[&](int x,int y) { return .34f-(y-82)*.0035f+x*.0003f; }));
    p.area(-14,78,297,83,[&](int x,int y) { return stone.pick(y<79 ? .72f : y<81 ? .50f : .22f,x,y,.3f); });
    for (int x=-10;x<290;x+=12) p.area(x,73,x+6,79,[&](int px,int py) { return stone.pick(px>x+3 ? .56f : py<74 ? .60f : .32f,px,py,.3f); });
    for (int i=0;i<4;++i) {
        const float x=38+i*66.f;
        const bool open=i==1 || i==2;
        for (float post : {-17.f,17.f}) {
            p.area(static_cast<int>(x+post-4),60,static_cast<int>(x+post+4),124,masonry(stone,{6,8,.08f,i},[&](int px,int) { return px>x+post ? .50f : .28f; }));
            p.area(static_cast<int>(x+post-5),58,static_cast<int>(x+post+5),61,[&](int px,int py) { return stone.pick(py<59 ? .74f : .40f,px,py,.3f); });
        }
        p.area(static_cast<int>(x-14),64,static_cast<int>(x+14),68,[&](int px,int py) { return stone.pick(py<65 ? .60f : .20f,px,py,.3f); });
        // Winch wheel over each gate.
        p.oval({x,58},7,7,[&](int px,int py) {
            const float r=length({px+.5f-x,py+.5f-58}), a=std::atan2(py+.5f-58,px+.5f-x)/pi*4+8;
            return r>5.2f || r<1.8f || a-std::floor(a)<.24f ? stone.pick(px>x ? .56f : .26f,px,py,.3f) : Color{0,0,0,0}; });
        const float gate=open ? 82.f : 94.f;
        archway(p,stone,{x,96},13,124,3,1,side,.46f,i+60);
        p.area(static_cast<int>(x-13),88,static_cast<int>(x+13),124,[&](int px,int py) {
            if (p.solid(px,py)) return Color{0,0,0,0};
            if (!open) return stone.pick((px-static_cast<int>(x)+39)%5==0 ? .44f : py%9==0 ? .34f : .12f,px,py,.2f);
            const float fall=noise(px*.62f,py*.10f-px*.03f,i+4);
            return blend(stone.pick(.34f+fall*.66f-std::abs(px-x)*.012f,px,py,.35f),look.sky.flat(.52f),.24f); });
        if (!open) p.line({x,60},{x,gate},stone.flat(.40f));
    }
    // Lighthouse on its rock.
    const float cx=386;
    boulder(p,stone,{cx+4,126},66,24,side,.28f,91);
    boulder(p,stone,{cx-34,126},30,13,side,.34f,92);
    p.shape({{cx-15,112},{cx-10,46},{cx+10,46},{cx+15,112}},[&](int x,int y) {
        const float half=10+(y-46)*.076f;
        const int band=(y-46)/16;
        return stone.pick((band%2==0 ? .16f : -.02f)+round(x,cx,half,side)-(y%5==0 ? .07f : 0)+(random(x/4+y/5*7,3)-.5f)*.08f,x,y,.35f); });
    p.area(static_cast<int>(cx-14),43,static_cast<int>(cx+14),47,[&](int x,int y) { return stone.pick(y<44 ? .78f : .24f,x,y,.3f); });
    p.area(static_cast<int>(cx-9),30,static_cast<int>(cx+9),43,[&](int x,int y) {
        return (x-static_cast<int>(cx)+36)%6==0 ? stone.flat(.14f) : look.sky.pick(.52f+(x-cx)*.02f-(y-30)*.012f,x,y,.4f); });
    p.shape({{cx-12,31},{cx,17},{cx+12,31}},[&](int x,int y) { return stone.pick(x>cx ? .50f : .20f,x,y,.3f); });
    p.line({cx,17},{cx,10},stone.flat(.40f));
    for (int i=0;i<3;++i) p.area(static_cast<int>(cx-2),58+i*16,static_cast<int>(cx+2),64+i*16,[&](int,int y) { return stone.flat(y==58+i*16 ? .44f : .04f); });
    p.area(static_cast<int>(cx-4),101,static_cast<int>(cx+4),112,[&](int x,int y) { return stone.pick(y<102 ? .50f : .04f,x,y,.2f); });
}

void kiln(Painter& p, const Look& look, float x, float base, float w, float h, int seed) {
    const auto& stone=look.stone;
    const float side=x<look.light.source.x ? 1.f : -1.f;
    const auto half=[&](float y) {
        const float t=std::clamp((base-y)/h,0.f,1.f);
        return w*(t<.30f ? 1 : t<.86f ? 1-.72f*smooth((t-.30f)/.56f) : .28f+.05f*(t>.93f));
    };
    p.area(static_cast<int>(x-w)-2,static_cast<int>(base-h),static_cast<int>(x+w)+3,static_cast<int>(base),[&](int px,int py) {
        const float r=half(py+.5f);
        if (std::abs(px+.5f-x)>r) return Color{0,0,0,0};
        const float bend=(px+.5f-x)/r;
        const int row=py/4;
        const float along=std::asin(std::clamp(bend,-1.f,1.f))*r*.9f+(row&1)*3.f+200;
        const bool joint=py%4==0 || static_cast<int>(along)%6==0;
        const bool hoop=std::abs(std::fmod(base-py,19.f)-9)<1;
        const float heat=std::max(0.f,1-(base-py)/(h*.62f))*std::max(0.f,1-std::abs(bend));
        return stone.pick(-.02f+round(px,x,r,side)*.72f+(random(static_cast<int>(along)/6,row+seed)-.5f)*.12f-(joint ? .10f : 0)
            +(hoop ? .14f : 0)+heat*.20f,px,py,.35f);
    });
    // The mouth is the brightest thing on the road.
    const Vec mouth{x,base-9};
    p.oval(mouth,w*.40f+3,15,[&](int px,int py) { return py<base ? stone.pick(.30f+(px-x)*side*.03f+(py%3==0 ? -.12f : 0),px,py,.3f) : Color{0,0,0,0}; });
    p.oval(mouth+Vec{0,1},w*.40f,12,[&](int px,int py) {
        if (py>=base-1) return Color{0,0,0,0};
        const float d=length({(px+.5f-x)/(w*.44f),(py+.5f-base)/24});
        return look.sky.pick(1.08f-d*.62f+(noise(px*.6f,py*.4f,seed)-.5f)*.30f,px,py,.5f); });
    for (int i=-1;i<=1;++i) p.area(static_cast<int>(x+i*w*.20f),static_cast<int>(base-19),static_cast<int>(x+i*w*.20f)+1,static_cast<int>(base-1),[&](int,int) { return stone.flat(.03f); });
    p.area(static_cast<int>(x-w*.5f),static_cast<int>(base)-2,static_cast<int>(x+w*.5f),static_cast<int>(base)+1,[&](int px,int py) { return stone.pick(py<base-1 ? .74f : .22f,px,py,.3f); });
}

// Bottle kilns stand along the lava, joined by iron walkways.
void kilnRoad(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    for (const auto& c : {Vec{12,30},Vec{150,44},Vec{282,38},Vec{470,26}}) {
        const float x=c.x, top=c.y;
        p.shape({{x-7,122},{x-4,top},{x+4,top},{x+7,122}},masonry(stone,{4,7,.10f,static_cast<int>(x)},[&](int px,int) {
            return .02f+round(px,x,6,x<look.light.source.x ? 1.f : -1.f)*.56f; }));
        p.area(static_cast<int>(x-6),static_cast<int>(top)-2,static_cast<int>(x+6),static_cast<int>(top)+2,[&](int px,int py) { return stone.pick(py<top-1 ? .52f : .22f,px,py,.3f); });
        p.area(static_cast<int>(x-3),static_cast<int>(top)-3,static_cast<int>(x+3),static_cast<int>(top)-2,[&](int px,int py) { return look.sky.pick(.82f,px,py); });
    }
    for (const auto& run : {std::array<float,3>{18,146,88},std::array<float,3>{154,278,80},std::array<float,3>{286,466,92}}) {
        const float y=run[2];
        p.area(static_cast<int>(run[0]),static_cast<int>(y),static_cast<int>(run[1]),static_cast<int>(y)+3,[&](int px,int py) { return stone.pick(py<y+1 ? .50f : .08f,px,py,.2f); });
        for (int x=static_cast<int>(run[0]);x<run[1];x+=7) {
            p.line({static_cast<float>(x),y-6},{static_cast<float>(x),y},stone.flat(.12f));
            p.line({static_cast<float>(x),y+3},{x+3.5f,y+7},stone.flat(.14f));
            p.line({x+3.5f,y+7},{x+7.f,y+3},stone.flat(.14f));
        }
        p.line({run[0],y-6},{run[1],y-6},stone.flat(.40f));
    }
    kiln(p,look,82,124,25,72,3);
    kiln(p,look,214,124,21,60,4);
    kiln(p,look,372,124,30,84,5);
    boulder(p,stone,{140,127},18,11,1,.24f,31);
    boulder(p,stone,{282,127},24,13,1,.24f,32);
    boulder(p,stone,{430,127},22,12,-1,.24f,33);
    boulder(p,stone,{22,127},24,14,1,.24f,34);
}

// One great furnace fills the hall; iron, chain and channel all lead to it.
void forge(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const Vec mouth{157,104};
    p.shape({{84,124},{88,52},{104,30},{210,30},{226,52},{230,124}},masonry(stone,{6,13,.10f,9},[&](int x,int y) {
        const float heat=std::max(0.f,1-length({(x-mouth.x)*.9f,y-mouth.y})/78);
        return .16f+heat*heat*.62f; }));
    p.oval(mouth,33,37,[&](int x,int y) {
        const float d=length({(x+.5f-mouth.x)/33,(y+.5f-mouth.y-14)/50});
        const float lick=noise(x*.16f,y*.13f+x*.02f,4);
        return look.sky.pick(1.10f-d*.78f+(lick-.5f)*.44f,x,y,.5f); });
    arch(p,stone,mouth,33,8,1.1f,0,.44f,19);
    for (float edge : {-37.f,37.f}) p.area(static_cast<int>(mouth.x+edge-4),104,static_cast<int>(mouth.x+edge+5),124,masonry(stone,{6,9,.05f,5},[&](int,int) { return .44f; }));
    for (int i=-3;i<=3;++i) p.area(static_cast<int>(mouth.x+i*9.f),72,static_cast<int>(mouth.x+i*9.f)+2,124,[&](int x,int y) {
        return length({(x+.5f-mouth.x)/33,(y+.5f-mouth.y)/37})<.97f || y>104 ? stone.flat(.05f) : Color{0,0,0,0}; });
    p.area(90,50,225,54,[&](int x,int y) { return stone.pick(y<51 ? .56f : .14f,x,y,.3f); });
    for (int x=94;x<224;x+=10) p.put(x,52,stone.flat(.66f));

    // Riveted columns carry the roof.
    for (float x : {26.f,262.f,352.f,450.f}) {
        const float side=x<mouth.x ? 1.f : -1.f;
        p.area(static_cast<int>(x-9),0,static_cast<int>(x+9),124,[&](int px,int py) {
            const float edge=std::abs(px+.5f-x);
            const bool web=edge<5.5f, cross=web && (std::abs((px+.5f-x)*side-(py%22-11)*.5f)<1.1f);
            const bool rivet=!web && edge<8 && edge>6 && py%6==2;
            const bool lit=(px+.5f-x)*side>5.5f;
            return stone.pick(web ? (cross ? .30f : .07f) : (lit ? .52f : .20f)+(rivet ? .22f : 0),px,py,.25f); });
        for (int y : {14,64,114}) p.area(static_cast<int>(x-12),y,static_cast<int>(x+12),y+5,[&](int px,int py) {
            return stone.pick((py==y ? .62f : .24f)+((px+.5f-x)*side)*.012f,px,py,.3f); });
    }
    p.area(-14,16,496,24,[&](int x,int y) { return p.solid(x,y) ? Color{0,0,0,0} : stone.pick(y<17 ? .40f : y>22 ? .06f : .16f+(x%8==0 ? .12f : 0),x,y,.3f); });
    // Crucible, tipping its last pour.
    const Vec pot{310,72};
    for (float x : {-13.f,13.f}) p.line({310,24},pot+Vec{x,-8},stone.flat(.34f));
    p.shape({pot+Vec{-15,-9},pot+Vec{15,-7},pot+Vec{11,12},pot+Vec{-10,12}},[&](int x,int y) {
        return stone.pick(.10f+(pot.x-x)*.014f+(y<pot.y-5 ? .20f : 0)+(y%6==0 ? .08f : 0),x,y,.3f); });
    p.area(static_cast<int>(pot.x-13),static_cast<int>(pot.y)-10,static_cast<int>(pot.x+14),static_cast<int>(pot.y)-8,[&](int x,int y) { return look.sky.pick(.92f,x,y,.4f); });
    p.area(static_cast<int>(pot.x-17),static_cast<int>(pot.y)-9,static_cast<int>(pot.x-14),124,[&](int x,int y) {
        return look.sky.pick(.98f-std::abs(x-pot.x+15.5f)*.12f-(noise(1,y*.3f)-.4f)*.22f,x,y,.4f); });
    p.shape({{268,124},{272,116},{318,116},{322,124}},[&](int x,int y) { return y<119 && x>275 && x<315 ? look.sky.pick(.90f-(y-116)*.10f,x,y) : stone.pick(.24f,x,y,.3f); });
    // Chains and hooks.
    for (int i=0;i<9;++i) {
        const float x=48+i*48.f+random(i,351)*22, end=30+random(i,352)*44;
        for (int y=0;y<end;++y) p.put(static_cast<int>(x)+(y%4<2 ? 0 : 1),y,stone.flat(y%4==0 ? .50f : .22f));
        p.line({x,end},{x+3,end+3},stone.flat(.44f));
        p.line({x+3,end+3},{x,end+6},stone.flat(.44f));
        p.line({x,end+6},{x-2,end+4},stone.flat(.44f));
    }
    // Anvil and racked blades.
    p.shape({{390,124},{393,115},{386,111},{384,107},{414,107},{410,112},{405,115},{408,124}},[&](int x,int y) { return stone.pick(y<109 ? .66f : .20f+(400-x)*.012f,x,y,.3f); });
    for (int i=0;i<6;++i) {
        const float x=54+i*5.f;
        p.line({x,122},{x+2,88+i%2*4.f},stone.flat(.62f));
        p.line({x+1,122},{x+3,88+i%2*4.f},stone.flat(.20f));
        p.line({x-1,110},{x+4,111},stone.flat(.44f));
    }
}

void kelp(Painter& p, const Ramp& tones, float x, float base, float h, int seed, float tone) {
    for (int i=0;i<h;++i) {
        const float t=i/h, sway=std::sin(i*.11f+seed)*(2+5*t);
        const int px=static_cast<int>(x+sway), y=static_cast<int>(base)-i;
        p.put(px,y,tones.flat(tone));
        p.put(px+1,y,tones.flat(tone+.10f));
        if (i%5!=0) continue;
        const float reach=(1-t*.6f)*(5+random(i,seed)*4), way=(i/5)%2==0 ? 1.f : -1.f;
        p.shape({{px+.5f,static_cast<float>(y)},{px+way*reach*.6f,y-3.f},{px+way*reach,y-1.f},{px+way*reach*.5f,y+2.f}},
            [&](int ax,int ay) { return tones.pick(tone+(ay<y-1 ? .20f : .02f),ax,ay,.2f); });
    }
}

void coral(Painter& p, Vec root, float size, Color dark, Color light, int seed) {
    const int arms=5+static_cast<int>(random(seed,4)*3);
    for (int i=0;i<arms;++i) {
        const float a=-pi*.5f+(i-(arms-1)*.5f)*.36f;
        const Vec mid=root+Vec{std::cos(a),std::sin(a)}*(size*.55f), tip=mid+Vec{std::cos(a*.9f-.15f),std::sin(a)}*(size*(.4f+.3f*random(seed,i)));
        p.stroke(root,mid,3,2.2f,[&](int x,int y) { return (x+y)%3==0 ? light : dark; });
        p.stroke(mid,tip,2.2f,1.8f,[&](int x,int) { return x>mid.x ? light : dark; });
        p.oval(tip,1.8f,1.8f,[&](int,int) { return light; });
    }
}

// Terraces that once climbed out of the water, now far below it.
void drownedSteps(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    for (int i=0;i<6;++i) {
        const float half=128-i*17.f, top=114-i*9.f, x=300;
        p.shape({{x-half,124},{x-half+2,top},{x+half-2,top},{x+half,124}},masonry(stone,{4.5f,12,.09f,i},[&](int px,int) {
            return .34f+i*.030f-std::abs(px-x)*.0010f; }));
        p.area(static_cast<int>(x-half),static_cast<int>(top)-1,static_cast<int>(x+half),static_cast<int>(top)+1,[&](int px,int py) { return stone.pick(py<top ? .72f : .50f,px,py,.4f); });
    }
    p.shape({{286,124},{289,62},{311,62},{314,124}},[&](int x,int y) { return stone.pick(y%5<2 ? .56f : .28f,x,y,.3f); });
    for (float x : {268.f,282.f,318.f,332.f}) pillar(p,stone,x,36,61,3,0,.62f,static_cast<int>(x));
    p.shape({{262,34},{300,20},{338,34}},[&](int x,int y) { return stone.pick(.52f-std::abs(x-300)*.004f-(y>31 ? .16f : 0),x,y,.3f); });
    p.oval({300,29},3,3,[&](int,int) { return look.sky.flat(.92f); });
    archway(p,stone,{300,52},6,62,2,1.2f,0,.60f,71);
    for (int i=0;i<4;++i) pillar(p,stone,22.f+i*37,66+random(i,361)*32,124,6,1,.44f,i+70,true);
    arch(p,stone,{40.5f,70},13,5,1,1,.44f,75);
    for (int i=0;i<10;++i) kelp(p,look.floor,random(i,371)*artWidth,125,34+random(i,372)*52,i+4,.24f+random(i,373)*.12f);
    for (int i=0;i<9;++i) {
        const bool warm=i%3!=1;
        coral(p,{12+i*56.f+random(i,381)*22,125},9+random(i,382)*8,warm ? rgb(0x8f3a5f) : rgb(0x3b4aa0),warm ? rgb(0xff8a86) : rgb(0x86b4ff),i);
    }
    for (int i=0;i<5;++i) boulder(p,stone,{60+i*94.f,127},14+random(i,391)*10,7+random(i,392)*4,1,.30f,i+90);
}

void crystal(Painter& p, Vec root, float angle, float size, float w, Color dark, Color mid, Color light) {
    const Vec along{std::cos(angle),std::sin(angle)}, across{-along.y,along.x};
    const Vec shoulder=root+along*(size*.78f), tip=root+along*size;
    p.shape({root-across*(w*.42f),shoulder-across*(w*.5f),tip,root},[&](int,int) { return light; });
    p.shape({root,tip,shoulder+across*(w*.5f),root+across*(w*.42f)},[&](int x,int y) { return (x+y*2)%7==0 ? mid : dark; });
    p.line(root,tip,mid);
}

// Crystal has broken through the floor of a drowned throne room.
void sunkenCourt(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const Color cyanDark=rgb(0x1f6d9a), cyan=rgb(0x4fd0dc), white=rgb(0xd8fff4), roseDark=rgb(0x6a2f9c), rose=rgb(0xc56dff), pale=rgb(0xf6d2ff);
    for (int i=0;i<8;++i) {
        const float x=18+i*64.f, top=52+random(i,401)*8;
        if (i<7 && i!=3) arch(p,stone,{x+32,58},25,6,1.08f,i<3 ? 1.f : -1.f,.40f,i+80);
        pillar(p,stone,x,top,124,6.5f,i<2 ? 1.f : -1.f,.44f,i+90,i==4);
    }
    p.area(-14,24,192,30,[&](int x,int y) { return stone.pick(y<25 ? .60f : y>28 ? .14f : .34f+(x%9==0 ? -.14f : 0),x,y,.3f); });
    p.area(290,24,496,30,[&](int x,int y) { return stone.pick(y<25 ? .60f : y>28 ? .14f : .34f+(x%9==0 ? -.14f : 0),x,y,.3f); });
    // Empty throne on its dais.
    p.shape({{196,124},{201,114},{287,114},{292,124}},masonry(stone,{4,14,.06f,3},[&](int,int) { return .42f; }));
    p.shape({{208,114},{212,106},{276,106},{280,114}},masonry(stone,{4,12,.06f,4},[&](int,int) { return .48f; }));
    p.shape({{230,106},{229,72},{236,64},{244,54},{252,64},{259,72},{258,106}},[&](int x,int y) {
        const bool back=x>234 && x<254 && y>70 && y<96;
        return stone.pick(back ? .12f : .52f-(x-230)*.008f,x,y,.3f); });
    p.oval({244,64},3,3,[&](int,int) { return cyan; });
    const auto cluster=[&](float x,float size,bool violet,int seed) {
        for (int i=0;i<6;++i) {
            const float a=-pi*.5f+(i-2.5f)*.30f+(random(seed,i)-.5f)*.2f;
            const float h=size*(1.05f-std::abs(i-2.5f)*.20f+random(seed,i+9)*.2f);
            crystal(p,{x+(i-2.5f)*3,125},a,h,4+random(seed,i+4)*3,violet ? roseDark : cyanDark,violet ? rose : cyan,violet ? pale : white);
        }
    };
    cluster(72,34,false,1);
    cluster(178,24,true,2);
    cluster(318,42,false,3);
    cluster(408,28,true,4);
    cluster(462,34,false,5);
    for (int i=0;i<7;++i) kelp(p,look.floor,random(i,411)*artWidth,125,24+random(i,412)*30,i+14,.24f);
}

void figureStatue(Painter& p, const Ramp& stone, Vec foot, float h, float side, float tone, int seed) {
    const auto shade=[&](int x,int y) { return stone.pick(tone-.34f+round(x,foot.x,h*.24f,side)*1.1f+(fractal(x*.2f,y*.16f,seed)-.5f)*.2f,x,y,.3f); };
    const auto at=[&](float u,float v) { return foot+Vec{u*h*side,-v*h}; };
    p.shape({at(-.20f,0),at(-.13f,.42f),at(-.17f,.74f),at(-.05f,.82f),at(.10f,.80f),at(.15f,.62f),at(.12f,.36f),at(.21f,0)},shade);
    p.oval(at(.01f,.90f),h*.085f,h*.10f,shade);
    if (random(seed,3)>.4f) {
        p.stroke(at(.10f,.72f),at(.30f,.92f),h*.07f,h*.05f,shade);
        p.line(at(.30f,.92f),at(.34f,1.25f),stone.flat(tone+.2f));
    } else p.stroke(at(.08f,.72f),at(.26f,.52f),h*.08f,h*.06f,shade);
    p.area(static_cast<int>(foot.x-h*.28f),static_cast<int>(foot.y),static_cast<int>(foot.x+h*.28f),static_cast<int>(foot.y)+6,[&](int x,int y) {
        return stone.pick(tone+(y<foot.y+1 ? .24f : -.10f),x,y,.3f); });
}

// A white arcade above the sea, too clean for a place nobody has left.
void ivoryCourt(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const auto entablature=[&](int from,int to) {
        p.area(from,26,to,44,[&](int x,int y) {
            const bool cornice=y<29, frieze=y>31 && y<40;
            const bool triglyph=frieze && (x+400)%14<5;
            return stone.pick(cornice ? .92f-(y-26)*.10f : y>41 ? .42f : triglyph ? ((x+400)%14%2==0 ? .52f : .74f) : .70f,x,y,.3f); });
        for (int x=from+2;x<to;x+=5) p.area(x,29,x+3,31,[&](int px,int py) { return stone.pick(.48f,px,py,.2f); });
    };
    entablature(-14,188);
    entablature(292,496);
    for (int i=0;i<8;++i) {
        const float x=16+i*64.f;
        if (i==3) { pillar(p,stone,x,84,124,7,1,.74f,i+20,true); continue; }
        if (i==4) { pillar(p,stone,x,60,124,7,-1,.74f,i+20,true); continue; }
        const float side=x<look.light.source.x ? 1.f : -1.f;
        pillar(p,stone,x,48,124,7,side,.78f,i+20);
    }
    for (int i : {0,1,5,6}) {
        const float x=48+i*64.f;
        arch(p,stone,{x,70},22,5,1.1f,x<320 ? 1.f : -1.f,.70f,i+30);
        for (float wing : {-1.f,1.f}) p.area(static_cast<int>(x+wing*25-3),44,static_cast<int>(x+wing*25+3),70,[&](int px,int py) {
            return p.solid(px,py) ? Color{0,0,0,0} : stone.pick(.58f-(px>x ? 0 : .08f),px,py,.3f); });
        p.area(static_cast<int>(x-26),44,static_cast<int>(x+26),46,[&](int px,int py) { return stone.pick(.50f,px,py,.3f); });
        // Violet hangings between the columns.
        const Color dark=rgb(0x5a3f86), mid=rgb(0x8a63b4), trim=rgb(0xf0c871);
        if (i%2==1) p.shape({{x-8,46},{x+8,46},{x+8,84},{x,92},{x-8,84}},[&](int px,int py) {
            const bool edge=px<x-6 || px>=x+6;
            return edge ? trim : (std::sin((px-x)*.9f+py*.05f)>.1f ? mid : dark); });
        else figureStatue(p,stone,{x,114},34,x<320 ? 1.f : -1.f,.66f,i+5);
    }
    // Balustrade, with a gap where the road came through.
    for (const auto& run : {std::array<int,2>{-14,196},std::array<int,2>{290,496}}) {
        p.area(run[0],108,run[1],111,[&](int x,int y) { return stone.pick(y<109 ? .94f : .60f,x,y,.3f); });
        p.area(run[0],121,run[1],125,[&](int x,int y) { return stone.pick(y<122 ? .88f : .52f,x,y,.3f); });
        for (int x=run[0]+3;x<run[1]-3;x+=6) p.area(x,111,x+3,121,[&](int px,int py) { return stone.pick((px==x+2 ? .84f : .58f)-(py>113 && py<117 ? 0 : .10f),px,py,.2f); });
    }
}

// The court has grown over, and its guests have not left.
void medusaCourt(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    const float side=-1;
    // Temple front with a serpent in the pediment.
    p.shape({{250,40},{346,8},{442,40}},masonry(stone,{5,13,.10f,4},[&](int x,int) { return .44f-std::abs(x-346)*.0010f; }));
    p.shape({{268,38},{346,13},{424,38}},[&](int x,int y) { return stone.pick(.18f,x,y,.3f); });
    for (int i=0;i<60;++i) {
        const float t=i/60.f, x=282+t*128, y=33-9*std::sin(t*pi)+3.2f*std::sin(t*22);
        p.oval({x,y},2.6f,2.2f,[&](int px,int py) { return stone.pick(.58f+(py<y ? .18f : -.12f),px,py,.2f); });
    }
    p.oval({346,22},5,4,[&](int x,int y) { return stone.pick(y<22 ? .80f : .50f,x,y,.2f); });
    p.put(344,22,rgb(0xd9ff6a)); p.put(348,22,rgb(0xd9ff6a));
    p.area(246,39,446,46,[&](int x,int y) { return stone.pick(y<40 ? .74f : y>44 ? .18f : .40f+(x%11==0 ? -.16f : 0),x,y,.3f); });
    for (int i=0;i<6;++i) pillar(p,stone,256+i*36.f,50,124,6.5f,side,.50f,i+30);
    p.area(262,46,430,124,[&](int x,int y) { return p.solid(x,y) ? Color{0,0,0,0} : stone.pick(.05f+.05f*(y>112),x,y,.4f); });
    p.oval({346,98},9,22,[&](int x,int y) { return y<124 ? look.sky.pick(.50f+.22f*(1-std::abs(x-346)/9.f)-(98-y)*.004f,x,y,.5f) : Color{0,0,0,0}; });
    p.shape({{240,125},{246,118},{446,118},{452,125}},masonry(stone,{3.5f,16,.06f,2},[&](int,int y) { return y<119 ? .74f : .42f; }));
    for (int i=0;i<4;++i) pillar(p,stone,24.f+i*50,58+random(i,421)*34,124,6,side,.46f,i+110,i!=1);
    arch(p,stone,{49,66},19,5,1.1f,side,.46f,121,pi*.36f,pi);
    figureStatue(p,stone,{50,116},30,1,.62f,3);
    figureStatue(p,stone,{126,116},34,-1,.62f,8);
    figureStatue(p,stone,{212,117},28,1,.60f,11);
    figureStatue(p,stone,{466,116},34,-1,.58f,16);
    // Vines come down in curtains.
    for (int i=0;i<70;++i) {
        const int x=static_cast<int>(random(i,431)*artWidth);
        int y=6;
        while (y<104 && !p.solid(x,y)) ++y;
        const int run=8+static_cast<int>(random(i,432)*34);
        for (int j=0;j<run && y+j<122;++j) {
            const int sway=static_cast<int>(std::sin(j*.35f+i)*1.4f);
            p.put(x+sway,y+j,look.floor.flat(j%4==0 ? .70f : .38f));
            if (j%5==2) { p.put(x+sway+1,y+j,look.floor.flat(.56f)); p.put(x+sway-1,y+j+1,look.floor.flat(.30f)); }
        }
    }
}

// ---- Ground ----

struct Ground {
    float u=0, v=0, scale=1, depth=0;
};

// A high three-quarter view: courses narrow only gently, so round warnings sit flat on them.
Ground project(float x, float y) {
    const float depth=std::max(0.f,(y-groundTop)/(artHeight-groundTop));
    const float scale=.50f+.50f*depth;
    return {(x-240)/scale,(artHeight-groundTop)/.50f*std::log(scale/.50f),scale,depth};
}

// Which paving stone each art pixel belongs to. Comparing neighbours gives crisp one-pixel joints.
template <typename Cell>
std::vector<int> survey(Cell cell) {
    std::vector<int> ids(layerWidth*layerHeight,0);
    for (int y=groundTop-2;y<layerHeight;++y) for (int x=0;x<layerWidth;++x)
        ids[y*layerWidth+x]=cell(project(x-sceneMargin+.5f,y+.5f));
    return ids;
}

int cobble(float u, float v, int seed) {
    const int iu=static_cast<int>(std::floor(u)), iv=static_cast<int>(std::floor(v));
    float best=1e9f;
    int id=0;
    for (int j=-1;j<=1;++j) for (int i=-1;i<=1;++i) {
        const int cu=iu+i, cv=iv+j;
        const float du=cu+.5f+(random(cu+seed,cv)-.5f)*.62f+(cv&1)*.5f-u, dv=cv+.5f+(random(cu,cv+seed)-.5f)*.44f-v;
        const float d=du*du+dv*dv;
        if (d<best) { best=d; id=static_cast<int>(hash(cu*3+seed,cv*5)&0xffffff)+1; }
    }
    return id;
}

int slab(float u, float v) {
    const int row=static_cast<int>(std::floor(v));
    const float along=u+(row&1)*.5f+random(row,61)*.3f;
    return static_cast<int>(hash(static_cast<int>(std::floor(along)),row*7)&0xffffff)+1;
}

struct Paving {
    float base=.36f, vary=.16f, lip=.13f, joint=.17f, fade=.10f, grain=.10f;
    float gleam=.30f;             // how strongly wet stone answers the sky
    float pools=.62f;             // noise level above which water stands
    float poolTone=.34f;
};

void pave(Painter& p, const Look& look, const std::vector<int>& ids, Paving s, int seed) {
    const auto id=[&](int x,int y) {
        return ids[static_cast<std::size_t>(std::clamp(y,0,layerHeight-1)*layerWidth+std::clamp(x+sceneMargin,0,layerWidth-1))]; };
    const auto pool=[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        return fractal(g.u*.013f+seed,g.v*.034f,seed+2)+.16f*(g.depth-.45f)>s.pools;
    };
    p.area(Painter::left,groundTop,Painter::right,layerHeight,[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        const int here=id(x,y);
        const float path=std::max(0.f,1-std::abs(x-look.light.source.x)/(26+92*g.depth));
        const float ripple=noise(x*.085f/g.scale,y*.95f,seed+5);
        if (pool(x,y)) {
            if (!pool(x,y-1)) return look.floor.pick(s.base-s.joint-.05f,x,y,.3f);
            const float sky=s.poolTone+(ripple-.5f)*.22f+path*(.10f+.44f*(ripple>.52f));
            return look.sky.pick(pool(x,y+1) ? sky : sky+.20f,x,y,.4f);
        }
        const float worn=fractal(g.u*.030f,g.v*.05f,seed+8);
        float tone=s.base+(random(here,seed)-.5f)*s.vary+(worn-.5f)*s.grain*2-s.fade*g.depth;
        if (here!=id(x,y+1) || here!=id(x+1,y)) tone-=s.joint;
        else if (here!=id(x,y-1)) tone+=s.lip+path*s.gleam*(random(here,seed+3)>.35f);
        else if (here!=id(x-1,y)) tone+=s.lip*.4f;
        tone+=path*s.gleam*.28f*(ripple>.5f);
        if (random(x*5+seed,y*3)>.985f) tone+=random(x,y)>.5f ? .10f : -.10f;
        return look.floor.pick(tone,x,y,.40f);
    });
}

// Dried lake bed: the salt pushes up in ridges between plates of dark soil.
void crust(Painter& p, const Look& look, const std::vector<int>& ids, int seed) {
    const auto id=[&](int x,int y) {
        return ids[static_cast<std::size_t>(std::clamp(y,0,layerHeight-1)*layerWidth+std::clamp(x+sceneMargin,0,layerWidth-1))]; };
    p.area(Painter::left,groundTop,Painter::right,layerHeight,[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        const int here=id(x,y);
        const float drift=fractal(g.u*.014f,g.v*.036f,seed);
        const float path=std::max(0.f,1-std::abs(x-look.light.source.x)/(40+110*g.depth));
        float tone=.33f+(random(here,seed)-.5f)*.13f+(fractal(g.u*.07f,g.v*.12f,seed+1)-.5f)*.20f-.07f*g.depth;
        const bool ridge=here!=id(x+1,y) || here!=id(x,y+1);
        if (ridge) tone+=.17f+.20f*drift+path*.12f;
        else if (here!=id(x,y-1)) tone-=.10f;
        if (drift>.60f) tone+=(drift-.60f)*1.9f;
        if (random(x*3,y*5+seed)>.988f) tone+=.22f;
        return look.floor.pick(tone,x,y,.5f);
    });
}

void basalt(Painter& p, Painter& glow, const Look& look, const std::vector<int>& ids, int seed, bool emissive) {
    const auto id=[&](int x,int y) {
        return ids[static_cast<std::size_t>(std::clamp(y,0,layerHeight-1)*layerWidth+std::clamp(x+sceneMargin,0,layerWidth-1))]; };
    const auto heat=[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        // Seams run hot toward the edges of the arena and stay dark where people fight.
        const float edge=std::min(1.f,smooth((std::abs(x-240.f)-128)/96)+smooth((y-216.f)/36)*.8f);
        return std::clamp((fractal(g.u*.012f,g.v*.03f,seed+4)-.66f+.28f*edge)*3.6f,0.f,.34f+.66f*edge);
    };
    p.area(Painter::left,groundTop,Painter::right,layerHeight,[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        const int here=id(x,y);
        const float hot=heat(x,y);
        const bool below=here!=id(x,y+1) || here!=id(x+1,y), above=here!=id(x,y-1), beside=here!=id(x-1,y);
        float tone=.37f+(random(here,seed)-.5f)*.18f+(fractal(g.u*.05f,g.v*.09f,seed)-.5f)*.18f-.08f*g.depth;
        if (below) {
            if (hot>.18f && emissive) glow.put(x,y,look.sky.pick(.38f+.62f*hot,x,y,.5f));
            tone-=.24f;
        } else if (above) tone+=.14f;
        else if (beside) tone+=.05f;
        const Color c=look.floor.pick(tone,x,y,.4f);
        const bool near=here!=id(x+2,y) || here!=id(x,y+2) || here!=id(x-2,y) || above;
        return hot>.3f && near ? blend(c,look.sky.flat(.52f),.34f*hot) : c;
    });
}

// Riveted plate with grates let in over the channels below.
void plates(Painter& p, Painter& glow, const Look& look, int seed, bool emissive) {
    constexpr float w=48, h=21;
    p.area(Painter::left,groundTop,Painter::right,layerHeight,[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        const int row=static_cast<int>(std::floor(g.v/h));
        const float along=g.u/w+(row&1)*.5f+40;
        const int column=static_cast<int>(std::floor(along));
        const float left=(along-column)*w*g.scale, right=(1-along+column)*w*g.scale;
        const float top=(g.v/h-row)*h*g.scale, bottom=(1-g.v/h+row)*h*g.scale;
        const float side=std::min(left,right), end=std::min(top,bottom);
        const float path=std::max(0.f,1-std::abs(x-look.light.source.x)/(60+120*g.depth));
        if (left<1 || top<1) return look.floor.pick(.04f,x,y,.2f);
        const bool grate=random(column,row+seed)>.80f && std::abs(x-240)>112;
        if (grate && side>4 && end>3) {
            const bool bar=static_cast<int>(left/2.4f)%2==0;
            if (bar) return look.floor.pick(.30f+path*.1f,x,y,.2f);
            if (emissive) glow.put(x,y,look.sky.pick(.60f+.32f*noise(x*.2f,y*.3f,4),x,y,.6f));
            return look.sky.flat(.45f);
        }
        float tone=.36f+(random(column,row)-.5f)*.12f+(fractal(g.u*.03f,g.v*.05f,seed)-.5f)*.24f-.07f*g.depth+path*.07f;
        if (left<2 || top<2) tone+=.17f+path*.12f;
        else if (right<1.4f || bottom<1.4f) tone-=.12f;
        const bool rivet=std::abs(side-4.2f)<1.05f && std::abs(end-3.4f)<1.05f;
        if (rivet) tone+=(left<right ? left<4.2f : right>4.2f) ? .26f : .06f;
        const float scuff=noise(g.u*.30f+g.v*.4f,g.v*.05f,seed+2);
        if (scuff>.84f) tone+=.08f;
        return look.floor.pick(tone,x,y,.35f);
    });
}

void sand(Painter& p, const Look& look, int seed) {
    p.area(Painter::left,groundTop,Painter::right,layerHeight,[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        const float bend=fractal(g.u*.010f,g.v*.016f,seed)*13;
        const float wave=std::sin(g.v*.62f+bend+g.u*.014f), crest=std::sin((g.v+1.7f)*.62f+bend+g.u*.014f);
        const float drift=fractal(g.u*.016f+9,g.v*.03f,seed+3);
        float tone=.40f+(drift-.5f)*.36f-.09f*g.depth;
        tone+=wave>.55f ? .10f : crest>.55f ? -.09f : 0;
        if (random(x*7+seed,y*3)>.985f) tone+=random(x,y)>.4f ? .22f : -.14f;
        return look.floor.pick(tone,x,y,.5f);
    });
    // Half-buried paving keeps the old road legible.
    for (int i=0;i<26;++i) {
        const float x=random(i,441)*artWidth, y=128+random(i,442)*132;
        const auto g=project(x,y);
        const float w=(9+random(i,443)*13)*g.scale, h=(4+random(i,444)*4)*g.scale;
        p.shape({{x-w,y},{x-w*.7f,y-h},{x+w*.8f,y-h*.8f},{x+w,y+h*.2f},{x+w*.4f,y+h*.6f}},[&](int px,int py) {
            return look.floor.pick(py<y-h*.55f ? .62f : .36f+(random(i,py)-.5f)*.06f,px,py,.4f); });
    }
}

struct Tiles { float w, h, base, contrast, joint, lip; bool checker; };

void tiles(Painter& p, const Look& look, Tiles t, int seed, float growth) {
    p.area(Painter::left,groundTop,Painter::right,layerHeight,[&](int x,int y) {
        const auto g=project(x+.5f,y+.5f);
        const int row=static_cast<int>(std::floor(g.v/t.h)), column=static_cast<int>(std::floor(g.u/t.w));
        const float left=(g.u/t.w-column)*t.w*g.scale, top=(g.v/t.h-row)*t.h*g.scale;
        const float right=t.w*g.scale-left, bottom=t.h*g.scale-top;
        const float path=std::max(0.f,1-std::abs(x-look.light.source.x)/(34+120*g.depth));
        const bool missing=random(column+seed,row*3)>.955f;
        const float wear=fractal(g.u*.020f,g.v*.038f,seed+2);
        const bool overgrown=wear>.66f-growth*.16f;
        const bool joint=left<1 || top<1;
        float tone=t.base+(t.checker ? ((row+column)&1 ? t.contrast : -t.contrast) : (random(column,row+seed)-.5f)*t.contrast*2);
        const float vein=std::abs(fractal(g.u*.045f+row*3.1f,g.v*.075f+column*1.7f,seed+6)-.5f);
        if (vein<.012f) tone-=.10f;
        tone+=(wear-.5f)*.18f-.06f*g.depth;
        if (joint) tone-=t.joint;
        else if (top<2) tone+=t.lip+path*.10f;
        else if (left<2) tone+=t.lip*.4f;
        else if (bottom<1.2f || right<1.2f) tone-=t.lip*.5f;
        if (missing && !joint) tone-=.13f;
        const float ripple=noise(x*.06f/g.scale,y*.9f,seed+5);
        tone+=path*(ripple>.56f ? .11f : .02f);
        if (growth>0 && (joint || overgrown)) {
            const float leaf=noise(x*.55f,y*.75f,seed+9);
            if (joint ? leaf>.62f-growth*.2f : leaf>.52f) return look.floor.pick(.26f+leaf*.34f,x,y,.5f);
        }
        return look.floor.pick(tone,x,y,.40f);
    });
}

// Rings of old script. Lit cells are few, so the middle of the floor stays quiet.
void runes(Painter& p, const Look& look) {
    const Vec c{240,186};
    const Color dim=look.sky.flat(.44f), bright=look.sky.flat(.76f);
    for (int y=122;y<252;++y) for (int x=80;x<400;++x) {
        const Vec d{(x+.5f-c.x)/1.55f,y+.5f-c.y};
        const float r=length(d), a=(std::atan2(d.y,d.x)/pi+1)*24;
        const bool ring=std::abs(r-62)<.55f || std::abs(r-50)<.5f;
        const int mark=static_cast<int>(a);
        const bool glyph=r>52 && r<60 && a-mark>.25f && a-mark<.75f && random(mark*5+static_cast<int>((r-52)/2.1f),static_cast<int>((a-mark)*8))>.52f;
        if ((ring && random(mark,7)>.22f) || glyph) p.put(x,y,random(mark,9)>.66f ? bright : dim);
    }
}

void lip(Painter& p, const Ramp& tones, float tone, int seed, float rough) {
    for (int x=Painter::left;x<Painter::right;++x) {
        const int rise=static_cast<int>(rough*noise(x*.16f,seed*1.3f,seed));
        for (int i=0;i<=rise+1;++i) p.put(x,groundTop-i,tones.pick(tone+(i==rise+1 ? .28f : -.02f*i)+(noise(x*.5f,i*.7f,seed)-.5f)*.12f,x,i,.3f));
        for (int i=1;i<3;++i) p.put(x,groundTop+i,alpha(tones.flat(0),static_cast<Uint8>(i==1 ? 130 : 60)));
    }
}

// ---- Foreground ----

void crate(Painter& p, const Ramp& stone, float x, float y, float w, float h, float tone) {
    p.area(static_cast<int>(x),static_cast<int>(y-h),static_cast<int>(x+w),static_cast<int>(y),[&](int px,int py) {
        const float u=px-x, v=py-(y-h);
        const bool frame=u<2 || v<2 || u>=w-2 || v>=h-2, brace=std::abs(u/w-v/h)<.09f;
        return stone.pick(tone+(frame ? .13f : brace ? .10f : static_cast<int>(v)%5==0 ? -.10f : 0)-(u/w)*.08f+(v<1 ? .18f : 0),px,py,.3f); });
}

// Dark shapes near the viewer frame the floor without stepping into it.
void foreground(Painter& p, const Look& look, int theme) {
    const auto& stone=look.stone;
    const auto mirror=[](int bank,float x) { return bank ? artWidth-x : x; };
    switch (theme) {
    case 0: {
        crate(p,stone,-10,264,30,26,.17f);
        crate(p,stone,3,239,19,16,.17f);
        crate(p,stone,20,267,22,18,.15f);
        p.oval({52,264},11,7,[&](int x,int y) { return stone.pick(.13f+.13f*((x+y*2)%5==0)+(y<260 ? .10f : 0),x,y,.3f); });
        p.oval({52,262},5,2.6f,[&](int x,int y) { return stone.pick(.02f,x,y,.3f); });
        p.shape({{443,272},{446,246},{441,242},{443,237},{461,237},{463,242},{458,246},{461,272}},[&](int x,int y) {
            return stone.pick(.24f-(x-446)*.012f+(y<240 ? .16f : 0),x,y,.3f); });
        for (int i=0;i<4;++i) p.line({444.f,251.f+i*2},{460.f,253.f+i*2},stone.flat(i%2==0 ? .40f : .16f));
        for (int i=0;i<4;++i) grass(p,stone,470+i*6.f,270,20+i*3.f,i+60,.22f);
        break;
    }
    case 1:
        for (int bank=0;bank<2;++bank) {
            const float side=bank ? -1.f : 1.f;
            branch(p,stone,{mirror(bank,-8),bank ? 26.f : 14.f},bank ? pi-.32f : .30f,40,9,side,.16f,bank*17+5);
            p.stroke({mirror(bank,-6),272},{mirror(bank,34),252},15,3,[&](int x,int y) { return stone.pick(.18f+(random(x/3,y)-.5f)*.08f,x,y,.3f); });
            p.stroke({mirror(bank,-6),262},{mirror(bank,18),240},10,2,[&](int x,int y) { return stone.pick(.16f+(random(x/3,y)-.5f)*.08f,x,y,.3f); });
            for (int i=0;i<5;++i) grass(p,stone,mirror(bank,6+i*9.f),271,13+random(i,bank)*9,i+bank*9,.44f);
        }
        break;
    case 2:
    case 10:
        for (int bank=0;bank<2;++bank) {
            const float side=bank ? -1.f : 1.f;
            // Fallen column drums.
            p.shape({{mirror(bank,-10),272},{mirror(bank,-10),244},{mirror(bank,30),250},{mirror(bank,33),270}},[&](int x,int y) {
                const bool drum=static_cast<int>(mirror(bank,x))%14==0;
                return stone.pick(.32f-(y-246)*.010f-(drum ? .16f : (y%4==0 ? .05f : 0)),x,y,.35f); });
            p.oval({mirror(bank,32),260},5,10,[&](int x,int y) { return stone.pick(.26f+(y<256 ? .08f : 0)-(length({(x-mirror(bank,32)),(y-260)*.5f})<2.5f ? .14f : 0),x,y,.3f); });
            for (int i=0;i<6;++i) grass(p,look.floor,mirror(bank,4+i*8.f),271,12+random(i,bank+3)*12,i+bank*11,.36f);
            for (int i=0;i<13;++i) {
                const float x=mirror(bank,-4+i*4.5f), run=(46-i*2.6f)*(.4f+.7f*random(i,bank+31));
                for (int j=0;j<run;++j) {
                    const int px=static_cast<int>(x+std::sin(j*.22f+i)*1.6f);
                    p.put(px,j,look.floor.flat(j%5==0 ? .44f : .16f));
                    if (j%4==1) p.put(px+static_cast<int>(side),j,look.floor.flat(.30f));
                }
            }
        }
        break;
    case 3:
        for (int bank=0;bank<2;++bank) {
            for (int i=0;i<2;++i) {
                const float x=mirror(bank,6+i*40.f), top=232+i*10.f;
                p.area(static_cast<int>(x-6),static_cast<int>(top),static_cast<int>(x+6),272,[&](int px,int py) {
                    return stone.pick(.04f+round(px,x,6,bank ? -1.f : 1.f)*.44f+(py<top+2 ? .22f : (py-static_cast<int>(top))%12==5 ? .12f : 0),px,py,.3f); });
                p.area(static_cast<int>(x-8),static_cast<int>(top)-2,static_cast<int>(x+8),static_cast<int>(top)+1,[&](int px,int py) { return stone.pick(py<top-1 ? .52f : .16f,px,py,.3f); });
            }
            for (int i=0;i<=26;++i) {
                const float t=i/26.f, x=mirror(bank,12+28*t), y=242+6*t+9*std::sin(t*pi);
                p.oval({x,y},1.8f,1.3f,[&](int px,int py) { return stone.pick(i%2==0 ? .44f : .18f,px,py,.2f); });
            }
        }
        break;
    case 5:
        for (int bank=0;bank<2;++bank) {
            boulder(p,stone,{mirror(bank,6),274},34,34,bank ? -1.f : 1.f,.22f,bank+7);
            boulder(p,stone,{mirror(bank,40),274},22,20,bank ? -1.f : 1.f,.24f,bank+17);
            boulder(p,stone,{mirror(bank,66),275},14,11,bank ? -1.f : 1.f,.20f,bank+27);
            for (int i=0;i<16;++i) p.put(static_cast<int>(mirror(bank,4+i*3.f)),static_cast<int>(264-random(i,bank)*14),look.sky.flat(.70f+.2f*random(i,3)));
        }
        break;
    case 6: {
        const Vec hub{6,266};
        p.oval(hub,37,37,[&](int x,int y) {
            const float r=length({x+.5f-hub.x,y+.5f-hub.y}), a=(std::atan2(y+.5f-hub.y,x+.5f-hub.x)/pi+1)*10;
            if (r>31 && a-std::floor(a)>.52f) return Color{0,0,0,0};
            const bool spoke=r>9 && r<24 && std::fmod(a,3.34f)>.8f;
            if (spoke) return Color{0,0,0,0};
            return stone.pick(.20f+(r>30 ? .10f : r>23 ? .04f : .08f)-(y-240)*.003f,x,y,.3f); });
        crate(p,stone,438,268,28,24,.14f);
        crate(p,stone,458,246,26,20,.14f);
        for (int i=0;i<4;++i) p.stroke({430.f-i*5,271},{440.f-i*4,248.f+i*2},2,1.6f,[&](int x,int y) { return stone.pick(x%2==0 ? .44f : .16f,x,y,.2f); });
        break;
    }
    case 7:
    case 8:
        for (int bank=0;bank<2;++bank) {
            boulder(p,stone,{mirror(bank,8),275},34,26,bank ? -1.f : 1.f,.22f,bank+47);
            boulder(p,stone,{mirror(bank,44),275},18,13,bank ? -1.f : 1.f,.22f,bank+57);
            for (int i=0;i<5;++i) kelp(p,stone,mirror(bank,-2+i*7.f),272,58-i*9+random(i,bank)*20,i+bank*7,.16f);
            if (theme==7) {
                coral(p,{mirror(bank,30),258},16,rgb(0x6f2d52),rgb(0xe8767f),bank+3);
                coral(p,{mirror(bank,50),266},12,rgb(0x6a4a2c),rgb(0xf2b56a),bank+8);
            } else for (int i=0;i<5;++i) {
                const bool violet=i%2==bank;
                crystal(p,{mirror(bank,18+i*8.f),268},-pi*.5f+(i-1.5f)*.18f*(bank ? -1 : 1),30-i*4.f,7,
                        violet ? rgb(0x4c2378) : rgb(0x174e78),violet ? rgb(0x9a4fd0) : rgb(0x37a3bd),violet ? rgb(0xd59af5) : rgb(0x9ceee4));
            }
        }
        break;
    case 9:
        for (int bank=0;bank<2;++bank) {
            const float x=mirror(bank,22), side=bank ? -1.f : 1.f;
            // Urns of laurel on low plinths.
            p.area(static_cast<int>(x-19),258,static_cast<int>(x+19),272,[&](int px,int py) { return stone.pick(.30f+(py<260 ? .30f : 0)-std::abs(px-x)*.004f,px,py,.3f); });
            p.shape({{x-9,258},{x-7,254},{x-15,244},{x-16,236},{x+16,236},{x+15,244},{x+7,254},{x+9,258}},[&](int px,int py) {
                return stone.pick(.06f+round(px,x,16,side)*.72f+(py<238 ? .18f : py==246 ? -.12f : 0),px,py,.35f); });
            for (int i=0;i<60;++i) {
                const float a=random(i,bank+61)*2*pi, r=random(i,bank+62);
                const Vec leaf{x+std::cos(a)*r*21,221+std::sin(a)*r*16};
                const Color c=(leaf.x-x)*side<-3 ? rgb(0x8fa07a) : leaf.y<217 ? rgb(0x6c8268) : rgb(0x3f5457);
                p.shape({leaf+Vec{-3,1},leaf+Vec{0,-2},leaf+Vec{3,0},leaf+Vec{0,2}},[&](int,int) { return c; });
            }
        }
        break;
    default: break;
    }
}

void volcano(Painter& p, const Look& look, float x, float base, float h, float w) {
    for (int y=static_cast<int>(base-h);y<base;++y) {
        const float t=(y-(base-h))/h, half=5+w*std::pow(t,1.35f);
        for (int px=static_cast<int>(x-half);px<=x+half;++px) {
            const float u=(px-x)/half;
            const float ridges=fractal(px*.09f,y*.035f,8);
            const float flow=std::abs(std::sin(px*.21f+fractal(px*.05f,y*.06f,3)*7));
            const bool lava=flow<.13f && t<.72f && std::abs(u)<.62f;
            p.put(px,y,lava ? look.sky.pick(.95f-t*.42f,px,y,.5f) : look.sky.pick(.17f+(u<0 ? .06f : -.04f)+(ridges-.5f)*.20f+t*.14f,px,y,.5f));
        }
    }
    p.area(static_cast<int>(x)-5,static_cast<int>(base-h)-1,static_cast<int>(x)+6,static_cast<int>(base-h)+2,[&](int px,int y) { return look.sky.pick(1,px,y); });
}

void distance(Painter& p, const Look& look, int theme) {
    const float h=look.light.horizon;
    const Color lit=rgb(0xffb45a);
    switch (theme) {
    case 0:
        ridge(p,look.sky,h,16,56,.010f,11,.24f,.44f);
        ridge(p,look.sky,h,8,34,.013f,17,.17f,.40f);
        town(p,176,306,{h,5,15,6,12,4},look.sky.flat(.15f),look.sky.flat(.08f),lit);
        break;
    case 1:
        ridge(p,look.sky,h,10,34,.009f,12,.44f,.66f);
        ridge(p,look.sky,h,4,30,.012f,23,.27f,.58f);
        for (int i=0;i<26;++i) {
            const float x=random(i,451)*artWidth, y=h-4-random(i,452)*9;
            p.line({x,y+4},{x,y-6},look.sky.flat(.22f));
            p.oval({x,y-7},3.5f,3,[&](int px,int py) { return (px+py)%2==0 ? look.sky.flat(.22f) : Color{0,0,0,0}; });
        }
        town(p,206,244,{h-6,7,11,10,15,14,false},look.sky.flat(.16f),look.sky.flat(.10f),lit);
        break;
    case 2:
        ridge(p,look.sky,h,10,42,.012f,13,.34f,.56f);
        ridge(p,look.sky,h,4,34,.015f,29,.22f,.52f);
        town(p,20,120,{h-2,8,22,7,13,24},look.sky.flat(.25f),look.sky.flat(.19f),rgb(0xd9f2a4));
        break;
    case 3:
        ridge(p,look.sky,h,12,46,.011f,14,.26f,.54f);
        town(p,300,480,{h,6,20,6,12,34},look.sky.flat(.18f),look.sky.flat(.10f),lit);
        ridge(p,look.sky,h,2,18,.016f,31,.14f,.44f);
        break;
    case 4:
        ridge(p,look.sky,h,10,54,.010f,15,.25f,.46f);
        ridge(p,look.sky,h,4,30,.013f,21,.17f,.42f);
        town(p,18,190,{h,5,16,6,13,44},look.sky.flat(.14f),look.sky.flat(.08f),lit);
        break;
    case 5:
        ridge(p,look.sky,h,10,44,.012f,16,.30f,.58f);
        volcano(p,look,236,h,72,96);
        ridge(p,look.sky,h,2,20,.017f,33,.16f,.50f);
        break;
    case 6: {
        // The back of the hall: tall slits of firelight between buttresses.
        p.area(Painter::left,0,Painter::right,groundTop,masonry(look.sky,{7,15,.08f,6},[&](int x,int y) {
            const float d=length({(x-look.light.source.x)*.8f,static_cast<float>(y)-90});
            return .15f+.20f*std::max(0.f,1-d/150)-(y<30 ? (30-y)*.004f : 0); }));
        for (int i=0;i<9;++i) {
            const float x=22+i*54.f;
            p.area(static_cast<int>(x-5),34,static_cast<int>(x+5),86,[&](int px,int py) {
                if (py<40 && length({px+.5f-x,(py-39.f)})>5) return Color{0,0,0,0};
                return (px-static_cast<int>(x)+20)%5==0 || py%13==0 ? look.sky.flat(.12f) : look.sky.pick(.40f+(py-34)*.004f,px,py,.6f); });
        }
        for (const auto& gear : {Vec{398,60},Vec{446,84}}) p.oval(gear,30,30,[&](int x,int y) {
            const float r=length({x+.5f-gear.x,y+.5f-gear.y}), a=(std::atan2(y+.5f-gear.y,x+.5f-gear.x)/pi+1)*9;
            const bool tooth=r>25 && a-std::floor(a)>.5f, gap=r>7 && r<18 && std::fmod(a,3)>.7f;
            return tooth || gap ? Color{0,0,0,0} : look.sky.pick(r>17 ? .13f : .19f,x,y,.4f); });
        break;
    }
    case 7:
        ridge(p,look.sky,h+6,12,52,.012f,18,.42f,.34f);
        town(p,30,250,{h+6,14,40,8,16,54},look.sky.flat(.30f),look.sky.flat(.30f),look.sky.flat(.42f));
        ridge(p,look.sky,h+10,4,30,.018f,35,.24f,.30f);
        break;
    case 8:
        ridge(p,look.sky,h+6,10,44,.013f,19,.40f,.32f);
        town(p,60,430,{h+6,18,46,9,17,64},look.sky.flat(.28f),look.sky.flat(.28f),rgb(0x8ff5ef));
        ridge(p,look.sky,h+10,3,22,.019f,37,.22f,.28f);
        break;
    case 9:
        ridge(p,look.sky,h,8,34,.010f,20,.50f,.76f);
        for (int i=0;i<13;++i) {
            const float x=90+i*24.f+random(i,461)*9, w=7+random(i,462)*9, top=h-9-random(i,463)*16;
            p.area(static_cast<int>(x-w),static_cast<int>(top),static_cast<int>(x+w),static_cast<int>(h),[&](int px,int py) { return look.sky.pick((px<x ? .58f : .46f)+(py%6==0 ? -.05f : 0),px,py,.4f); });
            p.oval({x,top},w*.8f,w*.9f,[&](int px,int py) { return py<top ? look.sky.pick(px<x-w*.2f ? .70f : .50f,px,py,.4f) : Color{0,0,0,0}; });
            p.line({x,top-w*.9f},{x,top-w*.9f-4},look.sky.flat(.50f));
        }
        for (int i=0;i<16;++i) {
            const float x=random(i,471)*artWidth, top=h-16-random(i,472)*16;
            p.shape({{x-3,h},{x-2.4f,top+8},{x,top},{x+2.4f,top+8},{x+3,h}},[&](int px,int py) { return look.sky.pick(px<x ? .32f : .20f,px,py,.3f); });
        }
        break;
    default:
        ridge(p,look.sky,h,18,58,.012f,22,.32f,.54f);
        for (int i=0;i<44;++i) {
            const float x=random(i,481)*artWidth, y=h-4-random(i,482)*13, r=5+random(i,483)*8;
            p.oval({x,y},r,r*.8f,[&](int px,int py) { return look.sky.pick(.24f+(py<y-r*.3f ? .14f : 0)+(noise(px*.5f,py*.5f,i)-.5f)*.16f,px,py,.4f); });
        }
        break;
    }
}

// Light falling through water: a bright, broken surface and shafts that fan out below it.
void shafts(Painter& p, const Look& look, int seed) {
    p.area(Painter::left,0,Painter::right,layerHeight,[&](int x,int y) {
        const Vec d{x-look.light.source.x,y-look.light.source.y+40};
        const float fan=d.x/std::max(20.f,d.y)*62;
        const float beam=noise(fan*.20f,3.1f,seed)*.65f+noise(fan*.62f,8.7f,seed)*.35f;
        const float fade=std::max(0.f,1-y/142.f);
        const float net=y<20 ? std::abs(noise(x*.055f,y*.34f,seed+7)-.5f) : 1;
        float tone=skyTone(look,x,y)+std::max(0.f,beam-.47f)*1.35f*fade;
        if (net<.05f) tone+=.30f*(1-y/20.f);
        return look.sky.pick(tone,x,y,.8f);
    });
}

// The title keeps the lighthouse on its headland, with the sea open on the left.
void headland(Painter& p, const Look& look) {
    const auto& stone=look.stone;
    Outline cliff{{208,272}};
    for (int i=0;i<=30;++i) {
        const float x=214+i*9.8f, t=i/30.f;
        cliff.push_back({x,236-66*smooth(t*1.5f)+8*(random(i,491)-.5f)*(1-t*.4f)});
    }
    cliff.push_back({510,272});
    p.shape(cliff,[&](int x,int y) {
        const float strata=fractal(x*.035f+y*.02f,y*.16f,5), crack=std::abs(fractal(x*.08f,y*.035f,9)-.5f);
        const float face=std::floor((fractal(x*.045f,y*.07f,12)-.5f)*8)/8;
        return stone.pick(.30f+face*.9f+(strata-.5f)*.24f-(crack<.018f ? .16f : 0)-(y-190)*.0012f-(x-300)*.0004f,x,y,.4f); });
    const float cx=402, base=178;
    p.shape({{cx-19,base},{cx-12,86},{cx+12,86},{cx+19,base}},[&](int x,int y) {
        const float half=12+(y-86)*.076f;
        const int band=(y-86)/19;
        return stone.pick((band%2==0 ? .18f : -.02f)+round(x,cx,half,-1)-(y%6==0 ? .06f : 0)+(random(x/5+y/6*7,3)-.5f)*.07f,x,y,.35f); });
    p.area(static_cast<int>(cx-17),82,static_cast<int>(cx+17),87,[&](int x,int y) { return stone.pick(y<83 ? .80f : .22f,x,y,.3f); });
    for (int x=-16;x<=16;x+=4) p.line({cx+x,76},{cx+x,82},stone.flat(.30f));
    p.line({cx-17,76},{cx+17,76},stone.flat(.52f));
    p.area(static_cast<int>(cx-10),64,static_cast<int>(cx+10),82,[&](int x,int y) {
        if ((x-static_cast<int>(cx)+35)%5==0) return stone.flat(.10f);
        const float d=length({x+.5f-cx,y+.5f-73});
        return blend(rgb(0xff9a3c),rgb(0xfff3c4),std::clamp(1.2f-d*.11f,0.f,1.f)); });
    p.shape({{cx-14,65},{cx-4,52},{cx+4,52},{cx+14,65}},[&](int x,int y) { return stone.pick(x<cx-4 ? .52f : .18f,x,y,.3f); });
    p.line({cx,52},{cx,42},stone.flat(.40f));
    for (int i=0;i<4;++i) p.area(static_cast<int>(cx-2),98+i*18,static_cast<int>(cx+3),106+i*18,[&](int,int y) { return i%2==1 ? rgb(0xffb14e) : stone.flat(y==98+i*18 ? .44f : .04f); });
    // The keeper's cottage.
    p.area(430,152,462,176,masonry(stone,{4,8,.08f,3},[&](int x,int) { return .36f-(x-430)*.004f; }));
    p.shape({{426,153},{434,139},{459,139},{467,153}},[&](int x,int y) { return stone.pick(.20f+(y%3==0 ? .12f : 0)-(x-430)*.002f,x,y,.3f); });
    p.area(452,132,457,143,[&](int x,int y) { return stone.pick(x<454 ? .40f : .14f,x,y,.3f); });
    for (int x : {436,449}) p.area(x,158,x+5,164,[&](int px,int py) { return px==x+2 || py==161 ? stone.flat(.1f) : rgb(0xffb14e); });
}

void ledge(Painter& p, const Look& look) {
    Outline rock{{216,272}};
    for (int i=0;i<=28;++i) rock.push_back({222+i*10.f,238-1.6f*random(i,501)-(i<3 ? -9.f+i*3 : 0)});
    rock.push_back({510,272});
    p.shape(rock,[&](int x,int y) {
        const float face=std::floor((fractal(x*.05f,y*.10f,14)-.5f)*7)/7;
        const float path=std::max(0.f,1-std::abs(x-look.light.source.x)/90);
        return look.floor.pick((y<241 ? .52f+path*.22f : .26f)+face*.6f-(y-240)*.007f,x,y,.4f); });
    for (int i=0;i<22;++i) grass(p,look.floor,232+i*13.f+random(i,511)*8,239,8+random(i,512)*9,i+80,.26f);
}

} // namespace

const SceneLight& sceneLight(int theme) { return looks()[static_cast<std::size_t>(theme)].light; }
Color sceneShade(int theme) { return looks()[static_cast<std::size_t>(theme)].stone.tones[0]; }

std::vector<Color> paintScene(int theme, SceneLayer layer) {
    const Look& look=looks()[static_cast<std::size_t>(theme)];
    const bool title=theme==titleTheme, submerged=theme==7 || theme==8, hall=theme==6;
    const int horizon=static_cast<int>(look.light.horizon);
    const Vec toward{look.light.source.x<240 ? -1.f : 1.f,-1};
    Painter p;
    switch (layer) {
    case SceneLayer::Sky:
        if (submerged) {
            shafts(p,look,theme);
            break;
        }
        p.area(Painter::left,0,Painter::right,layerHeight,[&](int x,int y) { return look.sky.pick(skyTone(look,x,y),x,y,.62f); });
        if (hall) break;
        if (theme!=5) stars(p,look,.008f,theme*31+3);
        if (theme>=9) eclipse(p,look,look.disc);
        else moon(p,look,look.disc);
        clouds(p,look,theme+3);
        water(p,look,horizon,title ? layerHeight : 130,theme==5 ? .34f : .26f,theme+5);
        break;
    case SceneLayer::Far:
        distance(p,look,theme);
        break;
    case SceneLayer::Near:
        switch (theme) {
        case 0: quay(p,look); break;
        case 1: orchard(p,look); break;
        case 2: abbey(p,look); break;
        case 3: floodgate(p,look); break;
        case 5: kilnRoad(p,look); break;
        case 6: forge(p,look); break;
        case 7: drownedSteps(p,look); break;
        case 8: sunkenCourt(p,look); break;
        case 9: ivoryCourt(p,look); break;
        case 10: medusaCourt(p,look); break;
        default: headland(p,look); break;
        }
        p.rim(toward,look.light.key,hall ? .10f : .26f,look.stone.flat(0),.28f);
        p.mist(title ? 150.f : 100.f,title ? 250.f : 126.f,look.haze,hall ? .30f : .55f);
        break;
    case SceneLayer::Floor:
    case SceneLayer::Glow: {
        Painter glow;
        const bool emissive=layer==SceneLayer::Glow;
        if (emissive && theme!=5 && theme!=6 && theme!=8) return {};
        const auto cobbles=[&](float w,float h) { return survey([=](Ground g) { return cobble(g.u/w,g.v/h,theme*7+2); }); };
        const auto slabs=[&](float w,float h) { return survey([=](Ground g) { return slab(g.u/w,g.v/h); }); };
        switch (theme) {
        case 0: pave(p,look,cobbles(15,8.2f),{.43f,.17f,.14f,.18f,.10f,.10f,.32f,.665f,.36f},20); break;
        case 1: crust(p,look,cobbles(27,13),21); break;
        case 2: pave(p,look,slabs(30,12),{.42f,.17f,.13f,.17f,.10f,.13f,.26f,.655f,.40f},22); break;
        case 3: pave(p,look,slabs(44,15),{.43f,.14f,.13f,.17f,.10f,.12f,.28f,.665f,.30f},23); break;
        case 5: basalt(p,glow,look,cobbles(21,10.5f),25,emissive); break;
        case 6: plates(p,glow,look,26,emissive); break;
        case 7: sand(p,look,27); break;
        case 8: tiles(p,look,{34,15,.40f,.06f,.16f,.12f,false},28,.12f); if (emissive) runes(glow,look); break;
        case 9: tiles(p,look,{36,16,.66f,.075f,.16f,.09f,true},29,0); break;
        case 10: tiles(p,look,{32,14,.42f,.07f,.17f,.13f,false},30,.62f); break;
        default: ledge(p,look); break;
        }
        if (emissive) return glow.take();
        if (!title) lip(p,look.stone,submerged || theme==9 ? .46f : .34f,theme,theme==1 || theme==5 || submerged ? 3.f : 1.2f);
        break;
    }
    case SceneLayer::Front:
        if (title) return {};
        foreground(p,look,theme);
        p.rim(toward,look.light.key,.30f,look.stone.flat(0),.5f);
        break;
    case SceneLayer::Count: break;
    }
    return p.take();
}

} // namespace tideward::drawing
