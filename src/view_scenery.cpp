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

SDL_Texture* chartBackdrop(SDL_Renderer* r, int region) {
    constexpr int w=width/2, h=height/2;
    std::vector<Color> pixels(w*h);
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) pixels[static_cast<std::size_t>(y*w+x)]=chartPixel(x,y,region);
    auto* texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,w,h);
    if (texture && SDL_UpdateTexture(texture,nullptr,pixels.data(),w*static_cast<int>(sizeof(Color)))<0) {
        SDL_DestroyTexture(texture);
        return nullptr;
    }
    return texture;
}

// Light from a small source, in flat steps like the rest of the art.
static void flare(const Canvas& cv, Vec p, float reach, Color tint, float strength, int steps=4) {
    for (int i=steps;i>0;--i) {
        const float r=reach*i/steps;
        cv.disk(p,r,r,alpha(tint,static_cast<Uint8>(std::clamp(strength*(26+8*(steps-i)),0.f,255.f))));
    }
}

static float wrap(float value, float range) { return value-range*std::floor(value/range); }

static void smoke(const Canvas& cv, Vec root, float time, int seed, Color tint, Color light) {
    for (int i=0;i<9;++i) {
        const float life=wrap(time*.085f+i/9.f+random(seed,2),1);
        const Vec p=root+Vec{life*life*58+6*std::sin(time*.6f+i*2+seed),-life*92};
        const float r=4+life*15;
        cv.disk(p,r,r*.8f,alpha(tint,static_cast<Uint8>(120*(1-life)*std::min(1.f,life*8))));
        cv.disk(p+Vec{-r*.3f,r*.2f},r*.55f,r*.42f,alpha(light,static_cast<Uint8>(70*(1-life)*(1-life))));
    }
}

