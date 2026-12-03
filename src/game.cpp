#include "game.hpp"
#include "options.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

namespace tideward {
namespace {

using E = EnemyType;
constexpr E none = E::Raker;
constexpr float guardWindow = .18f;
constexpr int maxFlares = 3;

float dot(Vec first, Vec second) {
    return first.x * second.x + first.y * second.y;
}

Vec rotate(Vec value, float angle) {
    return {value.x * std::cos(angle) - value.y * std::sin(angle),
            value.x * std::sin(angle) + value.y * std::cos(angle)};
}

Vec arena(Vec position) {
    return {std::clamp(position.x, 106.f, 854.f), std::clamp(position.y, 247.f, 444.f)};
}

void action(Fighter& fighter, Action state) {
    fighter.previousAction = fighter.action;
    fighter.action = state;
    fighter.timer = 0;
}

struct Traits {
    float health, speed, reach, damage, windup, recovery;
};

constexpr std::array<Traits, 11> traits{{
    {42, 128, 62, 12, .43f, .52f},
    {72, 81, 93, 21, .68f, .69f},
    {38, 110, 82, 13, .52f, .53f},
    {132, 108, 108, 25, .65f, .66f},
    {188, 92, 113, 27, .73f, .65f},
    {202, 124, 101, 26, .58f, .58f},
    {420, 131, 118, 37, .57f, .53f},
    {240, 125, 102, 27, .62f, .64f},
    {67, 87, 81, 19, .62f, .82f},
    {40, 137, 64, 13, .43f, .57f},
    {40, 99, 69, 12, .53f, .60f},
}};

const Traits& rules(EnemyType type) { return traits[static_cast<int>(type)]; }

constexpr int salvageReward(Kind kind) { return kind == Kind::Cache ? 4 : 2; }
constexpr std::array upgradeRanks{&Expedition::blade, &Expedition::coat, &Expedition::vitalityRank};

} // namespace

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

float length(Vec value) { return std::hypot(value.x, value.y); }

const Attack* attackProfile(Action action, Character character) {
    static constexpr Attack light{.10f,.15f,.32f,.19f,12,81,16,4,-.05f,12,false};
    static constexpr Attack heavy{.27f,.35f,.59f,.42f,26,109,29,6,-.05f,24,true};
    static constexpr Attack crosscut{.14f,.20f,.38f,.24f,14,90,19,4,-.32f,17,false};
    static constexpr Attack finisher{.25f,.34f,.53f,.40f,22,121,38,6,-.30f,30,true};
    static constexpr Attack lunge{.21f,.28f,.54f,.39f,24,115,26,5,.82f,49,true};
    static constexpr Attack frostBolt{.14f,.18f,.34f,.23f,12,190,14,4,0,0,false,22};
    static constexpr Attack forkedFrost{.16f,.21f,.38f,.26f,14,205,18,4,0,0,false,34};
    static constexpr Attack lightning{.32f,.38f,.65f,.48f,27,246,27,6,0,0,true,27};
    static constexpr Attack thunderclap{.28f,.35f,.58f,.44f,24,260,34,6,0,0,true,42};
    static constexpr Attack flameFan{.11f,.17f,.31f,.20f,12,96,17,4,.34f,0,false};
    static constexpr Attack wildfire{.15f,.22f,.36f,.25f,14,111,21,4,.04f,0,false};
    static constexpr Attack fireRing{.29f,.37f,.62f,.45f,27,120,28,6,-1,0,true};
    static constexpr Attack inferno{.25f,.34f,.54f,.41f,23,142,38,6,-1,0,true};
    switch (action) {
    case Action::Light: return character==Character::Wizard ? &frostBolt : character==Character::Sorceress ? &flameFan : &light;
    case Action::Heavy: return character==Character::Wizard ? &lightning : character==Character::Sorceress ? &fireRing : &heavy;
    case Action::Crosscut: return character==Character::Wizard ? &forkedFrost : character==Character::Sorceress ? &wildfire : &crosscut;
    case Action::Finisher: return character==Character::Wizard ? &thunderclap : character==Character::Sorceress ? &inferno : &finisher;
    case Action::Lunge: return &lunge;
    default: return nullptr;
    }
}

Vec unit(Vec value) {
    const float magnitude = length(value);
    return magnitude > .001f ? value * (1.f / magnitude) : Vec{};
}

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

bool Expedition::regionalBossesDefeated() const {
    return std::all_of(regions.begin(),regions.end(),[this](const Region& region) { return done(region.last); });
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
    salvage += salvageReward(kind);
}

bool load(const std::filesystem::path& path, Expedition& result) {
    std::ifstream file(path);
    std::string magic;
    Expedition entry;
    if (!(file >> magic >> entry.cleared >> entry.health >> entry.salvage >> entry.flares >> entry.crossings)) return false;
    const bool legacy = magic == "TIDEWARD-1";
    const bool hasTechnique = magic == "TIDEWARD-8";
    const bool hasCasters = magic == "TIDEWARD-7" || hasTechnique;
    const bool hasVitality = magic == "TIDEWARD-6" || hasCasters;
    const bool hasWarpstoneState = magic == "TIDEWARD-5" || hasVitality;
    const bool hasCharacter = magic == "TIDEWARD-4" || hasWarpstoneState;
    if (legacy) {
        if (entry.cleared >= (std::uint64_t{1} << (floodgate + 1))) return false;
    } else if ((magic != "TIDEWARD-2" && magic != "TIDEWARD-3" && !hasCharacter)
               || !(file >> entry.blade >> entry.coat)) return false;
    const bool migrated=legacy || magic=="TIDEWARD-2";
    if (!migrated) {
        int drivenOff;
        if (!(file >> entry.lastSite >> drivenOff) || (drivenOff!=0 && drivenOff!=1)) return false;
        entry.drakeDrivenOff=drivenOff==1;
    }
    if (hasCharacter) {
        int character;
        const auto count=hasCasters ? static_cast<int>(playableCharacters.size()) : 2;
        if (!(file >> character) || character<0 || character>=count) return false;
        entry.character=playableCharacters[character];
    }
    if (hasWarpstoneState) {
        int delivered;
        if (!(file >> delivered) || (delivered!=0 && delivered!=1)) return false;
        entry.warpstoneDelivered=delivered==1;
    } else {
        entry.warpstoneDelivered=entry.done(finalNode);
    }
    if (hasVitality && !(file >> entry.vitalityRank)) return false;
    if (hasTechnique) {
        int technique;
        if (!(file >> technique) || technique<0 || technique>=static_cast<int>(techniqueNames.size())) return false;
        entry.technique=static_cast<Technique>(technique);
    }
    if (entry.vitalityRank < 0 || entry.vitalityRank > maxUpgradeRank) return false;
    if (!entry.done(0) || entry.cleared >= (std::uint64_t{1} << nodeCount) || entry.health < 1 || entry.health > entry.maxHealth()
        || entry.flares < 0 || entry.flares > maxFlares || entry.salvage < 0
        || entry.blade < 0 || entry.blade > maxUpgradeRank || entry.coat < 0 || entry.coat > maxUpgradeRank
        || entry.crossings < 0 || entry.crossings >= nodeCount) return false;
    int count = 0, earned = 0;
    for (int i = 1; i < nodeCount; ++i) {
        if (!entry.done(i)) continue;
        count++;
        earned += salvageReward(sites[i].kind);
        if (migrated) entry.lastSite=i;
        Expedition before = entry;
        before.cleared &= ~(std::uint64_t{1} << i);
        // Earlier saves could clear Medusa before the court keys were introduced.
        if (i==finalNode ? !entry.regionalBossesDefeated() : !before.reachable(i)) return false;
    }
    constexpr std::array<int,3> invested{0,5,13};
    if (entry.drakeDrivenOff) earned+=3;
    if (count!=entry.crossings || !entry.done(entry.lastSite) || (entry.crossings>0 && entry.lastSite==0)
        || (entry.drakeDrivenOff && entry.crossings<4)
        || (entry.warpstoneDelivered && !entry.done(finalNode))
        || (entry.carryingWarpstone() && entry.courtKeyCount()!=regionCount)
        || entry.salvage>earned-invested[entry.blade]-invested[entry.coat]-invested[entry.vitalityRank]) return false;
    result = entry;
    return true;
}

static bool persist(const std::filesystem::path& path, const std::string& contents) {
    auto pending = path;
    pending += "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".tmp";
    std::error_code error;
    {
        std::ofstream file(pending, std::ios::trunc);
        file << contents;
        file.close();
        if (!file) {
            std::filesystem::remove(pending, error);
            return false;
        }
    }
    std::filesystem::rename(pending, path, error);
    if (!error) return true;
    std::filesystem::remove(pending, error);
    return false;
}

bool save(const std::filesystem::path& path, const Expedition& expedition) {
    std::ostringstream contents;
    contents << "TIDEWARD-8\n" << expedition.cleared << ' ' << expedition.health << ' '
             << expedition.salvage << ' ' << expedition.flares << ' ' << expedition.crossings << ' '
             << expedition.blade << ' ' << expedition.coat << ' ' << expedition.lastSite << ' '
             << expedition.drakeDrivenOff << ' ' << static_cast<int>(expedition.character) << ' '
             << expedition.warpstoneDelivered << ' ' << expedition.vitalityRank << ' '
             << static_cast<int>(expedition.technique) << '\n';
    return persist(path, contents.str());
}

bool load(const std::filesystem::path& path, Options& options) {
    std::ifstream file(path);
    std::string magic;
    Options entry;
    int fullscreen, shake, gore;
    if (!(file >> magic >> entry.music >> entry.effects >> fullscreen >> shake >> gore)
        || (magic!="TIDEWARD-OPTIONS-1" && magic!="TIDEWARD-OPTIONS-2" && magic!="TIDEWARD-OPTIONS-3")
        || entry.music < 0 || entry.music > 10 || entry.effects < 0 || entry.effects > 10
        || fullscreen < 0 || fullscreen > 1 || shake < 0 || shake > 1 || gore < 0 || gore > 1) return false;
    entry.fullscreen = fullscreen != 0;
    entry.shake = shake != 0;
    entry.gore = gore != 0;
    if (magic!="TIDEWARD-OPTIONS-1") {
        int difficulty, integerScale, vsync, accessibleColors;
        if (!(file >> difficulty >> integerScale >> vsync >> accessibleColors)
            || difficulty<0 || difficulty>=static_cast<int>(difficultyNames.size())
            || integerScale<0 || integerScale>1 || vsync<0 || vsync>1
            || accessibleColors<0 || accessibleColors>1) return false;
        entry.difficulty=static_cast<Difficulty>(difficulty);
        entry.integerScale=integerScale!=0;
        entry.vsync=vsync!=0;
        entry.accessibleColors=accessibleColors!=0;
    }
    if (magic=="TIDEWARD-OPTIONS-3") {
        for (auto& key : entry.keys) if (!(file >> key) || key<0 || key>=512) return false;
        for (auto& button : entry.buttons) if (!(file >> button) || button<0 || button>32) return false;
    }
    options = entry;
    return true;
}

bool save(const std::filesystem::path& path, const Options& options) {
    std::ostringstream contents;
    contents << "TIDEWARD-OPTIONS-3\n" << options.music << ' ' << options.effects << ' '
             << options.fullscreen << ' ' << options.shake << ' ' << options.gore << ' '
             << static_cast<int>(options.difficulty) << ' ' << options.integerScale << ' '
             << options.vsync << ' ' << options.accessibleColors;
    for (const int key : options.keys) contents << ' ' << key;
    for (const int button : options.buttons) contents << ' ' << button;
    contents << '\n';
    return persist(path, contents.str());
}

void Expedition::cycleTechnique() {
    technique=static_cast<Technique>((static_cast<std::size_t>(technique)+1)%techniqueNames.size());
}

Battle::Battle(int site, const Expedition& expedition, Difficulty mode)
    : character(expedition.character), technique(expedition.technique), node(site), flares(expedition.flares), rising(expedition.highTide()),
      difficulty(mode),
      blade(expedition.blade), coat(expedition.coat) {
    player.position = {275, 348};
    player.maxHealth = static_cast<float>(expedition.maxHealth());
    player.health = static_cast<float>(std::max(40, expedition.health));
    if (!expedition.done(node)) courtKey=courtKeyAt(node);
    const auto& location = sites[node];
    const auto trail=expedition.drake();
    drakeIntercepted=trail.hunting && trail.site==node;
    firstSiteWave=1+drakeIntercepted+expedition.vitalityRank;
    totalWaves=firstSiteWave+(location.reinforcementCount>0);
    enemies.reserve(location.count + location.reinforcementCount + drakeIntercepted + expedition.vitalityRank*fortifyWaveSize);
    deployWave();
    nextSurge = drakeIntercepted ? 1.7f : location.kind != Kind::Boss ? 5.2f : node == floodgate ? 3.9f : 2.4f;
    effectsSeed += static_cast<std::uint32_t>(site) * 3779;
    particles.reserve(160);
    stains.reserve(96);
    dropsWarpstone=node==finalNode && !expedition.done(node);
}

void Battle::deployWave() {
    waveStartedAt=time;
    const auto& site=sites[node];
    if (drakeIntercepted && wave==1) {
        deploy({E::Drake,none},1);
    } else if (!fightingSite()) {
        constexpr std::array<std::array<E,fortifyWaveSize>,regionCount> patrols{{
            {E::Raker,E::Wisp}, {E::Bulwark,E::Raker}, {E::Wisp,E::Wisp}, {E::Wisp,E::Bulwark}
        }};
        const int patrol=(site.region+wave-1-drakeIntercepted)%regionCount;
        deploy(patrols[patrol],fortifyWaveSize);
    } else if (wave==firstSiteWave) {
        deploy(site.enemies,site.count);
        if (node==finalNode) pickups.push_back({{435,263},Power::Ward});
    } else {
        deploy(site.reinforcements,site.reinforcementCount);
    }
}

void Battle::deploy(const std::array<EnemyType,2>& lineup, int count) {
    waveStart = enemies.size();
    waveDrop = fightingSite() && count==2;
    const bool fromLeft = wave > 1 && player.position.x > 480;
    for (int i = 0; i < count; ++i) {
        Enemy enemy;
        enemy.type = lineup[i];
        enemy.body.position = {fromLeft ? 265.f - i * 95.f : 650.f + i * 95.f, 326.f + i * 65.f};
        enemy.body.facing = {fromLeft ? 1.f : -1.f, 0};
        enemy.body.health = enemy.body.maxHealth = rules(enemy.type).health;
        if (node==mirrorWarden && enemy.type==E::Regent) enemy.body.health=enemy.body.maxHealth=221;
        enemy.phase = i * 2.1f;
        enemy.nextCast=time+1.1f+i*.65f;
        enemies.push_back(enemy);
    }
}

float Battle::roll() {
    effectsSeed = 1664525u * effectsSeed + 1013904223u;
    return static_cast<float>(effectsSeed >> 16) / 65535.f;
}

void Battle::spray(Debris kind, Vec position, Vec direction, float elevation, int count) {
    if (length(direction) < .1f) direction = {1, 0};
    for (int i = 0; i < count && particles.size() < 200; ++i) {
        const Vec scatter = rotate(direction, (roll() - .5f) * 2.4f);
        if (kind==Debris::Dust) {
            const float speed=45+roll()*95;
            const float size=3+roll()*5;
            const float lift=2+roll()*4;
            const float life=.27f+roll()*.20f;
            particles.push_back({position,scatter*speed,lift,16,size,0,life,0,kind});
            continue;
        }
        const float speed = 55.f + roll() * (kind == Debris::Spark ? 250.f : 163.f);
        const float size = kind == Debris::Head ? 10.f : 1.8f + roll() * (kind == Debris::Gore ? 5.f : 3.4f);
        particles.push_back({
            position, scatter * speed, elevation + roll() * 12.f, 46.f + roll() * 127.f,
            size, 0, kind == Debris::Head ? 16.f : kind == Debris::Spark ? .25f + roll() * .28f : 1.f + roll() * .5f,
            (roll() - .5f) * 15.f, kind
        });
    }
}

void Battle::impact(Fighter& target, Vec direction, bool heavy, Debris kind) {
    target.recoil = direction;
    target.impactFlash = Fighter::impactFlashDuration;
    const bool fatal = target.health <= 0;
    if (kind == Debris::Blood) target.wounds = std::min(target.wounds + (heavy ? 2 : 1), 4);
    spray(kind, target.position, direction, 37, fatal ? 36 : heavy ? 23 : 12);
    if (kind == Debris::Blood) {
        if (stains.size() == 96) stains.erase(stains.begin());
        stains.push_back({target.position + direction * 13, fatal ? 24.f : heavy ? 14.f : 8.f, effectsSeed});
    }
    if (fatal) {
        target.fall = 0;
        target.death = &target!=&player && (kind==Debris::Brine || kind==Debris::Spark) ? Death::Burn : Death::Fall;
        if (heavy && kind == Debris::Blood && &target != &player) {
            target.death = Death::Cleave;
            spray(Debris::Head, target.position, direction, 71, 1);
            spray(Debris::Gore, target.position, direction, 54, 7);
        }
    }
    if (kind==Debris::Blood || kind==Debris::Shell)
        spray(Debris::Spark,target.position,direction,38,heavy ? 9 : 4);
    shake = std::max(shake, fatal ? .30f : heavy ? .21f : .087f);
    hitStop = std::max(hitStop, fatal ? .068f : heavy ? .041f : .016f);
}

void Battle::updateEffects(float dt) {
    shake = std::max(0.f, shake - dt);
    for (auto& part : particles) {
        part.age += dt;
        if (part.lift > 0) {
            part.position += part.velocity * dt;
            part.lift += part.rise * dt;
            const float gravity=part.kind==Debris::Dust ? 105.f : part.kind==Debris::Brine ? 210.f : 630.f;
            part.rise -= gravity*dt;
            if (part.lift <= 0 && (part.kind == Debris::Blood || part.kind == Debris::Gore || part.kind == Debris::Head)) {
                if (stains.size() == 96) stains.erase(stains.begin());
                stains.push_back({part.position, part.size * 1.45f, effectsSeed});
                if (part.kind == Debris::Blood) part.age = part.lifetime;
            }
        } else {
            part.velocity = part.velocity * std::max(0.f, 1.f - dt * 13.f);
            part.position += part.velocity * dt;
        }
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& part) {
        return part.age >= part.lifetime;
    }), particles.end());
    const auto updateFighterEffects = [&](Fighter& fighter) {
        fighter.impactFlash=std::max(0.f,fighter.impactFlash-dt);
        if (fighter.health > 0 || fighter.fall >= .7f) return;
        fighter.fall += dt;
        if (fighter.fall >= .39f && fighter.fall - dt < .39f && fighter.death != Death::Burn)
            events.push_back(Event::BodyFall);
    };
    updateFighterEffects(player);
    for (auto& enemy : enemies) updateFighterEffects(enemy.body);
}

