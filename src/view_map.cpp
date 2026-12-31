#include "view_paint.hpp"

// The chart: every region painted as a small country seen from above, at the resolution of the art.
// Land rises in steps with lit rims and dark faces, surf runs along each shore, and woods, peaks and
// ruins stand between the sites.
namespace tideward::drawing {

namespace {

constexpr int mapWidth=artChartWidth, mapHeight=height/2;

// What a site stands on.
enum class Bed { Land, Shore, Islet, Water };

struct Country {
    Ramp land, water;
    Color sand, surf, shade;
    float level;            // how much of the country is dry
    float landTone, step;   // the tone of the lowest ground, and what each step up adds
    float waterTone;
    int seed;
};

const Country& country(int region) {
    static const std::array<Country,regionCount> table{{
        // The Drowned Coast: moonlit pasture and pine woods broken up by a cold sea.
        {ramp(0x0c1b22,0x143029,0x1e4736,0x2f6143,0x4a7d4c,0x74994f,0xa9b765,0xe6dc98),
         ramp(0x061222,0x0a1d33,0x0f2b47,0x153e5c,0x1f5672,0x357c8c,0x6cb0a8,0xc4e6cc),
         rgb(0xb9a878),rgb(0xc9e9d2),rgb(0x08121f),.10f,.36f,.115f,.34f,3},
        // The Ashen Reach: burnt ground, with fire where the sea should be.
        {ramp(0x140b12,0x251720,0x3a242a,0x553634,0x744c3d,0x986a4c,0xbf9264,0xeac793),
         ramp(0x21060f,0x430c15,0x72151a,0xa8301a,0xd95a1c,0xf78c2b,0xffc152,0xffeea6),
         rgb(0x2a1218),rgb(0xf58a34),rgb(0x0d060c),.40f,.33f,.105f,.13f,11},
        // The Deep: a pale sea bed around a trench with no floor.
        {ramp(0x081429,0x0d2341,0x15375c,0x1f5075,0x306f8a,0x52939c,0x88bdad,0xcdebc9),
         ramp(0x02040f,0x050a1e,0x09132f,0x0f2045,0x18335f,0x27507e,0x4583a3,0x93d3cf),
         rgb(0x5fa39c),rgb(0x7fe3dc),rgb(0x030715),.20f,.37f,.110f,.24f,23},
        // The Ivory Expanse: worn marble country cut by jade water.
        {ramp(0x3a3158,0x564a6e,0x776982,0x988a94,0xb8a9a0,0xd3c5ab,0xeadfc0,0xfdf7e0),
         ramp(0x0c1f2e,0x12313b,0x1a4a4b,0x25675d,0x38866f,0x5fae86,0x9ed4a4,0xe2f5cf),
         rgb(0xf0e2ba),rgb(0xeefbe0),rgb(0x2b2347),.16f,.40f,.105f,.40f,37},
    }};
    return table[static_cast<std::size_t>(region)];
}

Bed bed(int site) {
    switch (site) {
    case 1: case 10: case 27: case 9+7: return Bed::Shore;
    case 3: case 6: case 7: case finalNode: return Bed::Islet;
    case 5: case 13: case 25: case 26: return Bed::Water;
    default: return Bed::Land;
    }
}

float bump(float x, float y, Vec at, float reach) {
    const float dx=(x-at.x)/reach, dy=(y-at.y)/(reach*.82f);
    return std::exp(-(dx*dx+dy*dy)*.5f);
}

// Dry above zero, flooded below. Coordinates are those of the screen.
float ground(int region, float x, float y) {
    const Country& c=country(region);
    float value=(fractal(x*.0098f,y*.0122f,c.seed)-.5f)*2.3f+c.level;
    switch (region) {
    case 0:
        value+=.62f*(1-x/300)+.95f*bump(x,y,{655,205},78)-.35f*bump(x,y,{530,190},60);
        break;
    case 1:
        value+=.55f*bump(x,y,{470,170},120)-.9f*bump(x,y,{560,440},92)-.7f*bump(x,y,{20,330},50);
        break;
    case 2: {
        const float along=std::clamp((x-380)/330,0.f,1.f);
        const float trench=std::abs(y-(478-along*400+34*std::sin(x*.021f)));
        value-=x>330 ? 1.5f*std::exp(-trench*trench/(2*52*52)) : .2f;
        value-=.8f*std::exp(-std::pow((y-332-22*std::sin(x*.02f))/20,2.f))*(x<250 ? 1 : 0);
        break;
    }
    default:
        value-=.75f*std::exp(-std::pow((y-216-30*std::sin(x*.013f+.6f))/22,2.f));
        value-=.95f*std::exp(-std::pow((x-556+26*std::sin(y*.02f))/30,2.f))*(y>250 ? 1.f : .25f);
        value-=.5f*bump(x,y,{20,150},60);
        break;
    }
    for (int i=0;i<=lanternNode;++i) {
        if (sites[i].region!=region) continue;
        const Vec p=sites[i].chart;
        if (std::abs(x-p.x)>190 || std::abs(y-p.y)>170) continue;
        switch (bed(i)) {
        case Bed::Land: value+=.95f*bump(x,y,p+Vec{0,6},38); break;
        case Bed::Shore: value+=.85f*bump(x,y,p+Vec{-26,2},30)-.95f*bump(x,y,p+Vec{34,12},28); break;
        case Bed::Islet: value+=1.9f*bump(x,y,p+Vec{0,8},24)-1.1f*bump(x,y,p,58); break;
        case Bed::Water: value-=1.25f*bump(x,y,p,44); break;
        }
    }
    return value;
}

class Sheet {
public:
    Sheet() : pixels(static_cast<std::size_t>(mapWidth*mapHeight),Color{0,0,0,255}) {}
    static bool inside(int x, int y) { return x>=0 && x<mapWidth && y>=0 && y<mapHeight; }
    static std::size_t index(int x, int y) { return static_cast<std::size_t>(y*mapWidth+x); }
    void put(int x, int y, Color c) { if (inside(x,y)) pixels[index(x,y)]=c; }
    // Open water carries an alpha just short of solid, so the chart can tell where light may catch.
    void open(int x, int y) { if (inside(x,y)) pixels[index(x,y)].a=254; }
    void tint(int x, int y, Color c, float amount) {
        if (inside(x,y)) pixels[index(x,y)]=blend(pixels[index(x,y)],c,amount);
    }
    std::vector<Color> pixels;
};

// Steps from the nearest shore, positive inland. Two sweeps are close enough for bands of surf.
std::vector<float> shoreline(const std::vector<float>& dry) {
    const auto measure=[&](bool land) {
        std::vector<float> d(dry.size());
        for (std::size_t i=0;i<d.size();++i) d[i]=(dry[i]>0)==land ? 999.f : 0.f;
        const auto pull=[&](int x,int y,int dx,int dy,float cost) {
            if (Sheet::inside(x+dx,y+dy)) d[Sheet::index(x,y)]=std::min(d[Sheet::index(x,y)],d[Sheet::index(x+dx,y+dy)]+cost);
        };
        for (int y=0;y<mapHeight;++y) for (int x=0;x<mapWidth;++x) {
            pull(x,y,-1,0,1); pull(x,y,0,-1,1); pull(x,y,-1,-1,1.4f); pull(x,y,1,-1,1.4f);
        }
        for (int y=mapHeight-1;y>=0;--y) for (int x=mapWidth-1;x>=0;--x) {
            pull(x,y,1,0,1); pull(x,y,0,1,1); pull(x,y,1,1,1.4f); pull(x,y,-1,1,1.4f);
        }
        return d;
    };
    auto inland=measure(true);
    const auto offshore=measure(false);
    for (std::size_t i=0;i<inland.size();++i) if (dry[i]<=0) inland[i]=-offshore[i];
    return inland;
}

struct Survey {
    std::vector<float> shore;   // distance to the water's edge
    std::vector<int> level;     // how many steps up the ground is
    float at(int x, int y) const {
        return shore[Sheet::index(std::clamp(x,0,mapWidth-1),std::clamp(y,0,mapHeight-1))];
    }
    int height(int x, int y) const {
        return level[Sheet::index(std::clamp(x,0,mapWidth-1),std::clamp(y,0,mapHeight-1))];
    }
};

Survey survey(int region) {
    const Country& c=country(region);
    std::vector<float> dry(static_cast<std::size_t>(mapWidth*mapHeight));
    for (int y=0;y<mapHeight;++y) for (int x=0;x<mapWidth;++x) dry[Sheet::index(x,y)]=ground(region,x*2.f,y*2.f);
    Survey result{shoreline(dry),std::vector<int>(dry.size())};
    for (int y=0;y<mapHeight;++y) for (int x=0;x<mapWidth;++x) {
        const std::size_t i=Sheet::index(x,y);
        const float inland=result.shore[i];
        if (inland<=0) continue;
        float rise=fractal(x*.030f,y*.038f,c.seed+9)*5.2f-1.35f;
        // Sites and their names sit on open, level ground.
        for (int site=0;site<=lanternNode;++site) if (sites[site].region==region)
            rise-=2.6f*bump(x*2.f,y*2.f,sites[site].chart+Vec{0,14},34);
        result.level[i]=std::clamp(static_cast<int>(std::floor(std::min(rise,(inland-3)*.34f))),0,3);
    }
    return result;
}

void paintGround(Sheet& sheet, const Survey& land, int region) {
    const Country& c=country(region);
    const bool molten=region==1, deep=region==2;
    for (int y=0;y<mapHeight;++y) for (int x=0;x<mapWidth;++x) {
        const float shore=land.at(x,y);
        const float grain=fractal(x*.11f,y*.15f,c.seed+4)-.5f;
        if (shore<=0) {
            const float out=-shore, wide=fractal(x*.018f,y*.026f,c.seed+6);
            float tone=c.waterTone+(wide-.5f)*.22f;
            if (molten) {
                // Heat gathers in the middle of the flow and crusts over at its edges.
                const float crack=std::abs(fractal(x*.055f,y*.080f,c.seed+7)-.5f);
                tone+=.10f*std::min(1.f,out/9)+(crack<.020f ? .44f : crack<.044f ? .20f : 0.f);
            } else tone+=.30f*std::exp(-out/5.5f)-.10f*std::min(1.f,out/34);
            // Long swells, drawn as short level strokes.
            if (!molten && !deep && random(x/6+y*3,y*7+c.seed)<.05f && (y%4)==1 && out>8) tone+=.16f;
            Color sea=c.water.pick(tone,x,y);
            // Surf: a bright line at the shore and a broken one further out.
            if (out<=1.2f) sea=blend(c.surf,sea,molten ? .10f : .22f);
            else if (!molten && out>4.2f && out<=5.4f && fractal(x*.09f,y*.09f,c.seed+3)>.46f) sea=blend(sea,c.surf,.34f);
            else if (!molten && out>9.2f && out<=10.4f && fractal(x*.08f,y*.08f,c.seed+5)>.54f) sea=blend(sea,c.surf,.17f);
            // High ground throws its shadow on the water below it.
            if (land.at(x,y-2)>0) sea=blend(sea,c.shade,molten ? .30f : .52f);
            sheet.put(x,y,sea);
            if (out>6) sheet.open(x,y);
            continue;
        }
        const int level=land.height(x,y);
        float tone=c.landTone+level*c.step+grain*.20f+(fractal(x*.024f,y*.03f,c.seed+2)-.5f)*.18f;
        // Steps catch the light along their upper left edge and drop a dark face to the south.
        const bool lip=land.height(x,y-1)<level || land.height(x-1,y)<level;
        if (lip) tone+=.17f;
        else if (land.height(x+1,y)<level) tone-=.12f;
        Color earth=c.land.pick(tone,x,y,.62f);
        if (land.height(x,y-1)>level || land.height(x,y-2)>level) earth=c.land.pick(c.landTone-.25f+grain*.12f,x,y,.4f);
        else if (land.height(x,y-3)>level || land.height(x-1,y-2)>level) earth=blend(earth,c.shade,.32f);
        if (shore<=1.1f) earth=land.at(x,y+1)<=0 ? blend(c.sand,c.shade,.42f) : c.sand;
        else if (shore<=2.6f && grain>-.08f) earth=blend(c.sand,earth,.45f);
        sheet.put(x,y,earth);
    }
}

// Chart lines, kept to the water so they never fight the land.
void paintGrid(Sheet& sheet, const Survey& land, int region) {
    const Country& c=country(region);
    for (int y=0;y<mapHeight;++y) for (int x=0;x<mapWidth;++x) {
        if (land.at(x,y)>-3) continue;
        const bool down=x%44==14 && y%4<2, across=y%44==8 && x%4<2;
        if (down || across) sheet.tint(x,y,c.surf,region==1 ? .16f : .13f);
    }
}

// Things that stand on the ground, each lit from the upper left.
struct Growth {
    Sheet& sheet;
    const Country& c;