void sceneLife(const Canvas& cv, int theme, float time) {
    const float flicker=cv.reduceFlashes ? 1.f : .88f+.08f*std::sin(time*8.3f)+.06f*std::sin(time*19.7f);
    const Color fire{255,150,58,255};
    switch (theme) {
    case 0:
        flare(cv,{95,141},38*flicker,amber,.9f);
        flare(cv,{624,173},28*flicker,amber,.8f);
        for (int i=0;i<3;++i) {
            // Lamplight breaks up on the water beneath each lantern.
            const float y=214+i*7.f, sway=4*std::sin(time*2.1f+i*1.9f);
            cv.rect(616+sway,y,13-i*2.f,2,alpha(amber,static_cast<Uint8>(150-i*34)));
        }
        break;
    case 2:
        for (int i=0;i<3;++i) {
            const float x=480+i*26.f, drift=.5f+.5f*std::sin(time*.5f+i*1.8f);
            const Vec a{x-9,120}, b{x+9,120};
            cv.facet(a,b,{x-76,250},alpha({214,255,204,255},static_cast<Uint8>(26+20*drift)),alpha({214,255,204,255},static_cast<Uint8>(18+16*drift)),alpha(teal,0));
        }
        break;
    case 3:
        // Water never stops coming over the two open sluices.
        for (float gate : {208.f,340.f}) {
            for (int i=0;i<16;++i) {
                const float x=gate-23+i*3.f;
                const float y=178+wrap(time*(82+30*random(i,71))+random(i,72)*70,64);
                cv.rect(x,y,2,6+random(i,73)*8,alpha(cream,static_cast<Uint8>(60+80*random(i,74))));
            }
            for (int i=0;i<9;++i) {
                const float phase=wrap(time*1.3f+random(i,81),1);
                cv.disk({gate-24+i*6.f,240-phase*9},3+phase*5,2+phase*3,alpha(cream,static_cast<Uint8>(74*(1-phase))));
            }
        }
        break;
    case 5:
        for (const auto& kiln : {Vec{164,231},Vec{428,231},Vec{744,231}}) {
            flare(cv,kiln,(kiln.x>700 ? 52 : 42)*flicker,fire,.85f);
            for (int i=0;i<5;++i) {
                const float life=wrap(time*(.8f+.3f*random(i,91))+random(i,static_cast<int>(kiln.x)),1);
                const Vec p=kiln+Vec{(random(i,93)-.5f)*22,10-life*34};
                cv.rect(p.x,p.y,2,2+4*(1-life),alpha(life<.4f ? fireCore : fireGold,static_cast<Uint8>(230*(1-life))));
            }
        }
        flare(cv,{472,67},34*flicker,{255,110,50,255},.7f);
        for (const auto& stack : {Vec{24,54},Vec{300,82},Vec{564,70},Vec{940,46}})
            smoke(cv,stack,time,static_cast<int>(stack.x),{34,16,24,255},{196,70,42,255});
        smoke(cv,{472,62},time*.7f,5,{52,20,26,255},{230,96,44,255});
        break;
    case 6:
        flare(cv,{314,218},92*flicker,fire,.62f,5);
        for (int i=0;i<14;++i) {
            const float life=wrap(time*(.45f+.4f*random(i,101))+random(i,102),1);
            const Vec p{314+(random(i,103)-.5f)*(58+40*life)+6*std::sin(time*3+i),236-life*(66+60*random(i,104))};
            cv.rect(p.x,p.y,2,2+(i%3==0 ? 2 : 0),alpha(life<.5f ? fireCore : fireGold,static_cast<Uint8>(240*(1-life))));
        }
        flare(cv,{588,240},30*flicker,fireGold,1.f);
        for (int i=0;i<10;++i) {
            const float life=wrap(time*1.7f+random(i,111),1), way=random(i,112)-.5f;
            cv.rect(588+way*58*life,238-40*life*(1-life)*4*random(i,113),2,2,alpha(fireCore,static_cast<Uint8>(255*(1-life))));
        }
        break;
    case 7:
        for (int i=0;i<3;++i) {
            // Small shoals turn together through the shafts.
            const float way=i%2==0 ? 1.f : -1.f, x=wrap(random(i,121)*1100+way*time*(16+7*i),1100)-70;
            for (int j=0;j<7;++j) {
                const Vec p{x+(random(j,i+122)-.5f)*52,82+i*34+(random(j,i+123)-.5f)*26+5*std::sin(time*1.4f+j)};
                cv.rect(p.x,p.y,4,2,alpha({150,226,220,255},150));
                cv.rect(p.x-way*2,p.y-(std::sin(time*9+j)>0 ? 2 : 0),2,2,alpha({110,190,200,255},130));
            }
        }
        break;
    case 8:
        for (const auto& c : {Vec{144,214},Vec{356,226},Vec{636,206},Vec{816,222},Vec{924,214}}) {
            const bool violet=c.x>300 && c.x<400;
            const float pulse=.7f+.3f*std::sin(time*1.4f+c.x);
            flare(cv,c,56*pulse,violet || c.x>800 ? Color{198,110,255,255} : Color{88,228,236,255},.62f);
        }
        for (int i=0;i<4;++i) {
            // Jellyfish drift between the columns.
            const float x=110+i*236.f+30*std::sin(time*.21f+i*2), y=104+i%2*34.f+12*std::sin(time*.43f+i);
            const float squeeze=std::sin(time*1.9f+i*1.3f);
            const Color skin=i%2==0 ? Color{230,150,255,255} : Color{150,240,250,255};
            flare(cv,{x,y},22,skin,.5f,3);
            cv.disk({x,y},9+squeeze*1.6f,6-squeeze,alpha(skin,150));
            cv.rect(x-5,y-3,4,2,alpha(cream,190));
            for (int arm=-2;arm<=2;++arm) {
                const Vec root{x+arm*3.f,y+5};
                cv.line(root,root+Vec{2*std::sin(time*2+arm+i),9},alpha(skin,120));
                cv.line(root+Vec{2*std::sin(time*2+arm+i),9},root+Vec{3*std::sin(time*2+arm+i+1),19},alpha(skin,70));
            }
        }
        break;
    case 9:
        // Sunlight wheels slowly behind the eclipse.
        for (int i=0;i<7;++i) {
            const float a=time*.03f+i*2*pi/7;
            const Vec c{480,132}, d{std::cos(a),std::sin(a)}, n{-d.y,d.x};
            cv.facet(c+d*40,c+d*150+n*16,c+d*150-n*16,alpha({255,244,214,255},56),alpha(cream,0),alpha(cream,0));
        }
        break;
    case 10:
        flare(cv,{692,196},44*flicker,gazeJade,.7f);
        break;
    default: break;
    }
}