void Battle::strike(const Attack& attack) {
    const bool charged = player.charged;
    const bool heavy = attack.heavy;
    float damage = attack.damage + blade * attack.upgrade + (fury>0 ? 10.f : 0.f);
    const bool finisher=player.action==Action::Finisher;
    const bool breaker=finisher && technique==Technique::Breaker;
    const bool flow=finisher && technique==Technique::Flow;
    if (flow) damage*=.78f;
    if (charged) damage += 15.f;
    bool connected = false;
    const bool firstContact=swingTargets==0;
    for (std::size_t i=0;i<enemies.size();++i) {
        const auto targetBit=std::uint64_t{1}<<i;
        if (swingTargets & targetBit) continue;
        auto& enemy=enemies[i];
        Fighter& target = enemy.body;
        const Vec offset = target.position - player.position;
        if (target.health <= 0 || airborne(target.action)) continue;
        if (attack.laneWidth>0) {
            const float distance=dot(offset,player.aim);
            if (distance<0 || distance>attack.reach
                || std::abs(dot(offset,Vec{-player.aim.y,player.aim.x}))>attack.laneWidth) continue;
        } else {
            const float distance=length(offset);
            if (distance>attack.reach || (attack.cone>-1 && distance>.01f && dot(offset,player.aim)<attack.cone*distance))
                continue;
        }
        const bool armored = enemy.type==E::Bulwark || enemy.type==E::Regent || enemy.type==E::Charger;
        const bool shell = armored && (target.action == Action::Idle || target.action == Action::Windup)
            && dot(unit(player.position-target.position),target.facing)>.05f;
        const bool drake=enemy.type==E::Drake;
        const bool scales=drake && !charged && target.action!=Action::Landed
            && target.action!=Action::Recover && target.action!=Action::Stagger
            && dot(unit(player.position-target.position),target.facing)>.05f;
        connected = true;
        swingTargets|=targetBit;
        const bool deflected=scales || (shell && !heavy && !charged);
        target.health = std::max(0.f, target.health - (deflected ? damage * .45f : damage));
        target.flash = .16f;
        const Debris kind = character==Character::Sorceress ? Debris::Spark
            : character==Character::Wizard || enemy.type==E::Wisp || enemy.type==E::Caller ? Debris::Brine
            : scales || (shell && !heavy) ? Debris::Shell : Debris::Blood;
        if (kind == Debris::Blood) player.stainedBlade = true;
        impact(target, unit(offset), heavy || charged, kind);
        if (shell && heavy) spray(Debris::Shell, target.position, unit(offset), 48, 9);
        const bool braced = (enemy.type == E::Regent && target.action == Action::Windup)
            || (enemy.type==E::Medusa && target.action!=Action::Recover);
        const bool interrupt = player.action==Action::Crosscut
            && (enemy.type==E::Raker || enemy.type==E::Stalker || enemy.type==E::Wisp || enemy.type==E::Caller);
        const bool stagger=charged || (!drake && ((heavy && (!braced || breaker)) || interrupt || target.action==Action::Recover));
        if (target.health<=0 || (target.action!=Action::Landed && stagger)) {
            action(target, Action::Stagger);
            const float knockback = finisher ? (breaker ? 72.f : flow ? 30.f : 53.f) : heavy ? 37.f : 14.f;
            target.position = arena(target.position + unit(offset) * knockback);
        }
        if (charged) spray(Debris::Spark, target.position, unit(offset), 46, 13);
        events.push_back(target.health <= 0 ? Event::Finish : heavy ? Event::HeavyHit : Event::Hit);
    }
    if (!connected || !firstContact) return;
    lastHit=player.action;
    followTime=attack.recovery-player.timer+.19f;
    chainHits=swingHits;
    bestChain = std::max(bestChain,chainHits);
    if (charged) events.push_back(Event::Riposte);
    if (swingHits>1) events.push_back(Event::Chain);
}

