#include "view_paint.hpp"

// A small building or ruin for every site on the chart. Each is drawn as rows of letters, one art
// pixel per letter, and takes its colors from the region it stands in.
namespace tideward::drawing {

namespace {

// #  outline       1-4  stone, dark to light     5-7  roof, dark to light
// b B  wood        s S  cloth                    w    a window or lamp
// g G  its own glow, dim and bright              - ~  water, dim and bright
using Sprite=std::vector<std::string_view>;

const Sprite watchHouse{
    ".....#..............",
    "....#7#.............",
    "...#766#............",
    "...#####............",
    "...#www#....##......",
    "...#www#...#77#.....",
    "...#####..#7666#....",
    "...#432#.#766665#...",
    "...#432##76666655#..",
    "...#432#7666666555#.",
    "...#432############.",
    "...#432#443333ww2#..",
    "...#4b2#43bb33ww2#..",
    "...#4b2#43bb33222#..",
    "..################..",
    ".#1222211112222111#.",
};

const Sprite pier{
    "..........#.........",
    "...#.....#S#........",
    "..#w#....#SS#.......",
    "..#w#....#SSs#......",
    "..###....#SSss#.....",
    "...#.....#SSsss#....",
    "...#.....#sssss##...",
    "...#.....#......#...",
    "#########bbbbbbbb##.",
    "#BBBBBBB##BBBBBBb#~.",
    "#bBbBbBbb#bbbbbb#~~~",
    "##########~####~~~..",
    ".#b#..#b#~~~~~~~....",
    ".#b#..#b#..~~-......",
    "~~~~~~~~~~~.........",
};

const Sprite orchard{
    "....####............",
    "..##7777##..###.....",
    ".#77766776##777#....",
    ".#77666666#76667#...",
    "#776666655766665##..",
    "#7666565557666555#..",
    ".#666555555665555#..",
    ".#5565#B55555#55#...",
    "..###b#B##b#B###....",
    ".....#bB##bB#.......",
    "......#B#.#B#.......",
    ".....##B#.#B##......",
    "...#1#bB#1#bB#1#....",
    "....###########.....",
};

const Sprite bell{
    "......######........",
    "....##444433##......",
    "...#4443333322#.....",
    "..#444##bb##322#....",
    "..#44#..bb..#32#....",
    "..#43#.#GG#.#32#....",
    "..#43#.#Gg#.#32#....",
    "..#43##GGgg##32#....",
    "..#43##GGgg##32#....",
    "..#43#GGGggg#32#....",
    "..#43#######.32#....",
    "..#43#..#w#.#32#....",
    ".#4433#.....#322#...",
    ".################...",
    "#112233211122311#...",
    ".~~~~~~~~~~~~~~~~...",
    "...--~~~~~~~--......",
};

const Sprite vault{
    "..##...........##...",
    ".#44#.........#32#..",
    ".#443#.......#332#..",
    ".#44333#####33322#..",
    "..#443333333332##...",
    "...#443######32#....",
    "...#43#.GG.#32#.....",
    "...#43#GGGG#32#.....",
    "...#43GGwwGG32#.....",
    "...#43GGwwGg32#.....",
    "...#43#GGgg#32#.....",
    "...#43#.gg.#32#.....",
    "..#4433#..#3322#....",
    "..######..######....",
    ".#22112######1122#..",
};

const Sprite wreck{
    "......#.............",
    ".....#b#.....#......",
    "..##.#b#.S..#b#.....",
    "..#Ss#b#SSs.#b#S....",
    "...#ss#bSSss#b#Ss...",
    "...#.s#bSsss#bSSs#..",
    ".....#b#Sss.#bSss...",
    ".....#b#.s..#b#s....",
    "##...#b#....#b#...##",
    "#B##.#b#....#b##.#B#",
    ".#BB##b######b#B##b#",
    ".#BBBBBBBBBBBBBBBb#.",
    "..#bBBwBBwBBwBBbb#..",
    "...#bbbbb##bbbbb#...",
    "~~~~#####~~#####~~~~",
    "..~~~~~-~~~~~~--~~..",
};

const Sprite church{
    ".....#..............",
    "....###.............",
    ".....#..............",
    "....#7#.............",
    "...#766#............",
    "...#766#............",
    "..#76655#...........",
    "..#######...##......",
    "..#43332#.##77##....",
    "..#4ww32##766665##..",
    "..#4ww32#76666665##.",
    "..#43332#666666555#.",
    "..#4ww32###########.",
    "..#4ww32#4ww3ww3ww#.",
    "..#43332#4ww3ww3ww#.",
    "..#4bb32#4333333322.",
    ".##################.",
    "#112221112222111122#",
};

const Sprite store{
    "......########......",
    "....##77777777##....",
    "..##777666666655##..",
    ".#7766666666665555#.",
    "####################",
    ".#4433333333333322#.",
    ".#43###########32#..",
    ".#43#BbBbBbBbB#32#..",
    ".#43#BbBbBbBbB#####.",
    ".#43#BbBbBbBbB#BBb#.",
    ".#43#BbBbBbBbB#bbb#.",
    ".#43#BbBbBbBbB#BBb#.",
    "####################",
    ".#1122211112222111#.",
};

const Sprite gate{
    "#.#.#..........#.#.#",
    "#4#4#..........#3#2#",
    "#4442###########332#",
    "#4433444444333333322",
    "#4332##########4332#",
    ".#43#b#b##b#b##432#.",
    ".#4w#.b..b..b.#4w2#.",
    ".#4w##b##b##b##4w2#.",
    ".#43#.b..b..b.#432#.",
    ".#43##b##b##b##432#.",
    ".#43#.b..b..b.#432#.",
    ".#43#~~~~~~~~~#432#.",
    "#4433#~~-~~-~#44322#",
    "######~~~~~~~#######",
    "......~~~-~~~.......",
};

const Sprite lighthouse{
    ".........#..........",
    "........#7#.........",
    ".......#766#........",
    "......#######.......",
    "......#wwwww#.......",
    "......#wwwww#.......",
    ".....#########......",
    "......#44332#.......",
    "......#44332#.......",
    "......#76655#.......",
    "......#76655#.......",
    ".....#4443322#......",
    ".....#4443322#......",
    ".....#7766555#......",
    "....#77666555#......",
    "....#444bb3222#.....",
    "....#444bb3222#.....",
    "..################..",
    ".#1122222111222211#.",
    "~~~~~~-~~~~~~~-~~~..",
};

const Sprite kiln{
    ".....##.............",
    "....#gg#....##......",
    "....####...#gg#.....",
    "....#65#...####.....",
    "...#7665#..#65#.....",
    "...#7665#..#65#.....",
    "..#766655##7665#....",
    "..#766655##7665#....",
    ".#7666655#766655#...",
    ".#76666555#66655#...",
    "#766GGG555#6GG555#..",
    "#76GGGGG55#GGGG55#..",
    "#76GwwwG55#GwwG55#..",
    "#76GwwwG55#GwwG55#..",
    "##################..",
    ".#111222111122111#..",
};

const Sprite foundry{
    "..##......##........",
    ".#65#....#65#.......",
    ".#65#....#65#..##...",
    ".#65#....#65#.#65#..",
    ".#65#....#65#.#65#..",
    ".#65######65###65#..",
    "##7777777777777775#.",
    "#777666666666666555#",
    "####################",
    "#43wwG#43wwG#43wwG2#",
    "#43wwG#43wwG#43wwG2#",
    "#43wwG#43wwG#43wwG2#",
    "#4333322333332233322",
    "####################",
    ".#1111222211112222#.",
};

const Sprite hall{
    ".........##.........",
    ".......##43##.......",
    ".....##444332##.....",
    "...##4444G33322##...",
    ".##44444GwG333222##.",
    "####################",
    "#444443333333332222#",
    "####################",
    ".#43#.#43#.#43#.#32#",
    ".#43#.#43#g#43#.#32#",
    ".#43#g#43#G#43#g#32#",
    ".#43#g#43#G#43#g#32#",
    ".#43#g#43#G#43#g#32#",
    "####################",
    "#444443333333332222#",
    "####################",
};

const Sprite bridge{
    ".#................#.",
    "#w#..............#w#",
    "###..............###",
    ".#######....#######.",
    "#444444#####3333332#",
    "#4444333333333332222",
    "####################",
    "#443##.##44##.##332#",
    "#43#....#43#....#32#",
    "#43#....#43#....#32#",
    "#43#.gg.#43#.gg.#32#",
    "####GGGG####GGGG####",
    ".GGGwwGGGwwGGGwwGGG.",
    "...GGGGwwGGGGGGGG...",
};

const Sprite fortress{
    ".........#..........",
    "....#...#4#...#.....",
    "...#4#..#4#..#3#....",
    "...#4#.#443#.#3#....",
    "..#443##432##332#...",
    "..#4333#432#3332#...",
    ".#4433334433333222..",
    ".#4w3344GG33222w2#..",
    ".#4w334GGGG3222w2#..",
    ".#433344GG3322222#..",
    ".#4333444433222222#.",
    "#44w33##ww##3222w22#",
    "#44w33#wwww#3222w22#",
    "#44333#wwww#3222222#",
    "####################",
    ".#1112221111222211#.",
};

const Sprite steps{
    ".........##.........",
    ".......##43##.......",
    "......#444332#......",
    "......########......",
    "......#4#GG#2#......",
    "......#4#Gg#2#......",
    ".....##4#Gg#2##.....",
    "....#4443333322#....",
    "...##############...",
    "...#444433333222#...",
    "..################..",
    "..#44444333333222#..",
    ".##################.",
    ".#4444433333332222#.",
    "####################",
};

const Sprite court{
    ".###................",
    "#443#......###......",
    ".#43#.....#443#.....",
    ".#43#......#43#..##.",
    ".#43#......#43#.#43#",
    ".#43#..GG..#43#.#32#",
    ".#43#.GGGG.#43#.#32#",
    ".#43#.GwwG.#43#.#32#",
    ".#43#.GGgg.#43#.#32#",
    ".#43#..gg..#43#.#32#",
    "#4433#.gg.#4433##32#",
    "####################",
    "#444443333333322222#",
    "####################",
    ".#1122211112221111#.",
};

const Sprite tideheart{
    ".........#..........",
    "........#G#.........",
    "...#...#GGg#...#....",
    "..#G#..#GGg#..#G#...",
    "..#Gg#.#GGg#.#Gg#...",
    "..#Gg##GwGgg##Gg#...",
    "...#Gg#GwGgg#Gg#....",
    "...#GggGwGggGgg#....",
    "....#GgGwwGgGg#.....",
    "....#GGGwwGggg#.....",
    ".....#GGGwGgg#......",
    "...###GGGGggg###....",
    "..#44##GGggg##32#...",
    ".#44332##g###3222#..",
    ".#################..",
    "..--~~~~~~~~~~--....",
};

const Sprite ossuary{
    "......#######.......",
    "....##4444433##.....",
    "...#44444433332#....",
    "...#44444333332#....",
    "...#4##444##332#....",
    "...#4#w#4#w#332#....",
    "...#4##4#4##322#....",
    "....#4443443322#....",
    ".....#44443322#.....",
    ".....#4#4#3#2#......",
    ".....#########......",
    ".##....#43#....##...",
    "#44##44433332##32#..",
    "####################",
    ".#11222111122211#...",
};

const Sprite mirror{
    "......######........",
    "....##4GGGG3##......",
    "...#4GGGGGGGG3#.....",
    "..#4GGwwGGGGGg3#....",
    "..#4GwwGGGGGgg3#....",
    "..#4GwGGGGGggg2#....",
    "..#4GGGGGGgggg2#....",
    "..#4GGGGGggggg2#....",
    "...#4GGGggggg2#.....",
    "....##3Gggg2##......",
    "......##33##........",
    ".......#43#.........",
    "......#4432#........",
    ".....#444332#.......",
    "...##############...",
    "...#444433333222#...",
    "..################..",
};

const Sprite medusa{
    "..#..............#..",
    ".#G#.....##.....#G#.",
    ".#gG#..##43##..#Gg#.",
    "..#g###444332###g#..",
    "...##4444w33322##...",
    ".##44444wGw333222##.",
    "####################",
    "#444443333333332222#",
    "####################",
    ".#43#G#43#w#43#G#32#",
    ".#43#G#43#w#43#G#32#",
    ".#43#g#43#w#43#g#32#",
    ".#43#g#43#G#43#g#32#",
    "####################",
    "##4444433333333222##",
    "####################",
    "#4444443333333332222",
    "####################",
};

struct Coat {
    std::array<Color,4> stone;
    std::array<Color,3> roof;
    Color wood, plank, cloth, fold, dim, bright, lamp, wave, foam, shade;
};

const Coat& coat(int region) {
    static const std::array<Coat,regionCount> table{{
        {{rgb(0x27384a),rgb(0x4d6272),rgb(0x83988f),rgb(0xd2d3b4)},{rgb(0x552634),rgb(0x92443f),rgb(0xcf7a52)},
         rgb(0x3c2b2b),rgb(0x8a6444),rgb(0xefe3bd),rgb(0xa39c86),rgb(0x2f9b8c),rgb(0x8ff0cc),rgb(0xffcf7a),rgb(0x2c6c80),rgb(0xb8e4d2),rgb(0x0b1826)},
        {{rgb(0x2b1a20),rgb(0x573a38),rgb(0x916650),rgb(0xd8a878)},{rgb(0x37191f),rgb(0x70332d),rgb(0xb3603c)},
         rgb(0x2a171b),rgb(0x6b4132),rgb(0xd8b088),rgb(0x8d6252),rgb(0xd2541d),rgb(0xffa03a),rgb(0xffe08a),rgb(0x72151a),rgb(0xf78c2b),rgb(0x12080e)},
        {{rgb(0x142a4c),rgb(0x2f5880),rgb(0x5f9bae),rgb(0xc2efd8)},{rgb(0x2a2a63),rgb(0x4a549c),rgb(0x86a0dc)},
         rgb(0x1b2f45),rgb(0x46708a),rgb(0xbfe6dc),rgb(0x6d9cae),rgb(0x2a86c8),rgb(0x7ff0ef),rgb(0xd8fff0),rgb(0x27507e),rgb(0x93d3cf),rgb(0x040a1c)},
        {{rgb(0x5c4f78),rgb(0x948799),rgb(0xd2c6b6),rgb(0xfffae6)},{rgb(0x4c3270),rgb(0x7e5a9e),rgb(0xb894cc)},
         rgb(0x4b3b52),rgb(0x8f7672),rgb(0xfff4d8),rgb(0xc0aeb0),rgb(0xc99a5a),rgb(0xffe6a4),rgb(0xfff6cf),rgb(0x38866f),rgb(0xe2f5cf),rgb(0x241c3e)},
    }};
    return table[static_cast<std::size_t>(region)];
}

const Sprite* sprite(int site) {
    switch (site) {
    case 0: return &watchHouse;
    case 1: case 10: case 27: return &pier;
    case 2: return &orchard;
    case 3: case 21: return &bell;
    case 4: case 23: return &vault;
    case 5: return &wreck;
    case 6: case 20: return &church;
    case 7: case 15: case 24: case 33: return &store;
    case 8: case 16: case 19: case 34: return &gate;
    case 9: return &kiln;
    case 11: case 14: return &foundry;
    case 12: case 32: return &hall;
    case 13: return &bridge;
    case 17: case 35: return &fortress;
    case 18: case 28: return &steps;
    case 22: case 31: return &court;
    case 26: return &tideheart;
    case 29: return &ossuary;
    case 30: return &mirror;
    case 36: return &medusa;
    case lanternNode: return &lighthouse;
    default: return nullptr;
    }
}

} // namespace

// Draws the place itself, with its base a little below the point. A place that cannot be reached
// yet stands dark, as if seen through haze.
void landmark(const Canvas& cv, int site, Vec at, bool open, bool lit, float time) {
    constexpr float u=2;
    const int region=sites[static_cast<std::size_t>(site)].region;
    const Coat& c=coat(region);
    const auto tone=[&](Color value) { return open ? value : blend(value,c.shade,.60f); };
    if (site==25) {
        // The Undertow turns in place.
        const float turn=time*(open ? 1.9f : .5f);
        cv.disk(at+Vec{0,6},36,17,tone(rgb(0x0b1c3d)));
        for (int ring=0;ring<4;++ring) {
            const float r=34-ring*8.f;
            for (int i=0;i<26;++i) {
                const float a=i*2*pi/26+turn*(1+ring*.45f)+ring*1.4f;
                if ((i+ring*3)%13>7) continue;
                const Vec p=cv.snap(at+Vec{std::cos(a)*r,6+std::sin(a)*r*.46f+ring*1.5f});
                cv.rect(p.x,p.y,u*(i%3==0 ? 2 : 1),u,tone(ring%2 ? c.bright : c.foam));
            }
        }
        cv.disk(at+Vec{0,11},6,3,tone(rgb(0x02040f)));
        return;
    }
    const auto* rows=sprite(site);
    if (!rows) return;
    const bool jade=site==31 || site==finalNode;
    const Color bright=jade ? gazeJade : c.bright, dim=jade ? rgb(0x4f8f3e) : c.dim;
    const float breath=.5f+.5f*std::sin(time*2.6f+site*1.7f);
    const auto pick=[&](char mark,int x,int y) -> Color {
        switch (mark) {
        case '#': return open ? rgb(0x0e1320) : blend(rgb(0x0e1320),c.shade,.3f);
        case '1': case '2': case '3': case '4': return tone(c.stone[static_cast<std::size_t>(mark-'1')]);
        case '5': case '6': case '7': return tone(c.roof[static_cast<std::size_t>(mark-'5')]);
        case 'b': return tone(c.wood);
        case 'B': return tone(c.plank);
        case 'S': return tone(c.cloth);
        case 's': return tone(c.fold);
        case 'w': return lit ? blend(c.lamp,cream,.25f*breath) : blend(c.stone[0],c.shade,.45f);
        case 'g': return open ? blend(dim,bright,.35f*breath) : tone(dim);
        case 'G': return open ? blend(bright,cream,.30f*breath) : blend(bright,c.shade,.62f);
        case '~': return ((x+y*3+static_cast<int>(time*2.4f))%9)<2 ? tone(c.wave) : tone(c.foam);
        case '-': return tone(c.wave);
        default: return {0,0,0,0};
        }
    };
    const int columns=static_cast<int>(rows->front().size()), tall=static_cast<int>(rows->size());
    const Vec corner=cv.snap(at+Vec{-columns*u*.5f,18-tall*u});
    // A soft shadow to the lower right settles it on the ground.
    for (int i=0;i<3;++i) cv.rect(corner.x+4+i*4,corner.y+tall*u-4+i*2,columns*u-6-i*2.f,u,alpha(c.shade,static_cast<Uint8>(150-i*36)));
    for (int y=0;y<tall;++y) {
        const auto& row=(*rows)[static_cast<std::size_t>(y)];
        for (int x=0;x<columns;) {
            const Color hue=x<static_cast<int>(row.size()) ? pick(row[static_cast<std::size_t>(x)],x,y) : Color{0,0,0,0};
            int end=x+1;
            while (end<static_cast<int>(row.size())) {
                const Color next=pick(row[static_cast<std::size_t>(end)],end,y);
                if (next.r!=hue.r || next.g!=hue.g || next.b!=hue.b || next.a!=hue.a) break;
                ++end;
            }
            if (hue.a) cv.rect(corner.x+x*u,corner.y+y*u,(end-x)*u,u,hue);
            x=end;
        }
    }
    if (!lit) return;
    // Lamps throw a little light around themselves.
    const auto halo=[&](Vec p,float r,Color hue) { cv.glow(at+p,r,r,alpha(hue,static_cast<Uint8>(86+34*breath))); };
    switch (site) {
    case 0: halo({-10,-6},17,c.lamp); break;
    case lanternNode: halo({-1,-12},34,c.lamp); break;
    case 9: halo({-8,8},22,c.bright); break;
    case 4: case 23: halo({-2,4},22,bright); break;
    case 22: case 31: halo({-4,2},22,bright); break;
    case 26: halo({-2,0},34,bright); break;
    case 30: halo({-2,-6},26,bright); break;
    case finalNode: halo({0,4},36,bright); break;
    default: break;
    }
}

} // namespace tideward::drawing