    void shadow(int x, int y, int w) const {
        for (int i=0;i<w;++i) sheet.tint(x+i,y,c.shade,.38f);
        for (int i=1;i<w;++i) sheet.tint(x+i+1,y+1,c.shade,.24f);
    }
    void pine(int x, int y, int h, const std::array<Color,3>& tones) const {
        shadow(x-1,y,4);
        for (int row=0;row<h;++row) {
            const int half=std::min(row/2+(row%3==2 ? 1 : 0),3);
            for (int i=-half;i<=half;++i)
                sheet.put(x+i,y-h+row,i<0 && row%3!=2 ? tones[2] : i>0 || row%3==2 ? tones[0] : tones[1]);
        }
        sheet.put(x,y,tones[0]);
    }
    void bush(int x, int y, int r, const std::array<Color,3>& tones) const {
        shadow(x-r,y,r*2+1);
        for (int j=-r;j<=r-1;++j) for (int i=-r;i<=r;++i) {
            if (i*i+j*j>r*r+1) continue;
            const float light=-(i*.7f+j)/static_cast<float>(r);
            sheet.put(x+i,y-r+j,light>.45f ? tones[2] : light>-.35f ? tones[1] : tones[0]);
        }
    }
    void snag(int x, int y, int h, Color wood) const {
        shadow(x,y,3);
        for (int i=0;i<h;++i) sheet.put(x,y-i,wood);
        sheet.put(x-1,y-h+2,wood); sheet.put(x-2,y-h+1,wood);
        sheet.put(x+1,y-h+1,wood); sheet.put(x+2,y-h,wood); sheet.put(x+1,y-h+3,wood);
    }
    void peak(int x, int y, int h, float spread, int seed, Color cap, float capped) const {
        for (int row=0;row<h;++row) {
            const float t=(row+1.f)/h, half=t*h*spread+(random(seed,row)-.5f)*1.6f;
            const float crest=x+(noise(row*.35f,seed*1.7f)-.5f)*h*.22f*t;
            for (int i=static_cast<int>(std::floor(x-half));i<=static_cast<int>(std::ceil(x+half));++i) {
                const float side=i-crest;
                float tone=side<0 ? .70f-.16f*t : .27f-.06f*t;
                tone+=(fractal(i*.28f,(y-h+row)*.22f,seed)-.5f)*.26f;
                if (std::abs(i-x)>half-1.1f) tone-=.16f;
                const bool white=t<capped+(random(i,seed)-.5f)*.18f;
                const Color rock=white ? blend(cap,c.shade,side<0 ? 0.f : .34f) : c.land.pick(tone,i,y-h+row,.6f);
                if (row>h-3 && threshold(i,y-h+row)>.55f) continue;
                sheet.put(i,y-h+row,rock);
            }
        }
        for (int i=0;i<static_cast<int>(h*spread*1.5f);++i) for (int j=0;j<3;++j)
            if (threshold(x+i,y+j)>.3f+j*.2f) sheet.tint(x+2+i,y+j-1,c.shade,.40f);
    }
    void column(int x, int y, int h, const std::array<Color,3>& tones, bool whole) const {
        shadow(x,y,4);
        for (int i=0;i<h;++i) { sheet.put(x,y-i,tones[2]); sheet.put(x+1,y-i,tones[1]); sheet.put(x+2,y-i,tones[0]); }
        for (int i=-1;i<4;++i) { sheet.put(x+i,y,tones[i<1 ? 2 : 0]); if (whole) sheet.put(x+i,y-h,tones[i<2 ? 2 : 1]); }
    }
    void weed(int x, int y, int h, int seed, Color dark, Color light) const {
        for (int blade=0;blade<3;++blade) {
            const int tall=h-static_cast<int>(random(seed,blade)*3);
            for (int i=0;i<tall;++i)
                sheet.put(x+blade*2+static_cast<int>(std::round(std::sin(i*.8f+seed+blade))),y-i,i>tall/2 ? light : dark);
        }
    }
    void shards(int x, int y, int h, const std::array<Color,3>& tones) const {
        shadow(x-2,y,6);
        for (int spike=0;spike<3;++spike) {
            const int tall=spike==1 ? h : h*2/3, lean=spike-1;
            for (int i=0;i<tall;++i) {
                const int at=x+spike*2-2+lean*i/3;
                sheet.put(at,y-i,tones[2]);
                if (i<tall-1) sheet.put(at+1,y-i,tones[i<tall/2 ? 0 : 1]);
            }
        }
    }
};

float routeGap(int region, Vec p) {
    float gap=999;
    for (const auto& pair : routes) {
        if (sites[pair[0]].region!=region || sites[pair[1]].region!=region) continue;
        const Vec a=sites[pair[0]].chart, d=sites[pair[1]].chart-a;
        const float t=std::clamp(((p.x-a.x)*d.x+(p.y-a.y)*d.y)/(d.x*d.x+d.y*d.y),0.f,1.f);
        gap=std::min(gap,length(p-(a+d*t)));
    }
    return gap;
}

// Open ground is kept around every site, its name and the roads between them.
bool vacant(int region, Vec p, float road) {
    for (int i=0;i<=lanternNode;++i) {
        if (sites[i].region!=region) continue;
        const Vec d=p-sites[i].chart;
        const float half=std::max(30.f,textWidth(sites[i].name,2)*.5f+6);
        if ((std::abs(d.x)<32 && d.y>-34 && d.y<34) || (std::abs(d.x)<half && d.y>12 && d.y<48)) return false;
    }
    return routeGap(region,p)>road;
}

void paintGrowth(Sheet& sheet, const Survey& land, int region) {
    const Country& c=country(region);
    const Growth grow{sheet,c};
    struct Peak { Vec at; int h; float spread; };
    // Ranges are placed by hand, between the roads.
    const std::array<std::vector<Peak>,regionCount> ranges{{
        {{{300,104},12,.86f},{{330,118},18,.80f},{{356,128},13,.90f},{{20,196},15,.84f},{{44,214},19,.80f},{{18,236},13,.9f},
          {{306,352},11,.9f},{{328,366},15,.86f}},
        {{{430,176},17,.86f},{{560,188},16,.9f},{{494,212},40,.86f},{{250,214},13,.9f},{{228,226},17,.84f},{{30,220},14,.9f},
          {{52,236},18,.84f},{{450,330},13,.9f},{{596,300},16,.86f},{{622,316},12,.9f}},
        {{{234,196},15,.9f},{{212,212},19,.84f},{{30,214},16,.9f},{{54,226},12,.9f},{{420,196},16,.86f},{{446,210},12,.9f},
          {{640,330},20,.84f},{{668,350},15,.9f},{{608,352},13,.9f}},
        {{{236,196},14,.9f},{{24,342},17,.84f},{{48,356},13,.9f},{{440,140},15,.9f},{{466,152},19,.84f},{{230,334},13,.9f},
          {{462,346},14,.9f},{{486,358},18,.86f}},
    }};
    const Color cap=region==1 ? rgb(0xff9a3a) : region==2 ? rgb(0xbdf3e2) : rgb(0xf4f2e0);
    auto peaks=ranges[static_cast<std::size_t>(region)];
    std::sort(peaks.begin(),peaks.end(),[](const Peak& a,const Peak& b) { return a.at.y<b.at.y; });

    const auto tree=[&](int x,int y,float dense) {
        const Vec p{x*2.f,y*2.f};
        const float pick=random(x*3+1,y*5+region);
        if (land.at(x,y)<4 || land.height(x,y+1)<land.height(x,y) || land.height(x,y-1)>land.height(x,y)) return;
        const float wood=fractal(x*.036f,y*.046f,c.seed+31);
        if (wood<dense || !vacant(region,p,11)) return;
        switch (region) {
        case 0: {
            const std::array<Color,3> dark{rgb(0x0c211f),rgb(0x17402f),rgb(0x3a7046)}, warm{rgb(0x18302a),rgb(0x35603b),rgb(0x7c9c50)};
            if (pick<.74f) grow.pine(x,y,6+static_cast<int>(pick*5),dark);
            else grow.bush(x,y,2,warm);
            break;
        }
        case 1:
            if (pick<.62f) grow.snag(x,y,5+static_cast<int>(pick*5),rgb(0x1b0f15));
            else grow.bush(x,y,1,{rgb(0x1d1117),rgb(0x34201f),rgb(0x6b4437)});
            break;
        case 2:
            if (pick<.58f) grow.weed(x,y,5+static_cast<int>(pick*8),x+y,rgb(0x12463f),rgb(0x3fae86));
            else if (pick<.82f) grow.bush(x,y,2,{rgb(0x4a2154),rgb(0x93427e),rgb(0xe486a5)});
            else grow.shards(x,y,6,{rgb(0x24497f),rgb(0x4c9cc4),rgb(0xc4fbee)});
            break;
        default:
            if (pick<.60f) grow.pine(x,y,8,{rgb(0x1f3042),rgb(0x2f5550),rgb(0x5f8f6a)});
            else if (pick<.86f) grow.bush(x,y,2,{rgb(0x39495a),rgb(0x5f7f68),rgb(0xa9bd80)});
            else grow.column(x,y,5+static_cast<int>(pick*3),{rgb(0x7a6c8c),rgb(0xc9bcb4),rgb(0xfffbe8)},pick>.93f);
            break;
        }
    };
    std::size_t next=0;
    const float dense=region==0 ? .50f : region==1 ? .56f : region==2 ? .54f : .57f;
    for (int row=0;row<mapHeight/5;++row) {
        const int base=row*5+3;
        while (next<peaks.size() && peaks[next].at.y*.5f<=base) {
            const auto& p=peaks[next];
            const int foot=static_cast<int>(p.at.y*.5f), middle=static_cast<int>(p.at.x*.5f), half=static_cast<int>(p.h*p.spread*.7f);
            if (std::min({land.at(middle,foot),land.at(middle-half,foot),land.at(middle+half,foot)})>1) grow.peak(static_cast<int>(p.at.x*.5f),static_cast<int>(p.at.y*.5f),p.h,p.spread,static_cast<int>(next)*7+region,cap,
                      region==1 ? (p.h>30 ? .10f : 0.f) : p.h>=15 ? .30f : 0.f);
            ++next;
        }
        for (int column=0;column<mapWidth/6;++column) {
            const int x=column*6+static_cast<int>(random(column,row*3+region)*5)+(row%2)*3;
            tree(x,base+static_cast<int>(random(column*7,row+region)*4),dense);
        }
    }
}

// Lava runs from the great peak down to the sluice.
void paintLava(Sheet& sheet, const Country& c) {
    const auto run=[&](std::vector<Vec> path, float broad) {
        for (std::size_t i=0;i+1<path.size();++i) {
            const Vec d=path[i+1]-path[i];
            const int steps=static_cast<int>(length(d))+1;
            for (int s=0;s<steps;++s) {
                const Vec p=(path[i]+d*(static_cast<float>(s)/steps))*.5f;
                const float sway=1.8f*std::sin(p.y*.42f)+1.2f*std::sin(p.x*.3f), half=broad*(.7f+.5f*noise(p.x*.2f,p.y*.2f,5));
                for (int k=static_cast<int>(-half-1);k<=static_cast<int>(half+1);++k) {
                    const float edge=std::abs(k)/(half+.5f);
                    const int x=static_cast<int>(p.x+(std::abs(d.y)>std::abs(d.x) ? k+sway : 0));
                    const int y=static_cast<int>(p.y+(std::abs(d.y)>std::abs(d.x) ? 0 : k+sway));
                    if (edge>1.f) sheet.tint(x,y,c.shade,.5f);
                    else sheet.put(x,y,c.water.pick(edge<.45f ? .86f : .62f,x,y,.8f));
                }
            }
        }
    };
    run({{490,138},{482,176},{474,206}},1.f);
    run({{497,138},{512,180},{520,214}},.8f);
    for (int j=-1;j<2;++j) for (int i=-3;i<4;++i) sheet.put(247+i,67+j,c.water.pick(j<0 ? .95f : .80f,i,j));
}

void paintCompass(Sheet& sheet, int region, Vec at) {
    const Country& c=country(region);
    const Color light=blend(c.surf,cream,.5f), dark=blend(c.shade,c.surf,.28f);
    const int cx=static_cast<int>(at.x*.5f), cy=static_cast<int>(at.y*.5f);
    const auto spike=[&](int dx,int dy,int reach) {
        for (int i=1;i<=reach;++i) {
            const int half=std::max(0,(reach-i)*2/reach);
            for (int k=-half;k<=half;++k) {
                const int x=cx+dx*i+(dx==0 ? k : dy==0 ? 0 : (k>0 ? dx : 0)), y=cy+dy*i+(dy==0 ? k : dx==0 ? 0 : (k<0 ? dy : 0));
                sheet.put(x,y,(dy==0 ? k*dx : -k*dy)>0 ? dark : light);
            }
        }
    };
    for (int a=0;a<72;++a) {
        const float turn=a*2*pi/72;
        if (a%3!=2) sheet.tint(static_cast<int>(std::round(cx+std::cos(turn)*11)),static_cast<int>(std::round(cy+std::sin(turn)*11)),light,.55f);
    }
    for (int d : {-1,1}) for (int e : {-1,1}) spike(d,e,6);
    spike(0,-1,15); spike(0,1,13); spike(-1,0,13); spike(1,0,13);
    sheet.put(cx,cy,light);
}

} // namespace

std::vector<Color> paintMap(int region) {
    const Survey land=survey(region);
    Sheet sheet;
    paintGround(sheet,land,region);
    paintGrid(sheet,land,region);
    paintGrowth(sheet,land,region);
    if (region==1) paintLava(sheet,country(region));
    constexpr std::array<Vec,regionCount> compass{{{500,340},{600,430},{560,438},{560,450}}};
    paintCompass(sheet,region,compass[static_cast<std::size_t>(region)]);
    // The sheet darkens toward its edges, where the writing goes.
    for (int y=0;y<mapHeight;++y) for (int x=0;x<mapWidth;++x) {
        const float side=std::min({x+6.f,mapWidth-x+0.f,y+0.f,mapHeight-y+0.f});
        const float dim=std::clamp(1-side/26,0.f,1.f);
        const float stepped=std::floor(dim*4+threshold(x,y)*.9f)/4;
        if (stepped>0) sheet.tint(x,y,country(region).shade,stepped*.42f);
    }
    return std::move(sheet.pixels);
}

} // namespace tideward::drawing