float Battle::parryWindow() const {
    return difficulty==Difficulty::Story ? .27f : difficulty==Difficulty::Hard ? .13f : guardWindow;
}

void Battle::hurt(float damage, Vec origin, Enemy* enemy) {
    if (player.action == Action::Dodge || player.cooldown > 0) return;
    damage*=difficulty==Difficulty::Story ? .75f : difficulty==Difficulty::Hard ? 1.20f : 1.f;
    if (enemy && guarding && dot(unit(origin - player.position), player.facing) > -.05f) {
        const auto shieldContact=[&](int sparks) {
            player.shieldRaise = 1;
            player.shieldImpact = 1;
            const float edge=player.facing.x<0 ? -23.f : 23.f;
            spray(Debris::Spark,player.position+Vec{edge,0},player.facing,46,sparks);
        };
        if (guardTime <= parryWindow()) {
            action(enemy->body, Action::Stagger);
            enemy->body.flash = .23f;
            shieldContact(16);
            shake = std::max(shake, .13f);
            stamina = std::min(100.f, stamina + 16.f);
            riposte = 2.5f;
            ++parries;
            events.push_back(Event::Parry);
            return;
        }
        const float guardCost=damage*(enemy->type==E::Drake ? 1.15f : .8f);
        if (stamina >= guardCost) {
            stamina -= guardCost;
            staminaDelay = .22f;
            shieldContact(10);
            events.push_back(Event::Block);
            return;
        }
    }
    if (ward>0) {
        ward=0;
        player.cooldown=.35f;
        spray(Debris::Spark,player.position,unit(player.position-origin),43,18);
        events.push_back(Event::Block);
        return;
    }
    const float priorHealth = player.health;
    player.health = std::max(0.f, player.health - damage * (1.f - coat * .13f));
    damageTaken += priorHealth - player.health;
    player.flash = .22f;
    player.cooldown = .38f;
    chainHits = 0;
    followTime = 0;
    impact(player, unit(player.position - origin), damage >= 21, enemy ? Debris::Blood : Debris::Brine);
    player.position = arena(player.position + unit(player.position - origin) * 25.f);
    action(player, Action::Stagger);
    events.push_back(Event::Hurt);
}

void Battle::updatePlayer(float dt, const Input& input) {
    player.shieldImpact = std::max(0.f, player.shieldImpact-dt*7.f);
    if (petrified>0) return;
    player.timer += dt;
    const auto* active=attackProfile(player.action,character);
    if (active && player.timer>=active->impact && player.timer-dt<active->activeEnd) {
        if (player.timer-dt<active->impact) {
            player.position=arena(player.position+player.aim*active->advance);
            Event sound=character==Character::WarPrincess ? Event::PrincessSwing : Event::Swing;
            if (character==Character::Wizard) sound=active->heavy ? Event::Lightning : Event::Frost;
            if (character==Character::Sorceress) sound=active->heavy ? Event::FireRing : Event::Flame;
            events.push_back(sound);
        }
        strike(*active);
    }
    const bool linked=canLink();
    const bool followWindow=active && player.timer>=active->follow && followTime>0
        && (queued==Command::Dodge || (linked && (queued==Command::Heavy
            || (queued==Command::Light && lastHit==Action::Light))));
    if (active && player.timer>=active->recovery) action(player, Action::Idle);
    if (player.action == Action::Dodge && player.timer >= .25f) action(player, Action::Idle);
    if (player.action == Action::Stagger && player.timer >= .29f) action(player, Action::Idle);

    Enemy* nearest = nullptr;
    float distance = 10000;
    for (auto& enemy : enemies) {
        const float gap = length(enemy.body.position - player.position);
        if (enemy.body.health > 0 && gap < distance) {
            distance = gap;
            nearest = &enemy;
        }
    }
    const Vec forward = nearest && distance>.001f ? unit(nearest->body.position-player.position) : player.facing;
    guarding = input.guard && player.action == Action::Idle;
    if (guarding) player.facing = forward;
    guardTime = guarding && wasGuarding ? guardTime + dt : 0;
    wasGuarding = guarding;
    player.guard = guarding ? (guardTime <= parryWindow() ? 1.f : .55f) : 0;

    if (player.action == Action::Idle || followWindow) {
        player.charged = false;
        if (player.action==Action::Idle && flareTime > 0 && flares > 0) {
            flareTime = 0;
            flares--;
            events.push_back(Event::Flare);
            for (auto& enemy : enemies) {
                if (enemy.body.health <= 0 || airborne(enemy.body.action) || length(enemy.body.position - player.position) > 180) continue;
                enemy.body.health = std::max(0.f, enemy.body.health - 17.f);
                enemy.body.flash = .25f;
                enemy.body.recoil = unit(enemy.body.position - player.position);
                spray(Debris::Spark, enemy.body.position, enemy.body.recoil, 32, 13);
                if (enemy.body.health <= 0) {
                    enemy.body.death = Death::Burn;
                    events.push_back(Event::Finish);
                }
                action(enemy.body, Action::Stagger);
            }
        }
        bool started=false;
        if (queued == Command::Dodge && stamina >= 24) {
            stamina -= 24;
            player.aim = length(queuedMove) > .1f ? unit(queuedMove) : forward * -1;
            action(player, Action::Dodge);
            spray(Debris::Dust,player.position,player.aim*-1.f,0,12);
            events.push_back(Event::Dodge);
            started=true;
        } else if (queued == Command::Heavy || queued == Command::Light) {
            const bool heavy = queued == Command::Heavy;
            Action next=heavy ? Action::Heavy : Action::Light;
            if (linked && heavy) next=Action::Finisher;
            else if (linked && lastHit==Action::Light) next=Action::Crosscut;
            else if (heavy && !castsSpells(character) && nearest && dot(unit(queuedMove),forward)>.65f) next=Action::Lunge;
            const auto* attack=attackProfile(next,character);
            const float cost=attack->cost+(next==Action::Finisher ? (technique==Technique::Flow ? -8.f
                : technique==Technique::Breaker ? 6.f : 0.f) : 0.f);
            if (stamina >= cost) {
                stamina -= cost;
                player.facing = player.aim = forward;
                player.charged = riposte > 0;
                swingHits=(next==Action::Crosscut || next==Action::Finisher) ? chainHits+1 : 1;
                riposte = 0;
                swingTargets=0;
                chainHits=0;
                action(player,next);
                started=true;
            }
        }
        if (started) {
            followTime=0;
            queued = Command::None;
            commandTime = 0;
            staminaDelay = .29f;
            guarding = wasGuarding = false;
            player.guard = 0;
        }
    }

    if (player.action == Action::Idle) {
        if (length(input.move) > .1f) {
            if (!guarding) player.facing = unit(input.move);
            player.position = arena(player.position + unit(input.move) * (dt * (guarding ? 113.f : 221.f)));
        }
        staminaDelay = std::max(0.f, staminaDelay - dt);
        if (staminaDelay == 0) stamina = std::min(100.f, stamina + (guarding ? 12.f : 34.f) * dt);
    } else if (player.action == Action::Dodge) {
        player.position = arena(player.position + player.aim * (dt * 434.f));
    }
    player.shieldRaise = std::clamp(player.shieldRaise+dt*(guarding ? 19.f : -13.f),0.f,1.f);
}