// Everything that falls, drifts or glows in the air of a place.
void weather(const Canvas& cv, const Battle& battle, bool subdued) {
    const int theme=sites[battle.node].theme;
    const float t=battle.time, share=subdued ? .4f : 1.f;
    const auto count=[&](int full) { return static_cast<int>(full*share); };
    const auto fade=[&](float strength) { return static_cast<Uint8>(strength*(subdued ? .6f : 1.f)); };
    const auto drift=[&](int i, float speed, float spread, float rise) {
        // A mote's whole path is a function of time, so replays and pauses agree.
        const float life=wrap(t*(.05f+.05f*random(i,601))*rise+random(i,602),1);
        return Vec{wrap(random(i,603)*1000+t*speed*(.5f+random(i,604))+spread*std::sin(t*.8f+i),1000)-20,life};
    };
    switch (theme) {
    case 0:
    case 2:
    case 3: {
        const bool storm=theme==3;
        const float slant=storm ? 5.f : 2.6f;
        for (int i=0;i<count(storm ? 120 : theme==0 ? 80 : 34);++i) {
            const float depth=.45f+.55f*random(i,512);
            const float fall=wrap(random(i,514)*600+t*depth*(storm ? 760 : 560),600)-30;
            const float x=wrap(random(i,513)*1100-fall*slant*.1f+t*12,1100)-60;
            const Vec p{x,fall};
            cv.line(p,p+Vec{-slant,storm ? 22.f : 16.f}*depth,alpha(frostAccent,fade((storm ? 118 : 96)*depth)));
        }
        for (int i=0;i<count(storm ? 40 : theme==0 ? 28 : 12);++i) {
            const float cycle=t*(1.5f+random(i,521))+random(i,522), life=wrap(cycle,1);
            const int turn=static_cast<int>(std::floor(cycle));
            const Vec p{random(i,turn+523)*width,246+random(i,turn+524)*270};
            if (life<.5f) cv.ring(p,2+10*life,1+4*life,2,alpha(frostAccent,fade(120*(1-2*life))));
            if (life<.22f) cv.rect(p.x,p.y-6-20*life,2,2,alpha(cream,fade(150)));
        }
        break;
    }
    case 1:
    case 9:
        for (int i=0;i<count(theme==1 ? 52 : 40);++i) {
            const Vec m=drift(i,theme==1 ? 30.f : 22.f,14,1.5f);
            const Vec p{m.x+m.y*60,-10+m.y*560};
            const bool edge=std::sin(t*3.2f+i*1.7f)>0;
            const Color tint=theme==1 ? (i%4==0 ? Color{255,190,170,255} : Color{246,226,232,255}) : (i%3==0 ? Color{255,214,130,255} : Color{255,250,238,255});
            cv.rect(p.x,p.y,edge ? 4.f : 2.f,2,alpha(tint,fade(110+110*random(i,611))));
        }
        break;
    case 5:
    case 6:
        for (int i=0;i<count(theme==5 ? 64 : 34);++i) {
            const Vec m=drift(i,20,18,2.1f);
            const Vec p{m.x+26*std::sin(m.y*7+i),550-m.y*580};
            const float heat=1-m.y;
            const Color tint=heat>.55f ? fireCore : heat>.25f ? fireGold : fireRed;
            const float twinkle=.55f+.45f*std::sin(t*9+i*2.3f);
            cv.rect(p.x,p.y,2,i%5==0 ? 4.f : 2.f,alpha(tint,fade(220*twinkle*std::min(1.f,heat*2.2f))));
        }
        if (theme==5) for (int i=0;i<count(26);++i) {
            const Vec m=drift(i+90,-14,20,1.1f);
            cv.rect(m.x,-10+m.y*560,2,2,alpha({150,120,120,255},fade(110)));
        }
        break;
    case 7:
    case 8:
        for (int i=0;i<count(46);++i) {
            const Vec m=drift(i,9,22,.6f);
            const float pulse=.5f+.5f*std::sin(t*1.7f+i*2.1f);
            const Color tint=theme==7 ? Color{160,240,226,255} : i%3==0 ? Color{222,150,255,255} : Color{130,236,244,255};
            cv.rect(m.x,540-m.y*560,2,2,alpha(tint,fade(50+130*pulse)));
        }
        for (int i=0;i<count(16);++i) {
            const Vec m=drift(i+60,4,8,3.2f);
            const float r=2+3*random(i,468);
            const Vec p{random(i/4,467)*900+30+m.x*.03f+7*std::sin(m.y*14+i),520-m.y*470};
            cv.ring(p,r+1,r+1,2,alpha({190,250,240,255},fade(120*std::sin(pi*m.y))));
        }
        break;
    default:
        for (int i=0;i<count(38);++i) {
            const Vec m=drift(i,8,30,.8f);
            const float blink=std::max(0.f,std::sin(t*1.9f+i*2.6f));
            const Vec p{m.x,520-m.y*400+9*std::sin(t+i)};
            if (blink<.1f) continue;
            cv.rect(p.x-2,p.y-2,6,6,alpha(gazeJade,fade(46*blink)));
            cv.rect(p.x,p.y,2,2,alpha({236,255,170,255},fade(230*blink)));
        }
        break;
    }
}

