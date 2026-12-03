#include "view_draw.hpp"

namespace tideward::drawing {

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
    const Color grading=forge ? Color{115,66,50,255} : deep ? Color{44,87,104,255}
        : ivory ? Color{104,112,77,255} : Color{53,72,76,255};
    if (!title) color=blend(color,grading,.07f);
    const float horizontal=(x-width*.51f)/(width*.62f), vertical=(y-height*.55f)/(height*.9f);
    const float vignette=horizontal*horizontal+vertical*vertical;
    return blend(color, ink, vignette*vignette*.27f+grain*.045f);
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
        for (int i=9;i>0;--i) cv.disk(v(0,4),(22+i*12.f)*scale,(4+i*3.f)*scale,alpha(amber,4));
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

void weather(const Canvas& cv, const Battle& battle, bool subdued) {
    const auto& site=sites[battle.node];
    const int region=site.region;
    const bool rain=region==0, ash=region==1, deep=region==2;
    const Color light=rain ? frostAccent : ash ? fireGold : deep ? currentBlue : cream;
    const float t=battle.time, wind=.5f+.5f*std::sin(t*.43f+site.theme);
    cv.glow({310+230*std::sin(t*.12f+site.theme),175},760,380,
            alpha(light,static_cast<Uint8>(23+15*wind)));
    const int count=subdued ? 18 : 50;
    for (int i=0;i<count;++i) {
        const float depth=.35f+.65f*random(i,512);
        const float travel=t*depth*(rain ? 257 : ash ? 35 : deep ? 21 : 47);
        const float x=std::fmod(random(i,513)*1000+t*depth*41+12*wind,1000.f)-20;
        const float fall=std::fmod(random(i,514)*379+travel,379.f);
        const Vec p{x+4*std::sin(t+i),deep ? 465-fall : 86+fall};
        const auto color=alpha(light,static_cast<Uint8>((rain ? 99 : 134)*depth*(subdued ? .5f : 1.f)));
        if (rain) cv.line(p,p+Vec{3+wind*3,11}*depth,color);
        else if (deep) cv.line(p,p+Vec{-8*depth,2},color);
        else cv.diamond(p,(ash ? 2.2f : 2.7f)*depth,color);
    }
    if (cv.reduceFlashes || (!rain && !battle.drakeIntercepted)) return;
    // One slow sheet of light and a distant fork above the fighting floor.
    const float cycle=t+site.theme*.72f;
    const float age=std::fmod(cycle,11.f)-2.5f;
    if (age<0 || age>=1) return;
    const float flash=ease(age/.15f)*(1-ease((age-.15f)/.85f));
    cv.rect(0,0,width,height,alpha(frostAccent,static_cast<Uint8>(flash*(subdued ? 14 : 35))));
    const int strike=static_cast<int>(cycle/11)+battle.node;
    const float x=135+670*random(strike,521);
    Vec last{x,83};
    for (int i=1;i<=6;++i) {
        const Vec point{x+i*3+26*(random(i,strike)-.5f),83.f+i*16};
        cv.segment(last,point,4,alpha(frostAccent,static_cast<Uint8>(52*flash)));
        cv.segment(last,point,1.4f,alpha(cream,static_cast<Uint8>(205*flash)));
        if (i==3) {
            const Vec fork=last+Vec{-18,9};
            cv.line(last,fork,alpha(cream,static_cast<Uint8>(140*flash)));
            cv.line(fork,fork+Vec{-8,16},alpha(cream,static_cast<Uint8>(105*flash)));
        }
        last=point;
    }
}

void atmosphere(const Canvas& cv, float time, int theme) {
    const bool embers=theme==5 || theme==6;
    const bool spray=theme==7 || theme==8;
    const bool ivory=theme>=9;
    const Color tint=embers ? amber : spray ? teal : ivory ? cream : muted;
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
        const float fall=std::fmod(random(i,439)*231+time*((embers || spray) ? 18+18*u : 3+u*5),231.f);
        const float y=ivory ? 108+fall : 339-fall;
        if (embers || spray) cv.diamond({x,y},1+u*1.4f,alpha(tint,static_cast<Uint8>(40+u*60)));
        else if (ivory) cv.rect(x,y,1+u,1+u,alpha(tint,static_cast<Uint8>(32+u*45)));
        else cv.line({x,y},{x+2+u*15,y},alpha(tint,static_cast<Uint8>(17+u*31)));
    }
    if (spray) {
        for (int i=0;i<13;++i) {
            const float p=std::fmod(random(i,465)+time*(.21f+random(i,466)*.13f),1.f);
            const Vec bubble{106+748*random(i,467)+5*std::sin(p*3*pi),310-120*p};
            const float radius=1.3f+2.6f*random(i,468);
            cv.disk(bubble,radius,radius,alpha(teal,static_cast<Uint8>(105*std::sin(pi*p))),false);
        }
        for (int i=0;i<18;++i) {
            const float x=58+848*random(i,471), y=263+170*random(i,472);
            const float breath=.5f+.5f*std::sin(time*2.7f+i*1.4f);
            const Vec a{x,y}, b{x+6+24*breath,y+3}, c{x-8*breath,y+7};
            const Color rim=alpha(currentBlue,static_cast<Uint8>(41*breath));
            cv.line(a,b,rim);
            cv.line(b,c,rim);
        }
    }
}

} // namespace tideward::drawing