void Battle::updateEnemy(Enemy& enemy, float dt) {
    Fighter& body = enemy.body;
    body.timer += dt;
    if (body.health <= 0) return;
    const auto& stats = rules(enemy.type);
    const Vec offset = player.position - body.position;
    const float range = length(offset);
    const Vec forward = unit(offset);
    const bool boss = enemy.type == E::Drowned || enemy.type == E::Regent || enemy.type == E::Tideheart
        || enemy.type==E::Medusa;
    const bool charger=enemy.type==E::Charger, stalker=enemy.type==E::Stalker, caller=enemy.type==E::Caller;
    const bool raker=enemy.type==E::Raker, bulwark=enemy.type==E::Bulwark, wisp=enemy.type==E::Wisp || caller;
    const bool drake=enemy.type==E::Drake;
    const bool enraged = (boss || drake) && body.health < body.maxHealth * (drake ? .5f : .48f);
    if (drake && !airborne(body.action) && body.action!=Action::Landed && enemy.dive.count<2
        && time>=enemy.dive.readyAt && body.health<=body.maxHealth*(2-enemy.dive.count)/3.f) {
        enemy.dive.launch=body.position;
        ++enemy.dive.count;
        action(body,Action::Takeoff);
        events.push_back(Event::Warning);
    }
    switch (body.action) {
    case Action::Takeoff: {
        const float t=std::min(1.f,body.timer/DrakeDive::tracking);
        body.position=enemy.dive.launch+(player.position-enemy.dive.launch)*(t*t);
        if (t>=1) {
            action(body,Action::Dive);
            events.push_back(Event::DrakeDive);
        }
        break;
    }
    case Action::Dive:
        if (body.timer>=DrakeDive::warning) {
            action(body,Action::Landed);
            enemy.dive.retreat=range>1 ? forward*-1.f : body.facing*-1.f;
            if (length(arena(body.position+enemy.dive.retreat*DrakeDive::retreatDistance)-body.position)<DrakeDive::retreatDistance*.75f)
                enemy.dive.retreat={body.position.x<480 ? 1.f : -1.f,0};
            if (range<DrakeDive::radius) hurt(31,body.position,nullptr);
            for (const Vec direction : {Vec{1,0},Vec{-1,0},Vec{0,1},Vec{0,-1}})
                spray(Debris::Dust,body.position+direction*15.f,direction,0,6);
            spray(Debris::Brine,body.position,{0,1},10,26);
            shake=std::max(shake,.21f);
            events.push_back(Event::DrakeLanding);
            enemy.dive.readyAt=time+DrakeDive::recovery+.35f;
            nextSurge=time+DrakeDive::recovery+.24f;
        }
        break;
    case Action::Landed:
        if (body.timer>=DrakeDive::recovery-DrakeDive::leapBack)
            body.position=arena(body.position+enemy.dive.retreat*(DrakeDive::retreatDistance/DrakeDive::leapBack*dt));
        if (body.timer>=DrakeDive::recovery) action(body,Action::Idle);
        break;
    case Action::Idle: {
        if (caller && range>=84 && range<315 && time>=enemy.nextCast) {
            body.facing=forward;
            action(body,Action::Breathe);
            enemy.nextCast=time+3.4f;
            surges.push_back({player.position,0,45.f,TerrainHazard::Flood});
            events.push_back(Event::FloodWarning);
            break;
        }
        if (drake && time>=nextSurge) {
            body.aim=range>.1f ? forward : length(body.facing)>.1f ? body.facing : Vec{-1,0};
            body.facing=body.aim;
            action(body,Action::Breathe);
            surges.push_back({body.position,0,31.f,TerrainHazard::Fire,false,body.aim});
            nextSurge=time+(enraged ? 3.0f : 3.9f);
            events.push_back(Event::DrakeBreath);
            break;
        }
        body.facing = forward;
        const bool pounce=(raker || drake || charger) && enemy.lunges%2==0;
        const float rush=charger ? 84.f : 53.f;
        if (range <= stats.reach*.84f+(pounce ? rush-10 : 0) && body.timer > .21f+enemy.phase*.065f) {
            enemy.pouncing=pounce;
            body.aim = forward;
            body.windup = 0;
            body.warningReach=stats.reach+(pounce ? rush : boss ? 25.f : 17.f);
            body.warningCone=bulwark ? -.15f : boss ? .1f : pounce ? .68f : .38f;
            action(body, Action::Windup);
            events.push_back(Event::Warning);
        } else if (range > stats.reach * .61f) {
            const float sidestep=std::sin(time*(raker || stalker ? 3.8f : 2.f)+enemy.phase)
                *(stalker ? 1.02f : wisp ? .85f : bulwark ? .10f : .42f);
            const float pace=sites[node].modifier==SiteModifier::Swift && fightingSite() ? 1.18f : 1.f;
            body.position = arena(body.position + rotate(forward, sidestep) * (stats.speed * pace * (enraged ? 1.25f : 1.f) * dt));
        }
        break;
    }
    case Action::Windup: {
        if (body.timer < (enemy.pouncing ? .07f : .17f)) body.facing = body.aim = forward;
        const float tempo=enraged ? (enemy.type==E::Tideheart ? .89f : .76f) : 1.f;
        const float windup=(stats.windup+(enemy.pouncing ? .13f : 0))*tempo;
        body.windup=std::min(1.f,body.timer/windup);
        if (body.windup >= 1.f) {
            action(body, Action::Strike);
            const float advance=enemy.pouncing ? (charger ? 84.f : 53.f) : boss ? 25.f : 17.f;
            const float room=std::max(0.f,dot(offset,body.aim)-24.f);
            body.position=arena(body.position+body.aim*std::min(advance,room));
            ++enemy.lunges;
            const Vec impact = player.position - body.position;
            if (length(impact)<stats.reach && dot(unit(impact),body.aim)>body.warningCone) {
                hurt(stats.damage + (enraged ? 5.f : 0.f), body.position, &enemy);
            }
        }
        break;
    }
    case Action::Strike:
        if (body.timer <= .16f) break;
        if (drake && enraged && enemy.pouncing && range<stats.reach+25) {
            enemy.pouncing=false;
            body.aim=body.facing=range>.01f ? forward : body.facing;
            body.windup=0;
            body.warningReach=stats.reach+17;
            body.warningCone=-.15f;
            action(body,Action::Windup);
            events.push_back(Event::Warning);
        } else action(body,Action::Recover);
        break;
    case Action::Breathe:
        if (body.timer>=(caller ? .54f : Surge::fireWarning+Surge::afterglow)) action(body,Action::Recover);
        break;
    case Action::Recover:
        if ((wisp || stalker) && range<147)
            body.position=arena(body.position-forward*(dt*(stalker ? 102.f : 63.f)));
        if (body.timer >= stats.recovery) action(body, Action::Idle);
        break;
    case Action::Stagger:
        if (body.timer > .40f) action(body, Action::Recover);
        break;
    default:
        break;
    }
}

float Surge::gap(Vec point) const {
    if (beam()) {
        const Vec offset=point-position;
        return dot(offset,aim)<0 ? 10000.f : std::abs(dot(offset,{-aim.y,aim.x}));
    }
    if (kind == TerrainHazard::Current)
        return vertical ? std::abs(point.x - position.x) : std::abs(point.y - position.y);
    return length(point - position);
}

void Battle::updateSurges(float dt) {
    const auto& site = sites[node];
    const bool drakeWave=drakeIntercepted && wave==1;
    auto kind=site.hazard;
    if (kind == TerrainHazard::None && rising && site.kind != Kind::Skirmish) kind = TerrainHazard::Flood;
    if (fightingSite() && nextWave == 0 && kind != TerrainHazard::None && time >= nextSurge) {
        nextSurge = time + (rising ? 3.5f : 4.8f);
        if (kind==TerrainHazard::Gaze) {
            const auto& source=enemies[waveStart].body;
            if (source.health<=0) return;
            Vec direction=unit(player.position-source.position);
            if (length(direction)<.1f) direction=source.facing;
            if (length(direction)<.1f) direction={-1,0};
            const int phase=medusaPhase;
            const float radius=phase==3 ? 45.f : 38.f;
            surges.push_back({source.position,0,radius,kind,false,direction});
            if (phase>=2) surges.push_back({player.position,-.42f,phase==3 ? 55.f : 45.f,TerrainHazard::Cinders});
            if (phase==3) {
                surges.push_back({source.position,-.50f,32.f,kind,false,rotate(direction,alternateHazard ? .46f : -.46f)});
                alternateHazard=!alternateHazard;
            }
            nextSurge=time+(phase==3 ? 2.55f : phase==2 ? 3.2f : 4.f);
        } else if (kind == TerrainHazard::Cinders) {
            surges.push_back({player.position, 0, 62.f, kind});
            if (site.kind == Kind::Boss || rising) {
                const Vec offset{player.position.x > 480 ? -105.f : 105.f, 34};
                surges.push_back({arena(player.position + offset), -.23f, 49.f, kind});
            }
        } else if (kind == TerrainHazard::Current) {
            surges.push_back({player.position, 0, 42.f, kind, alternateHazard});
            if (site.modifier==SiteModifier::DriftingCurrent)
                surges.back().drift=alternateHazard ? Vec{player.position.x<480 ? 108.f : -108.f,0}
                    : Vec{0,player.position.y<348 ? 81.f : -81.f};
            if (node == tideheart && enemies.back().body.health < enemies.back().body.maxHealth * .48f) {
                surges.push_back({player.position, -.40f, 31.f, kind, !alternateHazard});
            }
            alternateHazard = !alternateHazard;
        } else {
            surges.push_back({player.position, 0, site.kind == Kind::Boss ? 80.f : 66.f, kind});
        }
        constexpr std::array warnings{Event::Warning,Event::FloodWarning,Event::CinderWarning,
                                      Event::CurrentWarning,Event::GazeWarning,Event::DrakeBreath};
        events.push_back(node==mirrorWarden ? Event::WardenWarning : warnings[static_cast<std::size_t>(kind)]);
    }
    const bool breathing=drakeWave && enemies.front().body.action==Action::Breathe && enemies.front().body.health>0;
    for (auto& surge : surges) {
        if (surge.kind==TerrainHazard::Fire && !breathing) continue;
        surge.age += dt;
        if (surge.kind==TerrainHazard::Current && site.modifier==SiteModifier::DriftingCurrent) {
            const float lock=surge.warning()-.32f;
            const float travel=std::clamp(surge.age,0.f,lock)-std::clamp(surge.age-dt,0.f,lock);
            surge.position+=surge.drift*travel;
        }
        const float warning = surge.warning();
        if (surge.age<warning || surge.age-dt>=warning) continue;
        if (surge.kind==TerrainHazard::Fire) events.push_back(Event::DrakeFire);
        if (surge.gap(player.position)<surge.radius) {
            const float health=player.health;
            hurt(surge.kind==TerrainHazard::Gaze ? 29.f : surge.kind==TerrainHazard::Fire ? 23.f : surge.kind==TerrainHazard::Flood ? 17.f : 20.f,
                 surge.position,nullptr);
            if (surge.kind==TerrainHazard::Gaze && player.health<health) petrified=.78f;
        }
    }
    surges.erase(std::remove_if(surges.begin(), surges.end(), [breathing](const Surge& surge) {
        return surge.age > surge.warning()+Surge::afterglow || (surge.kind==TerrainHazard::Fire && !breathing);
    }), surges.end());
}