float lightning(const Battle& battle, bool reduced) {
    const int theme=sites[battle.node].theme;
    if (reduced || (theme!=3 && !battle.drakeIntercepted)) return 0;
    const float age=wrap(battle.time+theme*.72f,8.5f)-2.5f;
    if (age<0 || age>=.9f) return 0;
    // A first stroke, a gap, then the longer one.
    const float first=age<.09f ? 1-age/.09f*.7f : 0, second=age>.15f ? 1-ease((age-.15f)/.6f) : 0;
    return std::max(first*.7f,second);
}

void lightningBolt(const Canvas& cv, const Battle& battle, float flash) {
    if (flash<=.05f) return;
    const int theme=sites[battle.node].theme;
    const int strike=static_cast<int>((battle.time+theme*.72f)/8.5f)+battle.node;
    const auto glow=[&](float a) { return static_cast<Uint8>(a*flash); };
    cv.rect(0,0,width,236,alpha({170,196,255,255},glow(62)));
    const auto bolt=[&](Vec from,int seed,int steps,float spread,float weight) {
        Vec last=from;
        for (int i=1;i<=steps;++i) {
            const Vec next=last+Vec{(random(i,seed)-.5f)*spread,15+random(i,seed+1)*9};
            cv.segment(last,next,weight+6,alpha(frostAccent,glow(70)));
            cv.segment(last,next,weight,alpha({246,250,255,255},glow(255)));
            last=next;
        }
    };
    const Vec top{130+680*random(strike,531),-6};
    bolt(top,strike*7+3,10,46,3.4f);
    bolt(top+Vec{8,84},strike*7+11,5,62,2);
}

// Low banks of fog, stacked in flat steps, roll across the arena.
void fog(const Canvas& cv, float time) {
    for (int i=0;i<8;++i) {
        const float x=wrap(i*171.f+time*(13+i*1.3f),1360)-200, y=250+i*27.f;
        for (int step=0;step<3;++step) {
            const float w=170-step*42.f, h=17-step*4.5f;
            cv.disk({x+step*9.f,y},w,h,alpha({186,220,214,255},static_cast<Uint8>(20+step*6)));
            cv.disk({x+118,y+9},w*.7f,h*.8f,alpha({186,220,214,255},static_cast<Uint8>(16+step*5)));
        }
    }
}

} // namespace tideward::drawing
