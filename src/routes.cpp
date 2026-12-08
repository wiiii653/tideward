#include "game.hpp"

#include <algorithm>

namespace tideward {
namespace {
using E=EnemyType;
constexpr E none=E::Raker;
constexpr std::array upgradeRanks{&Expedition::blade,&Expedition::coat,&Expedition::vitalityRank};
}

const std::array<Site, nodeCount+1> sites{{
    {"WATCH HOUSE", "Your lamp and chart survived the flood. Choose a crossing.", "EXPEDITION START", Kind::Harbor, {92, 293}, {none, none}, 0, 0},
    {"SILT QUAY", "A lone raker hunts between the stranded boats.", "+2 SALVAGE", Kind::Skirmish, {224, 179}, {E::Raker, none}, 1, 0},
    {"SALT ORCHARD", "A wisp slips between the branches above the salt line.", "+2 SALVAGE", Kind::Skirmish, {235, 291}, {E::Wisp, none}, 1, 1},
    {"BELL REEF", "A shell-armored sentinel guards the exposed causeway.", "+2 SALVAGE", Kind::Skirmish, {210, 405}, {E::Bulwark, none}, 1, 2},
    {"LANTERN VAULT", "A signal prism burns within the ruined lantern works.", "SIGNAL PRISM / +2 SALVAGE", Kind::Relay, {410, 155}, {E::Bulwark, E::Wisp}, 2, 1},
    {"ORISON WRECK", "Salvagers never made it back from this wreck. Their prism remains.", "SIGNAL PRISM / +2 SALVAGE", Kind::Relay, {437, 264}, {E::Raker, E::Wisp}, 2, 0},
    {"TIDE ABBEY", "The last abbey bells ring below the waterline.", "SIGNAL PRISM / +2 SALVAGE", Kind::Relay, {421, 410}, {E::Bulwark, E::Raker}, 2, 2},
    {"COPPER STORE", "A pair of rakers guard the coast's sealed storehouse.", "+4 SALVAGE / +2 FLARES", Kind::Cache, {571, 413}, {E::Raker, E::Raker}, 2, 1},
    {"THE FLOODGATE", "The Drowned Keeper waits at the foot of the beacon.", "OPEN THE ASHEN REACH", Kind::Boss,
     {626, 223}, {E::Drowned, none}, 1, 3, 0, {}, 0, TerrainHazard::Flood},
    {"KILN ROAD", "A shield charger commits to a long rush. Dodge across its path.", "+2 SALVAGE", Kind::Skirmish,
     {145,166}, {E::Raker,E::Charger}, 2, 5, 1},
    {"ASH JETTY", "Follow the mooring bells through the ash. The jetty takes you inland.", "+2 SALVAGE", Kind::Skirmish,
     {111,287}, {E::Raker,E::Wisp}, 2, 5, 1},
    {"QUENCHWORKS", "A sentinel stands over the drainage gate. The glass road lies beyond.", "+2 SALVAGE", Kind::Skirmish,
     {153,385}, {E::Bulwark,none}, 1, 5, 1},
    {"EMBER ARCHIVE", "An old forge seal lies beneath the charred shelves.", "FORGE SEAL / +2 SALVAGE", Kind::Relay,
     {347,152}, {E::Bulwark,E::Wisp}, 2, 6, 1, {E::Raker,none}, 1},
    {"CINDER SPAN", "The twin bridge guards carry a seal. Watch the floor for falling embers.", "FORGE SEAL / +2 SALVAGE", Kind::Relay,
     {319,271}, {E::Raker,E::Wisp}, 2, 5, 1, {}, 0, TerrainHazard::Cinders},
    {"GLASS FOUNDRY", "A forge seal survives in the casting hall. The heat throws off embers.", "FORGE SEAL / +2 SALVAGE", Kind::Relay,
     {373,367}, {E::Bulwark,E::Raker}, 2, 6, 1, {}, 0, TerrainHazard::Cinders},
    {"COAL BUNKER", "A swift patrol guards the forge workers' supplies.", "+4 SALVAGE / +2 FLARES", Kind::Cache,
     {252,436}, {E::Stalker,E::Raker}, 2, 6, 1, {}, 0, TerrainHazard::None, SiteModifier::Swift},
    {"CRACKED SLUICE", "Two seals unbar the sluice. Hold it against both shifts of the watch.", "OPEN THE REGENT'S FORGE", Kind::Gauntlet,
     {503,259}, {E::Bulwark,none}, 1, 5, 1, {E::Raker,E::Wisp}, 2, TerrainHazard::Cinders},
    {"IRON REGENT", "The forgemaster braces during its swing. Watch for the embers.", "OPEN THE DEEP", Kind::Boss,
     {631,202}, {E::Regent,none}, 1, 6, 1, {}, 0, TerrainHazard::Cinders},
    {"PEARL STEPS", "The steps descend into blue water. A wisp leads the way down.", "+2 SALVAGE", Kind::Skirmish,
     {137,158}, {E::Wisp,E::Raker}, 2, 7, 2},
    {"BLACKWATER LOCKS", "The lock keepers still stand where the river fell silent.", "+2 SALVAGE", Kind::Skirmish,
     {110,276}, {E::Bulwark,E::Raker}, 2, 7, 2},
    {"ROOT CATHEDRAL", "A brine caller raises flood rings from the water beneath the nave.", "+2 SALVAGE", Kind::Skirmish,
     {151,390}, {E::Caller,E::Wisp}, 2, 7, 2, {}, 0, TerrainHazard::None, SiteModifier::Mist},
    {"LAST BELL", "The bell still answers a recovered anchor. Clear both guards to take it.", "TIDE ANCHOR / +2 SALVAGE", Kind::Relay,
     {336,151}, {E::Raker,E::Bulwark}, 2, 7, 2, {E::Wisp,none}, 1},
    {"SUNKEN COURT", "The current lanes drift as they charge, then lock before impact.", "TIDE ANCHOR / +2 SALVAGE", Kind::Relay,
     {334,273}, {E::Bulwark,E::Caller}, 2, 8, 2, {}, 0, TerrainHazard::Current, SiteModifier::DriftingCurrent},
    {"DROWNED WARD", "An anchor hangs from the ward gate. Watch for the current across the floor.", "TIDE ANCHOR / +2 SALVAGE", Kind::Relay,
     {372,370}, {E::Raker,E::Bulwark}, 2, 7, 2, {}, 0, TerrainHazard::Current},
    {"PILGRIM HOLD", "A patrol guards the pilgrims' sunken supplies.", "+4 SALVAGE / +2 FLARES", Kind::Cache,
     {252,435}, {E::Raker,E::Wisp}, 2, 7, 2},
    {"THE UNDERTOW", "Two anchors expose this crossing. More foes follow the first patrol.", "REACH THE TIDEHEART", Kind::Gauntlet,
     {515,267}, {E::Wisp,E::Raker}, 2, 8, 2, {E::Bulwark,E::Raker}, 2, TerrainHazard::Current},
    {"THE TIDEHEART", "Break the source of the flood. Its currents cross as it weakens.", "END THE FLOOD", Kind::Boss,
     {643,186}, {E::Tideheart,none}, 1, 8, 2, {}, 0, TerrainHazard::Current},
    {"MARBLE QUAY", "Armored sentries guard the landing where sailors turned to stone.", "+2 SALVAGE", Kind::Skirmish,
     {138,158}, {E::Bulwark,E::Raker}, 2, 9, 3},
    {"SERPENT TERRACE", "A reef stalker circles the lower stair and retreats after it strikes.", "+2 SALVAGE", Kind::Skirmish,
     {104,276}, {E::Wisp,E::Stalker}, 2, 9, 3},
    {"OSSUARY ROAD", "A patrol waits below the stairs between the empty plinths.", "+2 SALVAGE", Kind::Skirmish,
     {158,389}, {E::Raker,E::Bulwark}, 2, 9, 3},
    {"SUN MIRROR", "A shard catches the light on the upper stair. Clear both guards.", "MIRROR SHARD / +2 SALVAGE", Kind::Relay,
     {338,145}, {E::Charger,E::Wisp}, 2, 9, 3, {E::Stalker,none}, 1},
    {"VENOM GARDEN", "A shard lies among the statues. Keep clear of the marked floor.", "MIRROR SHARD / +2 SALVAGE", Kind::Relay,
     {332,267}, {E::Stalker,E::Caller}, 2, 9, 3, {},0,TerrainHazard::Current},
    {"SHARD GALLERY", "Carry a shard out of the hall before the patrol closes in.", "MIRROR SHARD / +2 SALVAGE", Kind::Relay,
     {366,371}, {E::Raker,E::Bulwark}, 2, 9, 3, {},0,TerrainHazard::Cinders},
    {"VOTIVE STORE", "A patrol guards the offerings left by the city's people.", "+4 SALVAGE / +2 FLARES", Kind::Cache,
     {255,438}, {E::Wisp,E::Raker}, 2, 9, 3},
    {"IVORY GATES", "Fit two shards in the gate. Fight both waves to reach the Warden.", "REACH THE MIRROR WARDEN", Kind::Gauntlet,
     {491,260}, {E::Bulwark,E::Raker}, 2, 9, 3, {E::Wisp,E::Bulwark},2,TerrainHazard::Current},
    {"MIRROR WARDEN", "The last guardian shields Medusa's court. Defeat it to enter.", "OPEN MEDUSA'S COURT", Kind::Boss,
     {578,187}, {E::Regent,none}, 1, 9, 3, {},0,TerrainHazard::Cinders},
    {"MEDUSA'S COURT", "Defeat four bosses and bring all four keys.", "RECOVER THE WARPSTONE", Kind::Boss,
     {646,327}, {E::Medusa,none}, 1, 10, 3, {},0,TerrainHazard::Gaze},
    {"LANTERN", "The coast's last beacon needs the warpstone from Medusa's Court.", "RELIGHT THE BEACON", Kind::Lantern,
     {620,151}, {}, 0, 0},
}};

const std::array<Region, regionCount> regions{{
    {"THE DROWNED COAST", "COAST", "SIGNAL PRISMS", "RECOVER TWO PRISMS TO REACH THE FLOODGATE",
     "", 0, floodgate},
    {"THE ASHEN REACH", "ASHEN REACH", "FORGE SEALS", "RECOVER TWO SEALS TO UNBAR THE SLUICE",
     "The beacon reveals a road through the ash. An old forge feeds the flood from inland. Take two forge seals and open the sluice.", 9, 17},
    {"BELOW THE TIDE", "THE DEEP", "TIDE ANCHORS", "RECOVER TWO ANCHORS TO EXPOSE THE UNDERTOW",
     "Beyond the forge, the lock drains into a city beneath the water. Recover two anchors and descend to the Tideheart.", 18, tideheart},
    {"THE IVORY EXPANSE", "IVORY EXPANSE", "MIRROR SHARDS", "RECOVER TWO SHARDS TO OPEN THE IVORY GATES",
     "The Tideheart falls and a causeway rises from the water. Cross the ivory ruins and defeat the Mirror Warden to reach Medusa.", 27, mirrorWarden},
}};

const std::array<CourtKey, regionCount> courtKeys{{
    {7, "COPPER KEY"},
    {15, "CINDER KEY"},
    {24, "PEARL KEY"},
    {33, "IVORY KEY"},
}};

const CourtKey* courtKeyAt(int site) {
    const auto key=std::find_if(courtKeys.begin(),courtKeys.end(),[site](const CourtKey& item) { return item.site==site; });
    return key==courtKeys.end() ? nullptr : &*key;
}

const std::array<std::array<int, 2>, 47> routes{{
    {0, 1}, {0, 2}, {0, 3}, {1, 4}, {2, 5}, {3, 6}, {6, 7}, {4, 8}, {5, 8}, {6, 8},
    {8, 9}, {8, 10}, {8, 11}, {9, 12}, {10, 13}, {11, 14}, {9, 15}, {11, 15}, {12, 16}, {13, 16}, {14, 16}, {16, 17},
    {17, 18}, {17, 19}, {17, 20}, {18, 21}, {19, 22}, {20, 23}, {18, 24}, {20, 24}, {21, 25}, {22, 25}, {23, 25}, {25, 26},
    {26,27}, {26,28}, {26,29}, {27,30}, {28,31}, {29,32}, {27,33}, {29,33}, {30,34}, {31,34}, {32,34}, {34,35}, {35,36},
}};

bool Expedition::done(int node) const {
    return node >= 0 && node < nodeCount && (cleared & (std::uint64_t{1} << node)) != 0;
}

bool Expedition::deliverWarpstone() {
    if (!carryingWarpstone()) return false;
    warpstoneDelivered=true;
    return true;
}

int Expedition::tokens(int region) const {
    const auto& chapter = regions[region];
    int count = 0;
    for (int i = chapter.first; i <= chapter.last; ++i)
        if (sites[i].kind == Kind::Relay && done(i)) ++count;
    return count;
}

int Expedition::activeRegion() const {
    for (int i = 0; i < regionCount - 1; ++i)
        if (!done(regions[i].last)) return i;
    return regionCount - 1;
}

int Expedition::ownedBoons() const {
    int count=0;
    for (std::size_t i=0;i<boons.size();++i) count+=hasBoon(static_cast<Boon>(i));
    return count;
}

int Expedition::clearedBosses() const {
    return static_cast<int>(std::count_if(regions.begin(),regions.end(),[this](const Region& region) {
        return done(region.last);
    }));
}

bool Expedition::regionalBossesDefeated() const { return clearedBosses()==regionCount; }

int Expedition::pendingBoonRegion() const {
    const int owned=ownedBoons();
    return owned<clearedBosses() ? owned : -1;
}

std::array<Boon,boonOfferCount> Expedition::boonOffers() const {
    std::array<Boon,boonOfferCount> offers{};
    offers.fill(Boon::Count);
    const int region=pendingBoonRegion();
    if (region<0) return offers;

    std::array<Boon,boons.size()> pool{};
    std::size_t count=0;
    for (std::size_t i=0;i<boons.size();++i) {
        const auto boon=static_cast<Boon>(i);
        if (!hasBoon(boon)) pool[count++]=boon;
    }
    // Mix the expedition seed and boss index before making three draws without replacement.
    std::uint32_t state=boonSeed+0x9e3779b9u*static_cast<std::uint32_t>(region+1);
    for (auto& offer : offers) {
        state=1664525u*state+1013904223u;
        const auto index=(state>>8)%count;
        offer=pool[index];
        pool[index]=pool[--count];
    }
    return offers;
}

bool Expedition::chooseBoon(Boon boon) {
    if (boon==Boon::Count || pendingBoonRegion()<0) return false;
    const auto offers=boonOffers();
    if (std::find(offers.begin(),offers.end(),boon)==offers.end()) return false;
    boonMask|=boonBit(boon);
    return true;
}

int Expedition::courtKeyCount() const {
    return static_cast<int>(std::count_if(courtKeys.begin(),courtKeys.end(),[this](const CourtKey& key) { return done(key.site); }));
}

bool Expedition::reachable(int node) const {
    if (node <= 0 || node >= nodeCount || done(node)) return false;
    if (node == finalNode)
        return regionalBossesDefeated() && courtKeyCount()==regionCount;
    const auto& site = sites[node];
    if ((node == floodgate || site.kind == Kind::Gauntlet) && tokens(site.region) < 2) return false;
    return std::any_of(routes.begin(), routes.end(), [&](const auto& route) {
        return route[1] == node && done(route[0]);
    });
}

int Expedition::rank(Gear gear) const {
    return this->*upgradeRanks[static_cast<std::size_t>(gear)];
}

bool Expedition::upgrade(Gear gear) {
    const int cost = price(gear);
    if (rank(gear) >= maxUpgradeRank || salvage < cost) return false;
    salvage -= cost;
    ++(this->*upgradeRanks[static_cast<std::size_t>(gear)]);
    if (gear == Gear::Vitality) health += vitalityPerRank;
    return true;
}

bool Expedition::recover() {
    if (salvage < 2 || health == maxHealth()) return false;
    salvage -= 2;
    health = std::min(maxHealth(), health + 38);
    return true;
}

DrakeTrail Expedition::drake() const {
    if (crossings<3 || drakeDrivenOff || done(finalNode)) return {};
    const auto& region=regions[activeRegion()];
    const bool hunting=crossings%4>=2;
    const auto origin=sites[lastSite].region==activeRegion() ? sites[lastSite].chart : sites[region.first].chart;
    const Vec patrol{100.f+static_cast<float>((crossings*173)%490),crossings%2==0 ? 150.f : 409.f};
    DrakeTrail trail;
    trail.hunting=hunting;
    float nearest=10000;
    for (int i=region.first;i<=region.last;++i) {
        if (!reachable(i) || sites[i].kind==Kind::Boss) continue;
        const float gap=length(sites[i].chart-(hunting ? origin : patrol));
        if (gap>=nearest) continue;
        nearest=gap;
        trail.site=i;
    }
    return trail;
}

void Expedition::complete(int node, int remainingHealth, int remainingFlares, bool droveOffDrake) {
    if (!reachable(node)) return;
    const auto trail=drake();
    if (droveOffDrake && trail.hunting && trail.site==node) {
        drakeDrivenOff=true;
        salvage+=3;
    }
    cleared |= std::uint64_t{1} << node;
    crossings++;
    lastSite=node;
    health = std::clamp(remainingHealth + 23, 1, maxHealth());
    const auto kind = sites[node].kind;
    if (kind == Kind::Boss && node != finalNode) health = maxHealth();
    flares = std::clamp(remainingFlares + (kind == Kind::Cache ? 2 : kind == Kind::Boss ? 1 : 0), 0, maxFlares);
    if (hasBoon(Boon::Tidecaller) && ++tidecallerWins==3) {
        tidecallerWins=0;
        flares=std::min(maxFlares,flares+1);
    }
    salvage += salvageReward(kind);
}

void Expedition::cycleTechnique() {
    technique=static_cast<Technique>((static_cast<std::size_t>(technique)+1)%techniqueNames.size());
}

} // namespace tideward