void Battle::updatePickups(float dt) {
    fury=std::max(0.f,fury-dt);
    ward=std::max(0.f,ward-dt);
    powerNotice=std::max(0.f,powerNotice-dt);
    if (waveDrop) {
        const auto fallen=std::find_if(enemies.begin()+waveStart,enemies.end(),[](const Enemy& enemy) {
            return enemy.body.health<=0;
        });
        if (fallen!=enemies.end()) {
            waveDrop=false;
            const int dropIndex = node + wave - firstSiteWave + drakeIntercepted;
            pickups.push_back({fallen->body.position,static_cast<Power>(dropIndex%4)});
        }
    }
    if (node==finalNode && fightingSite()) {
        const auto& gorgon=enemies[waveStart].body;
        const float ratio=gorgon.health/gorgon.maxHealth;
        if (gorgon.health>0 && medusaPhase<=static_cast<int>(medusaPhaseThresholds.size())
            && ratio<medusaPhaseThresholds[medusaPhase-1]) {
            ++medusaPhase;
            nextSurge=std::min(nextSurge,time+.85f);
            const float x=player.position.x<480 ? 650.f : 285.f;
            pickups.push_back({{x,395},medusaPhase==2 ? Power::Vitality : Power::Fury});
            pickups.push_back({{x,270},medusaPhase==2 ? Power::Stamina : Power::Ward});
            events.push_back(Event::BossPhase);
        }
    }
    if (player.health<=0 || petrified>0) return;
    pickups.erase(std::remove_if(pickups.begin(),pickups.end(),[&](const Pickup& item) {
        if (length(item.position-player.position)>25) return false;
        if (!fieldCleared && ((item.kind==Power::Vitality && player.health>=player.maxHealth)
            || (item.kind==Power::Stamina && stamina>=100))) return false;
        switch (item.kind) {
        case Power::Vitality: player.health=std::min(player.maxHealth,player.health+28); break;
        case Power::Stamina: stamina=std::min(100.f,stamina+65); break;
        case Power::Fury: fury=7; break;
        case Power::Ward: ward=14; break;
        }
        lastPower=item.kind;
        powerNotice=1.6f;
        events.push_back(Event::Pickup);
        return true;
    }),pickups.end());
}

void Battle::update(float dt, const Input& input) {
    events.clear();
    if (!won && !lost) {
        if (input.dodge || input.heavy || input.light) {
            queued = input.dodge ? Command::Dodge : input.heavy ? Command::Heavy : Command::Light;
            commandTime = .16f;
            queuedMove = input.move;
        }
        if (input.flare) flareTime = .16f;
    }
    if (hitStop > 0) {
        hitStop -= dt;
        return;
    }
    updateEffects(dt);
    if (won || lost) {
        aftermath += dt;
        if (won) {
            player.timer += dt;
            player.gait += dt * 5;
            if (player.action != Action::Idle && player.timer >= .60f) action(player, Action::Idle);
        }
        return;
    }
    time += dt;
    petrified=std::max(0.f,petrified-dt);
    player.flash = std::max(0.f, player.flash - dt);
    player.cooldown = std::max(0.f, player.cooldown - dt);
    const auto animate = [&](Fighter& fighter, Vec before) {
        const float speed = fighter.action == Action::Idle ? length(fighter.position - before) / dt : 0;
        const float target = std::min(1.f, speed / 130.f);
        fighter.pace += (target - fighter.pace) * std::min(1.f, dt * 18.f);
        fighter.gait += dt * (5.f + 10.f * fighter.pace);
    };
    const Vec previousPlayer = player.position;
    updatePlayer(dt, input);
    commandTime = std::max(0.f, commandTime - dt);
    if (commandTime == 0) queued = Command::None;
    flareTime = std::max(0.f, flareTime - dt);
    riposte = std::max(0.f, riposte - dt);
    followTime = std::max(0.f, followTime - dt);
    animate(player, previousPlayer);
    for (auto& enemy : enemies) {
        enemy.body.flash = std::max(0.f, enemy.body.flash - dt);
        const Vec previous = enemy.body.position;
        updateEnemy(enemy, dt);
        animate(enemy.body, previous);
        if (enemy.body.health > 0 && enemy.body.action!=Action::Breathe && !airborne(enemy.body.action)) {
            const Vec gap = enemy.body.position - player.position;
            if (length(gap) < 27.f)
                enemy.body.position = arena(enemy.body.position + (length(gap) > .01f ? unit(gap) : Vec{1, 0}) * 7.f);
        }
    }
    if (enemies.size() - waveStart == 2) {
        auto& first = enemies[waveStart].body;
        auto& second = enemies[waveStart + 1].body;
        const Vec gap = first.position - second.position;
        if (first.health > 0 && second.health > 0 && length(gap) < 42.f) {
            const Vec shove = (length(gap) > .01f ? unit(gap) : Vec{0, 1}) * 5.f;
            first.position = arena(first.position + shove);
            second.position = arena(second.position - shove);
        }
    }
    const bool waveCleared = std::all_of(enemies.begin() + waveStart, enemies.end(), [](const Enemy& enemy) {
        return enemy.body.health <= 0;
    });
    if (!waveCleared) {
        updateSurges(dt);
    } else if (wave==totalWaves && !fieldCleared && player.health>0) {
        fieldCleared=true;
        surges.clear();
        petrified=0;
        if (courtKey) keyPickup=Vec{480,308};
        if (dropsWarpstone) warpstonePickup=enemies.back().body.position;
    }
    updatePickups(dt);
    lost = player.health <= 0;
    if (!lost && waveCleared && wave<totalWaves) {
        if (nextWave == 0) {
            nextWave = .94f;
            surges.clear();
            player.health = std::min(player.maxHealth, player.health + 10);
            stamina = std::min(100.f, stamina + 38);
            if (drakeIntercepted && wave==1) pickups.push_back({arena(player.position+Vec{28,0}),Power::Ward});
            events.push_back(Event::Warning);
        } else if ((nextWave -= dt) <= 0) {
            nextWave = 0;
            ++wave;
            deployWave();
            nextSurge = time + 2.8f;
        }
    } else if (!lost && fieldCleared) {
        if (keyPickup && length(player.position-*keyPickup)<=25.f) {
            keyPickup.reset();
            events.push_back(Event::Pickup);
        }
        if (warpstonePickup && length(player.position-*warpstonePickup)<=25.f) {
            warpstonePickup.reset();
            events.push_back(Event::Pickup);
        }
        won=collectiblesRemaining()==0;
    }
    if (won || lost) events.push_back(won ? Event::Win : Event::Loss);
}

static bool testFortification(const std::filesystem::path& path) {
    Expedition run;
    if (run.upgrade(Gear::Vitality) || run.maxHealth()!=100) return false;
    for (const int node : {1,4,2}) run.complete(node,100,2);
    if (!run.upgrade(Gear::Vitality) || run.vitalityRank!=1 || run.maxHealth()!=120
        || run.health!=120 || run.salvage!=1 || run.upgrade(Gear::Vitality)) return false;

    constexpr float step=1.f/120;
    const auto finishWave=[](Battle& battle) {
        for (auto& enemy : battle.enemies) enemy.body.health=0;
        for (int i=0;i<115;++i) battle.update(step,{});
    };
    const auto hunt=run.drake();
    Battle interception(hunt.site,run);
    if (!interception.drakeIntercepted || interception.totalWaves!=3
        || interception.enemies.front().type!=E::Drake) return false;
    finishWave(interception);
    if (interception.wave!=2 || interception.fightingSite() || interception.enemies.size()!=3
        || interception.enemies.back().type!=E::Wisp || interception.won) return false;
    finishWave(interception);
    if (interception.wave!=3 || !interception.fightingSite() || interception.enemies.size()!=4
        || interception.enemies.back().type!=E::Bulwark || interception.won) return false;

    run.complete(5,100,2);
    run.complete(floodgate,25,2);
    if (run.health!=120) return false;
    for (const int node : {9,12,10}) run.complete(node,85,2);
    if (run.health!=108 || !run.upgrade(Gear::Vitality) || run.vitalityRank!=2 || run.maxHealth()!=140
        || run.health!=128 || run.salvage!=3 || run.upgrade(Gear::Vitality)
        || !run.recover() || run.health!=140 || run.salvage!=1 || run.recover()) return false;
    Expedition reload;
    if (!save(path,run) || !load(path,reload) || reload.vitalityRank!=2
        || reload.health!=140 || reload.salvage!=1) return false;

    Battle relay(12,reload);
    if (relay.totalWaves!=4 || relay.player.health!=140 || relay.enemies.size()!=2
        || relay.enemies[0].type!=E::Bulwark || relay.enemies[1].type!=E::Raker || relay.fightingSite()) return false;
    relay.player.health=132;
    finishWave(relay);
    if (relay.player.health!=140 || relay.wave!=2 || relay.enemies.size()!=4 || !relay.pickups.empty()
        || relay.fightingSite() || relay.won) return false;
    finishWave(relay);
    if (!relay.fightingSite() || relay.wave!=3 || relay.enemies.size()!=6) return false;
    finishWave(relay);
    if (relay.wave!=4 || relay.enemies.size()!=7 || relay.won || relay.pickups.size()!=1
        || relay.pickups.front().kind!=Power::Vitality) return false;
    relay.player.health=115;
    relay.player.position=relay.pickups.front().position;
    relay.update(step,{});
    if (relay.player.health!=140 || !relay.pickups.empty()) return false;
    finishWave(relay);
    if (!relay.won) return false;

    Battle medusa(finalNode,reload);
    if (medusa.totalWaves!=3 || !medusa.pickups.empty()) return false;
    medusa.time=6;
    medusa.update(step,{});
    if (!medusa.surges.empty() || medusa.medusaPhase!=1) return false;
    finishWave(medusa);
    if (medusa.fightingSite() || !medusa.pickups.empty()) return false;
    finishWave(medusa);
    if (medusa.warpstonePickup || medusa.won || medusa.enemies.size()!=5 || medusa.medusaPhase!=1
        || medusa.enemies.back().type!=E::Medusa || medusa.pickups.size()!=1) return false;
    auto& gorgon=medusa.enemies.back().body;
    gorgon.health=250;
    medusa.time+=1;
    medusa.update(step,{});
    if (medusa.medusaPhase!=2
        || std::find(medusa.events.begin(),medusa.events.end(),Event::BossPhase)==medusa.events.end()) return false;
    medusa.time+=1;
    medusa.update(step,{});
    if (medusa.surges.empty() || medusa.surges.front().kind!=TerrainHazard::Gaze
        || length(medusa.surges.front().position-gorgon.position)>.01f
        || std::find(medusa.events.begin(),medusa.events.end(),Event::GazeWarning)==medusa.events.end()) return false;
    gorgon.health=0;
    medusa.update(step,{});
    if (!medusa.warpstonePickup || length(*medusa.warpstonePickup-gorgon.position)>.01f || medusa.won) return false;

    auto invalid=run;
    invalid.vitalityRank=3;
    if (!save(path,invalid) || load(path,reload)) return false;
    invalid=run;
    invalid.health=141;
    if (!save(path,invalid) || load(path,reload)) return false;
    invalid=run;
    invalid.salvage=4;
    return save(path,invalid) && !load(path,reload);
}

static bool testCasters(const std::filesystem::path& path) {
    constexpr float step=1.f/120;
    for (const auto character : {Character::Wizard,Character::Sorceress}) {
        const bool wizard=character==Character::Wizard;
        Expedition run, reloaded;
        run.character=character;
        for (const int node : {1,4,2,5,3}) run.complete(node,100,2);
        if (!run.upgrade(Gear::Blade) || !run.upgrade(Gear::Vitality)) return false;
        if (!save(path,run) || !load(path,reloaded) || reloaded.character!=character
            || reloaded.blade!=1 || reloaded.vitalityRank!=1) return false;

        Battle battle(1,reloaded);
        auto& front=battle.enemies[0].body;
        auto& flank=battle.enemies[1].body;
        front.position=battle.player.position+Vec{wizard ? 151.f : 64.f,0};
        flank.position=battle.player.position+Vec{wizard ? 160.f : -80.f,70};
        for (auto& enemy : battle.enemies) {
            enemy.body.health=enemy.body.maxHealth=200;
            enemy.body.action=Action::Breathe;
            enemy.body.timer=-10;
        }
        Input cast;
        cast.light=true;
        battle.update(step,cast);
        for (int i=0;i<80 && !battle.canLink();i++) battle.update(step,{});
        if (battle.chainHits!=1 || front.health!=(wizard ? 182.f : 179.f) || flank.health!=200) return false;
        for (int i=0;i<200 && battle.bestChain<3;i++) {
            Input follow;
            if (battle.canLink()) {
                follow.light=battle.chainHits==1;
                follow.heavy=battle.chainHits==2;
            }
            battle.update(step,follow);
        }
        if (battle.bestChain!=3 || front.health!=(wizard ? 120.f : 110.f)
            || flank.health!=(wizard ? 200.f : 156.f)) return false;

        Battle heavy(1,reloaded);
        heavy.enemies[0].body.position=heavy.player.position+Vec{wizard ? 207.f : 85.f,0};
        heavy.enemies[1].body.position=heavy.player.position+Vec{wizard ? 232.f : -85.f,0};
        for (auto& enemy : heavy.enemies) {
            enemy.body.action=Action::Breathe;
            enemy.body.timer=-10;
            enemy.body.health=200;
        }
        const Vec origin=heavy.player.position;
        Input forwardHeavy;
        forwardHeavy.move={1,0};
        forwardHeavy.heavy=true;
        heavy.update(step,forwardHeavy);
        if (heavy.player.action!=Action::Heavy) return false;
        for (int i=0;i<65;i++) heavy.update(step,{});
        for (const auto& enemy : heavy.enemies)
            if (enemy.body.health!=(wizard ? 167.f : 166.f)) return false;
        if (length(heavy.player.position-origin)>.01f || heavy.player.stainedBlade) return false;
    }
    return true;
}

static bool testVariants() {
    constexpr float step=1.f/120;
    Battle kiln(9,{});
    auto& charger=kiln.enemies[1].body;
    charger.position=kiln.player.position+Vec{132,0};
    charger.timer=1;
    kiln.update(step,{});
    if (charger.action!=Action::Windup || charger.warningReach<155) return false;

    Battle cathedral(20,{});
    auto& caller=cathedral.enemies.front();
    caller.body.position=cathedral.player.position+Vec{190,0};
    caller.nextCast=0;
    cathedral.update(step,{});
    if (caller.body.action!=Action::Breathe || cathedral.surges.size()!=1
        || cathedral.surges.front().kind!=TerrainHazard::Flood) return false;

    Battle terrace(28,{});
    auto& stalker=terrace.enemies[1].body;
    stalker.position=terrace.player.position+Vec{100,0};
    stalker.action=Action::Recover;
    terrace.update(step,{});
    if (stalker.position.x<375.7f) return false;

    Battle court(22,{});
    for (auto& enemy : court.enemies) enemy.body.action=Action::Dodge;
    court.time=5.2f;
    court.update(step,{});
    if (court.surges.size()!=1 || court.surges.front().drift.y==0) return false;
    const float start=court.surges.front().position.y;
    for (int i=0;i<80;i++) court.update(step,{});
    const float locked=court.surges.front().position.y;
    for (int i=0;i<22;i++) court.update(step,{});
    return std::abs(locked-start)>40 && std::abs(court.surges.front().position.y-locked)<.01f;
}

static bool testCombatOptions(const std::filesystem::path& directory) {
    const auto settings=directory/"test-settings.dat";
    {
        std::ofstream legacy(settings);
        legacy << "TIDEWARD-OPTIONS-1\n3 7 0 1 1\n";
    }
    Options preferences;
    if (!load(settings,preferences) || preferences.difficulty!=Difficulty::Standard || !preferences.vsync
        || preferences.integerScale || preferences.accessibleColors) return false;
    preferences.difficulty=Difficulty::Hard;
    preferences.vsync=false;
    preferences.integerScale=true;
    preferences.accessibleColors=true;
    Options reloaded;
    if (!save(settings,preferences) || !load(settings,reloaded) || reloaded.difficulty!=Difficulty::Hard
        || reloaded.vsync || !reloaded.integerScale || !reloaded.accessibleColors) return false;

    constexpr float step=1.f/120;
    for (const auto difficulty : {Difficulty::Story,Difficulty::Standard,Difficulty::Hard}) {
        Battle battle(1,{},difficulty);
        battle.surges.push_back({battle.player.position,.917f,45.f,TerrainHazard::Flood});
        battle.update(step,{});
        const float damage=difficulty==Difficulty::Story ? 12.75f : difficulty==Difficulty::Hard ? 20.4f : 17.f;
        if (std::abs(battle.damageTaken-damage)>.001f) return false;
    }

    const auto checkpoint=directory/"test-technique.dat";
    {
        std::ofstream previous(checkpoint);
        previous << "TIDEWARD-7\n1 100 0 2 0 0 0 0 0 2 0 0\n";
    }
    Expedition run;
    if (!load(checkpoint,run) || run.character!=Character::Wizard || run.technique!=Technique::Balanced) return false;
    for (const auto technique : {Technique::Balanced,Technique::Flow,Technique::Breaker}) {
        if (run.technique!=technique) return false;
        Expedition back;
        if (!save(checkpoint,run) || !load(checkpoint,back) || back.technique!=technique) return false;
        Battle battle(1,back);
        auto& target=battle.enemies.front().body;
        target.position=battle.player.position+Vec{100,0};
        target.health=target.maxHealth=120;
        target.action=Action::Breathe;
        target.timer=-10;
        Input input;
        input.light=true;
        battle.update(step,input);
        for (int i=0;i<60 && !battle.canLink();++i) battle.update(step,{});
        if (!battle.canLink()) return false;
        for (int i=0;i<60 && battle.player.timer<.23f;++i) battle.update(step,{});
        const float before=battle.stamina;
        input={};
        input.heavy=true;
        battle.update(step,input);
        const float price=technique==Technique::Flow ? 16.f : technique==Technique::Breaker ? 30.f : 24.f;
        if (battle.player.action!=Action::Finisher || battle.stamina!=before-price) return false;
        for (int i=0;i<45;++i) battle.update(step,{});
        const float remaining=technique==Technique::Flow ? 106.f-34.f*.78f : 72.f;
        if (std::abs(target.health-remaining)>.001f) return false;
        run.cycleTechnique();
    }
    return run.technique==Technique::Balanced;
}

bool selfTest(const std::filesystem::path& directory) {
    if (!testVariants() || !testCombatOptions(directory)) return false;
    Expedition run;
    if (!run.reachable(1) || run.reachable(4) || run.reachable(floodgate)) return false;
    run.complete(1, 37, 1);
    if (!run.reachable(4) || !run.recover() || run.health != 98 || run.salvage != 0) return false;
    run.complete(4, 52, 1);
    if (run.tokens(0) != 1 || !run.highTide() || run.reachable(floodgate)) return false;
    run.complete(2, 73, 1);
    run.complete(5, 68, 0);
    if (run.tokens(0) != 2 || run.highTide() || !run.reachable(floodgate)) return false;

    Battle duel(1, run);
    duel.enemies[0].body.position = {346, 348};
    for (int swing = 0; swing < 2; ++swing) {
        if (swing == 1) duel.enemies[0].body.position = duel.player.position + Vec{61, 0};
        Input input;
        input.heavy = true;
        duel.update(1.f / 120, input);
        for (int i = 0; i < 80; ++i) duel.update(1.f / 120, {});
    }
    if (!duel.won || duel.lost || duel.enemies[0].body.death != Death::Cleave
        || !duel.player.stainedBlade || duel.stains.empty()) return false;
    for (int i = 0; i < 100; ++i) duel.update(1.f / 120, {});
    if (duel.enemies[0].body.fall < .43f || duel.aftermath < .70f
        || std::none_of(duel.particles.begin(), duel.particles.end(), [](const Particle& part) {
            return part.kind == Debris::Head && part.lift <= 0;
        })) return false;

    Battle guard(1, run);
    guard.enemies[0].body.position = guard.player.position + Vec{36, 0};
    guard.enemies[0].body.aim = {-1, 0};
    guard.enemies[0].body.action = Action::Windup;
    guard.enemies[0].body.timer = .426f;
    Input input;
    input.guard = true;
    const float healthBefore = guard.player.health;
    guard.update(1.f / 120, input);
    if (guard.enemies[0].body.action != Action::Stagger || guard.player.health != healthBefore || !guard.stains.empty()
        || guard.parries != 1 || guard.riposte <= 0 || guard.player.shieldRaise != 1 || guard.player.shieldImpact != 1
        || std::find(guard.events.begin(), guard.events.end(), Event::Parry) == guard.events.end()) return false;
    Input counter;
    counter.light = true;
    guard.update(1.f / 120, counter);
    if (!guard.player.charged || guard.riposte != 0) return false;
    bool landed = false;
    for (int i = 0; i < 38; ++i) {
        guard.update(1.f / 120, {});
        landed = landed || std::find(guard.events.begin(), guard.events.end(), Event::Riposte) != guard.events.end();
    }
    if (!landed || guard.enemies[0].body.health != 11.f) return false;
    guard.player.health = 0;
    guard.update(1.f / 120, {});
    if (!guard.lost || guard.won) return false;

    Battle block(1, {});
    for (int i=0;i<30;++i) block.update(1.f/120,input);
    auto& attacker=block.enemies.front().body;
    attacker.position=block.player.position+Vec{36,0};
    attacker.aim={-1,0};
    attacker.action=Action::Windup;
    attacker.timer=.426f;
    if (block.player.shieldRaise!=1 || block.player.shieldImpact!=0) return false;
    block.update(1.f/120,input);
    if (block.player.health!=100 || block.stamina>=100 || block.parries!=0 || block.player.shieldImpact!=1
        || std::find(block.events.begin(),block.events.end(),Event::Block)==block.events.end()) return false;
    for (int i=0;i<24;++i) block.update(1.f/120,{});
    if (block.player.shieldRaise!=0 || block.player.shieldImpact!=0) return false;

    Battle buffer(1, {});
    buffer.player.action = Action::Heavy;
    buffer.player.timer = .51f;
    Input dodge;
    dodge.dodge = true;
    buffer.update(1.f / 120, dodge);
    for (int i = 0; i < 12; ++i) buffer.update(1.f / 120, {});
    if (buffer.player.action != Action::Dodge || buffer.stamina > 77) return false;

    Battle chain(1, {});
    auto& dummy=chain.enemies.front().body;
    dummy.position=chain.player.position+Vec{57,0};
    dummy.health=dummy.maxHealth=100;
    dummy.action=Action::Recover;
    const auto link=[&](bool heavy,int expected) {
        Input press;
        press.heavy=heavy;
        press.light=!heavy;
        chain.update(1.f/120,press);
        for (int i=0;i<100 && chain.bestChain<expected;++i) chain.update(1.f/120,{});
        return chain.bestChain==expected;
    };
    if (!link(false,1) || !link(false,2) || !link(true,3) || dummy.health!=27) return false;
    Battle reach(1, {});
    Input thrust;
    thrust.move={1,0};
    thrust.heavy=true;
    reach.update(1.f/120,thrust);
    if (reach.player.action!=Action::Lunge) return false;
    Battle miss(1, {});
    Input jab;
    jab.light=true;
    miss.update(1.f/120,jab);
    for (int i=0;i<42;++i) miss.update(1.f/120,{});
    miss.update(1.f/120,jab);
    if (miss.player.action!=Action::Light || miss.canLink() || miss.bestChain!=0) return false;

    Battle lateHit(1,{});
    auto& lateTarget=lateHit.enemies.front().body;
    lateTarget.action=Action::Recover;
    lateTarget.health=lateTarget.maxHealth=100;
    Input heavy;
    heavy.heavy=true;
    lateHit.update(1.f/120,heavy);
    for (int i=0;i<34;i++) lateHit.update(1.f/120,{});
    if (lateTarget.health!=100) return false;
    lateTarget.position=lateHit.player.position+Vec{65,0};
    for (int i=0;i<32;i++) lateHit.update(1.f/120,{});
    if (lateTarget.health!=71 || lateHit.bestChain!=1) return false;

    Expedition drakeRun;
    for (const int node : {1,4,2}) drakeRun.complete(node,100,2);
    const auto hunt=drakeRun.drake();
    if (!hunt.hunting || hunt.site<0) return false;
    Battle interception(hunt.site,drakeRun);
    if (!interception.drakeIntercepted || interception.totalWaves<2
        || interception.enemies.front().type!=E::Drake) return false;
    constexpr float step=1.f/120;
    Expedition upgraded=drakeRun;
    upgraded.blade=maxUpgradeRank;
    upgraded.coat=maxUpgradeRank;
    upgraded.vitalityRank=maxUpgradeRank;
    upgraded.health=upgraded.maxHealth();
    Battle trade(hunt.site,upgraded);
    for (int i=0;i<120*40 && !trade.lost && trade.enemies.front().body.health>0;++i) {
        Input rush;
        const Vec gap=trade.enemies.front().body.position-trade.player.position;
        if (length(gap)>84) rush.move=unit(gap);
        else rush.heavy=trade.player.action==Action::Idle;
        trade.update(step,rush);
    }
    if (!trade.lost || trade.enemies.front().body.health<=0) return false;

    Battle followup=interception;
    auto& wounded=followup.enemies.front();
    wounded.body.position=followup.player.position+Vec{70,0};
    wounded.body.health=wounded.body.maxHealth*.45f;
    wounded.body.action=Action::Strike;
    wounded.body.timer=.16f;
    wounded.dive.count=1;
    wounded.pouncing=true;
    followup.update(step,{});
    if (wounded.body.action!=Action::Windup || wounded.pouncing || wounded.body.warningCone>=0
        || std::find(followup.events.begin(),followup.events.end(),Event::Warning)==followup.events.end()) return false;

    Battle diveTest=interception;
    auto& dragon=diveTest.enemies.front();
    if (dragon.body.maxHealth!=240) return false;
    diveTest.flares=0;
    dragon.body.health=160;
    Input move;
    move.move={1,0};
    for (int i=0;i<100 && dragon.body.action!=Action::Dive;++i) diveTest.update(step,move);
    if (dragon.body.action!=Action::Dive || dragon.dive.count!=1
        || length(dragon.body.position-diveTest.player.position)>.01f
        || std::find(diveTest.events.begin(),diveTest.events.end(),Event::DrakeDive)==diveTest.events.end()) return false;
    const Vec landing=dragon.body.position;
    Battle exposed=diveTest;
    for (int i=0;i<100;++i) {
        diveTest.update(step,move);
        exposed.update(step,{});
    }
    if (diveTest.damageTaken!=0 || exposed.damageTaken!=31 || dragon.body.action!=Action::Landed
        || length(dragon.body.position-landing)>.01f) return false;
    dragon.body.health=80;
    for (int i=0;i<100;++i) diveTest.update(step,{});
    if (dragon.body.action!=Action::Landed || dragon.dive.count!=1
        || length(dragon.body.position-landing)<100) return false;
    for (int i=0;i<240 && dragon.dive.count==1;++i) diveTest.update(step,{});
    if (dragon.dive.count!=2 || dragon.body.action!=Action::Takeoff) return false;
    for (int i=0;i<480 && interception.surges.empty();i++) interception.update(step,{});
    if (interception.surges.size()!=1 || interception.surges.front().kind!=TerrainHazard::Fire
        || interception.enemies.front().body.action!=Action::Breathe
        || std::find(interception.events.begin(),interception.events.end(),Event::DrakeBreath)==interception.events.end()) return false;
    const Surge breath=interception.surges.front();
    const Vec side{-breath.aim.y,breath.aim.x};
    interception.player.position=breath.position+breath.aim*105;
    const float vitality=interception.player.health;
    Battle sidestep=interception;
    sidestep.player.position+=side*(breath.radius+12);
    Battle interrupted=interception;
    Input flare;
    flare.flare=true;
    interrupted.update(step,flare);
    if (!interrupted.surges.empty() || interrupted.enemies.front().body.action!=Action::Stagger) return false;
    for (int i=0;i<120;i++) {
        interception.update(step,{});
        sidestep.update(step,{});
    }
    if (interception.player.health!=vitality-23 || sidestep.player.health!=vitality
        || length(sidestep.enemies.front().body.position-breath.position)>.01f
        || length(sidestep.enemies.front().body.aim-breath.aim)>.01f) return false;
    interception.enemies.front().body.health=0;
    interception.player.position={854,348};
    for (int i=0;i<150;++i) interception.update(1.f/120,{});
    if (interception.won || interception.wave!=2 || interception.waveStart!=1 || interception.ward<=0) return false;
    const int priorSalvage=drakeRun.salvage;
    drakeRun.complete(hunt.site,100,2,true);
    if (!drakeRun.drakeDrivenOff || drakeRun.drake().site!=-1 || drakeRun.salvage!=priorSalvage+5
        || drakeRun.lastSite!=hunt.site) return false;

    const auto path = directory / "test-expedition.dat";
    if (!testFortification(path) || !testCasters(path)) return false;
    {
        std::ofstream legacy(path);
        legacy << "TIDEWARD-1\n311 48 8 0 5\n";
    }
    Expedition reload;
    if (!load(path, reload) || !reload.done(floodgate) || reload.done(finalNode)
        || reload.health != 48 || reload.crossings != 5 || reload.activeRegion() != 1
        || !reload.reachable(9) || reload.reachable(18)) return false;
    run = reload;
    {
        std::ofstream previous(path);
        previous << "TIDEWARD-2\n23 78 1 2 3 1 0\n";
    }
    if (!load(path,reload) || reload.blade!=1 || reload.health!=78 || reload.lastSite!=4
        || reload.drakeDrivenOff || !reload.drake().hunting || reload.drake().site<0) return false;
    {
        std::ofstream previous(path);
        previous << "TIDEWARD-3\n23 78 1 2 3 1 0 2 0\n";
    }
    reload.character=Character::WarPrincess;
    if (!load(path,reload) || reload.character!=Character::Knight || reload.lastSite!=2) return false;
    {
        std::ofstream invalid(path);
        invalid << "TIDEWARD-4\n1 100 0 2 0 0 0 0 0 2\n";
    }
    if (load(path,reload)) return false;
    {
        std::ofstream previous(path);
        previous << "TIDEWARD-6\n23 78 1 2 3 1 0 2 0 1 0 0\n";
    }
    if (!load(path,reload) || reload.character!=Character::WarPrincess || reload.vitalityRank!=0) return false;
    {
        std::ofstream invalid(path);
        invalid << "TIDEWARD-7\n1 100 0 2 0 0 0 0 0 4 0 0\n";
    }
    if (load(path,reload)) return false;
    {
        std::ofstream invalid(path);
        invalid << "TIDEWARD-5\n1 100 0 2 0 0 0 0 0 0 1\n";
    }
    if (load(path,reload) || Expedition{}.deliverWarpstone()) return false;
    {
        std::ofstream previous(path);
        previous << "TIDEWARD-5\n23 78 1 2 3 1 0 2 0 1 0\n";
    }
    reload.vitalityRank=2;
    if (!load(path,reload) || reload.vitalityRank!=0 || reload.maxHealth()!=100 || reload.health!=78
        || reload.character!=Character::WarPrincess) return false;
    run.character=Character::WarPrincess;
    if (!run.upgrade(Gear::Blade) || run.upgrade(Gear::Coat)) return false;
    for (const int node : {9,12,10,13,16,17,18,21,19,22,25,26}) {
        if (!run.reachable(node)) return false;
        run.complete(node, 25, 0);
    }
    if (!save(path, run) || !load(path, reload) || !reload.done(tideheart) || reload.done(finalNode)
        || reload.activeRegion()!=3 || !reload.reachable(27) || reload.reachable(finalNode)
        || reload.character!=Character::WarPrincess) return false;
    for (const int node : {27,30,28,31,34,mirrorWarden}) {
        if (!run.reachable(node)) return false;
        run.complete(node,25,0);
    }
    if (!run.regionalBossesDefeated() || run.courtKeyCount()!=0 || run.reachable(finalNode)) return false;
    Expedition oldVictory=run;
    oldVictory.cleared|=std::uint64_t{1}<<finalNode;
    ++oldVictory.crossings;
    oldVictory.lastSite=finalNode;
    {
        std::ofstream previous(path);
        previous << "TIDEWARD-4\n" << oldVictory.cleared << ' ' << oldVictory.health << ' '
                 << oldVictory.salvage << ' ' << oldVictory.flares << ' ' << oldVictory.crossings << ' '
                 << oldVictory.blade << ' ' << oldVictory.coat << ' ' << oldVictory.lastSite << ' '
                 << oldVictory.drakeDrivenOff << ' ' << static_cast<int>(oldVictory.character) << '\n';
    }
    if (!load(path,reload) || !reload.warpstoneDelivered || reload.carryingWarpstone()
        || reload.courtKeyCount()!=0 || reload.character!=Character::WarPrincess) return false;
    if (!save(path,reload) || !load(path,reload) || !reload.warpstoneDelivered) return false;

    for (const int node : {3,6,7,15,24,33}) {
        if (!run.reachable(node) || run.reachable(finalNode)) return false;
        run.complete(node,25,0);
    }
    if (run.courtKeyCount()!=regionCount || !run.reachable(finalNode)) return false;
    Expedition beforeWarden=run;
    beforeWarden.cleared&=~(std::uint64_t{1}<<mirrorWarden);
    if (beforeWarden.reachable(finalNode)) return false;
    run.complete(finalNode,25,0);

    Battle keyBattle(courtKeys.front().site,{});
    for (auto& enemy : keyBattle.enemies) enemy.body.health=0;
    keyBattle.pickups.push_back({{370,389},Power::Vitality});
    keyBattle.pickups.push_back({{535,382},Power::Stamina});
    keyBattle.surges.push_back({keyBattle.player.position,.916f,50,TerrainHazard::Flood});
    keyBattle.petrified=.2f;
    keyBattle.update(step,{});
    if (!keyBattle.keyPickup || !keyBattle.collecting() || keyBattle.collectiblesRemaining()!=4
        || keyBattle.won || !keyBattle.surges.empty() || keyBattle.petrified>0 || keyBattle.player.health!=100) return false;
    keyBattle.player.position=*keyBattle.keyPickup;
    keyBattle.update(step,{});
    if (keyBattle.keyPickup || keyBattle.won || keyBattle.collectiblesRemaining()!=3
        || std::find(keyBattle.events.begin(),keyBattle.events.end(),Event::Pickup)==keyBattle.events.end()) return false;
    for (int i=0;i<120;i++) keyBattle.update(step,{});
    if (keyBattle.won || keyBattle.aftermath!=0 || !keyBattle.collecting()) return false;
    for (std::size_t count=keyBattle.collectiblesRemaining();count>0;--count) {
        keyBattle.player.position=keyBattle.pickups.front().position;
        keyBattle.update(step,{});
        if (keyBattle.collectiblesRemaining()!=count-1 || keyBattle.won!=(count==1)) return false;
    }
    if (keyBattle.player.health!=100 || keyBattle.stamina!=100
        || std::find(keyBattle.events.begin(),keyBattle.events.end(),Event::Win)==keyBattle.events.end()) return false;
    Battle keyReplay(courtKeys.front().site,run);
    for (auto& enemy : keyReplay.enemies) enemy.body.health=0;
    keyReplay.update(step,{});
    if (keyReplay.keyPickup || keyReplay.won || keyReplay.pickups.size()!=1) return false;
    keyReplay.player.position=keyReplay.pickups.front().position;
    keyReplay.update(step,{});
    if (!keyReplay.won || keyReplay.collectiblesRemaining()!=0) return false;

    Battle drops(4, {});
    auto& fallen=drops.enemies.back().body;
    fallen.health=0;
    drops.update(1.f/120,{});
    drops.update(1.f/120,{});
    if (drops.pickups.size()!=1 || length(drops.pickups.front().position-fallen.position)>.01f) return false;

    Battle gorgon(finalNode, {});
    gorgon.player.health=50;
    gorgon.stamina=20;
    for (Power power : {Power::Vitality,Power::Stamina,Power::Fury,Power::Ward})
        gorgon.pickups.push_back({gorgon.player.position,power});
    gorgon.update(1.f/120,{});
    if (gorgon.player.health!=78 || gorgon.stamina<85 || gorgon.fury<=0 || gorgon.ward<=0) return false;
    const Surge gaze{gorgon.player.position-Vec{85,0},.958f,38,TerrainHazard::Gaze,false,{1,0}};
    gorgon.surges.push_back(gaze);
    gorgon.update(1.f/120,{});
    if (gorgon.ward!=0 || gorgon.player.health!=78 || gorgon.petrified!=0) return false;
    gorgon.player.cooldown=0;
    gorgon.surges.push_back(gaze);
    gorgon.enemies.front().body.health=100;
    for (int i=0;i<12;++i) gorgon.update(1.f/120,{});
    if (gorgon.player.health!=49 || gorgon.petrified<=0 || gorgon.medusaPhase!=3) return false;

    Battle warpstoneBattle(finalNode,{});
    auto& medusa=warpstoneBattle.enemies.front().body;
    warpstoneBattle.player.position=warpstoneBattle.pickups.front().position;
    warpstoneBattle.update(step,{});
    if (warpstoneBattle.warpstonePickup || !warpstoneBattle.pickups.empty()) return false;
    medusa.health=0;
    warpstoneBattle.update(step,{});
    if (!warpstoneBattle.warpstonePickup || length(*warpstoneBattle.warpstonePickup-medusa.position)>.01f
        || !warpstoneBattle.collecting() || warpstoneBattle.won) return false;
    warpstoneBattle.player.position=*warpstoneBattle.warpstonePickup;
    warpstoneBattle.update(step,{});
    if (warpstoneBattle.warpstonePickup || !warpstoneBattle.won) return false;
    Battle medusaReplay(finalNode,run);
    medusaReplay.enemies.front().body.health=0;
    medusaReplay.player.position=medusaReplay.pickups.front().position;
    medusaReplay.update(step,{});
    if (medusaReplay.warpstonePickup || !medusaReplay.won) return false;

    if (!save(path,run) || !load(path,reload) || !reload.carryingWarpstone()
        || !reload.deliverWarpstone() || reload.carryingWarpstone() || reload.deliverWarpstone()) return false;
    const bool ok = save(path, reload) && load(path, reload) && reload.warpstoneDelivered && reload.courtKeyCount()==regionCount
        && reload.health == 48 && reload.crossings == 30 && reload.flares == 1
        && reload.blade == 1 && reload.coat == 0;
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    return ok;
}

}
