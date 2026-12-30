#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace tideward {

struct Vec {
    float x = 0, y = 0;
    Vec operator+(Vec other) const { return {x + other.x, y + other.y}; }
    Vec operator-(Vec other) const { return {x - other.x, y - other.y}; }
    Vec operator*(float factor) const { return {x * factor, y * factor}; }
    Vec& operator+=(Vec other) { return *this = *this + other; }
};

float length(Vec value);
Vec unit(Vec value);

constexpr int simulationHz = 120;
constexpr int nodeCount = 37;
constexpr int regionCount = 4;
constexpr int floodgate = 8;
constexpr int tideheart = 26;
constexpr int mirrorWarden = 35;
constexpr int finalNode = nodeCount - 1;
constexpr std::array medusaPhaseThresholds{.65f,.30f};
// Lantern is a chart destination with no battle or cleared bit.
constexpr int lanternNode = nodeCount;
enum class Kind { Harbor, Skirmish, Relay, Cache, Boss, Gauntlet, Lantern };
constexpr int maxFlares=3;
constexpr int salvageReward(Kind kind) { return kind==Kind::Cache ? 4 : 2; }
enum class EnemyType { Raker, Bulwark, Wisp, Drowned, Regent, Tideheart, Medusa, Drake, Charger, Stalker, Caller };
enum class TerrainHazard { None, Flood, Cinders, Current, Gaze, Fire };
enum class SiteModifier { None, Mist, Swift, DriftingCurrent };
enum class Power { Vitality, Stamina, Fury, Ward };
enum class Gear { Blade, Coat, Vitality };
enum class Difficulty { Story, Standard, Hard };

struct DifficultyProfile {
    float enemyHealth, windup, attackCooldown;
    int simultaneousAttackers;
    float incomingDamage, parryWindow;
};

constexpr std::array difficultyProfiles{
    DifficultyProfile{.88f,1.22f,1.25f,1,.75f,.27f},
    DifficultyProfile{1.f,1.f,1.f,2,1.f,.18f},
    DifficultyProfile{1.15f,.84f,.84f,2,1.20f,.13f}
};
enum class Technique { Balanced, Flow, Breaker };
constexpr std::array difficultyNames{"STORY","STANDARD","HARD"};
constexpr std::array techniqueNames{"BALANCED","FLOW","BREAKER"};
constexpr std::array techniqueDescriptions{"STANDARD COMBO FINISHER","CHEAPER, LIGHTER FINISHER","COSTLIER GUARD-BREAKING FINISHER"};
constexpr int baseVitality = 100;
constexpr int vitalityPerRank = 20;
constexpr int fortifyWaveSize = 2;
constexpr int maxUpgradeRank = 2;
enum class Character { Knight = 0, WarPrincess = 1, Wizard = 2, Sorceress = 3 };
constexpr std::array playableCharacters{Character::Knight, Character::WarPrincess, Character::Wizard, Character::Sorceress};
constexpr bool castsSpells(Character character) {
    return character==Character::Wizard || character==Character::Sorceress;
}
enum class Action { Idle, Light, Heavy, Dodge, Stagger, Windup, Strike, Recover, Crosscut, Finisher, Lunge, Breathe, Takeoff, Dive, Landed,
                    Thrust, Rise, Sweep, Parting, Upheaval, Hammerfall, Whirl };
enum class Event {
    Swing, Dodge, Hit, Hurt, Parry, Block, Warning, Flare, Win, Loss, Select,
    HeavyHit, Finish, BodyFall, Riposte, Chain, Pickup, Frost, Lightning, Flame, FireRing,
    PrincessSwing, Jab, Uplift, Scythe, Quake, FloodWarning, CinderWarning, CurrentWarning, GazeWarning, WardenWarning,
    DrakeBreath, DrakeDive, DrakeLanding, DrakeFire, BossPhase, Count
};
enum class Death { Fall, Cleave, Burn, Freeze };
enum class Debris { Blood, Gore, Head, Spark, Brine, Shell, Dust };

// How a body takes a blow: thrown back, jolted, lifted off its feet, tripped, or driven into the floor.
enum class Blow { Reel, Jolt, Launch, Trip, Slam };

struct Attack {
    float impact, activeEnd, recovery, follow, cost, reach, damage, upgrade, cone, advance;
    bool heavy;
    float laneWidth = 0;
    // A blast goes off around one spot, no further ahead than the reach, instead of sweeping out from the hero.
    float blast = 0;
    float knockback = 14, stagger = .40f;
    Blow blow = Blow::Reel;
};

const Attack* attackProfile(Action action, Character character = Character::Knight);

// The direction held with an attack button, as the hero sees it. Forward is toward a foe and Back is away
// from one. Up and Down are the way they look on screen.
enum class Toward { Neutral, Forward, Up, Down, Back };
constexpr std::array directions{Toward::Neutral, Toward::Forward, Toward::Up, Toward::Down, Toward::Back};

// Every direction has a strike of its own on both buttons.
constexpr Action strikeFor(Toward way, bool heavy) {
    switch (way) {
    case Toward::Forward: return heavy ? Action::Lunge : Action::Thrust;
    case Toward::Up: return heavy ? Action::Upheaval : Action::Rise;
    case Toward::Down: return heavy ? Action::Hammerfall : Action::Sweep;
    case Toward::Back: return heavy ? Action::Whirl : Action::Parting;
    case Toward::Neutral: break;
    }
    return heavy ? Action::Heavy : Action::Light;
}

// The direction that calls for a strike, or none if it needs none.
constexpr Toward directionOf(Action action) {
    switch (action) {
    case Action::Thrust: case Action::Lunge: return Toward::Forward;
    case Action::Rise: case Action::Upheaval: return Toward::Up;
    case Action::Sweep: case Action::Hammerfall: return Toward::Down;
    case Action::Parting: case Action::Whirl: return Toward::Back;
    default: return Toward::Neutral;
    }
}

// A light strike that lands can be followed up. The second blow of a chain is a Crosscut.
constexpr bool opensChain(Action action) {
    return action==Action::Light || action==Action::Thrust || action==Action::Rise || action==Action::Sweep
        || action==Action::Parting;
}

const char* strikeName(Action action, Character character);

struct Site {
    const char* name;
    const char* description;
    const char* reward;
    Kind kind;
    Vec chart;
    std::array<EnemyType, 2> enemies;
    int count;
    int theme;
    int region = 0;
    std::array<EnemyType, 2> reinforcements{};
    int reinforcementCount = 0;
    TerrainHazard hazard = TerrainHazard::None;
    SiteModifier modifier = SiteModifier::None;
};

struct Region {
    const char* name;
    const char* tab;
    const char* tokens;
    const char* objective;
    const char* arrival;
    int first, last;
    int mapEnd() const { return last==mirrorWarden ? finalNode : last; }
    int mapSiteCount() const { return mapEnd()-first+1+(first==0); }
    int mapSite(int offset) const { return first+offset<=mapEnd() ? first+offset : lanternNode; }
};

extern const std::array<Site, nodeCount+1> sites;
extern const std::array<Region, regionCount> regions;
extern const std::array<std::array<int, 2>, 47> routes;

struct CourtKey {
    int site;
    const char* name;
};

extern const std::array<CourtKey, regionCount> courtKeys;
const CourtKey* courtKeyAt(int site);

struct DrakeTrail {
    int site = -1;
    bool hunting = false;
};

enum class Boon { Undertow, SecondWind, Bloodtide, Slipstream, EmberEdge, Tidecaller,
                  BulwarkOath, Riptide, Surefoot, DeepBreath, Count };
struct BoonInfo { const char* name; const char* effect; };
constexpr std::array<BoonInfo,static_cast<std::size_t>(Boon::Count)> boons{{
    {"UNDERTOW","PARRIES PUSH BACK NEARBY ENEMIES."},
    {"SECOND WIND","SURVIVE ONE LETHAL HIT PER BATTLE WITH 1 VITALITY."},
    {"BLOODTIDE","EACH KILL RESTORES 3 VITALITY."},
    {"SLIPSTREAM","DODGES COST 25% LESS STAMINA."},
    {"EMBER EDGE","FINISHERS IGNITE ENEMIES FOR A SHORT BURN."},
    {"TIDECALLER","GAIN A FLARE EVERY THREE EXPEDITION WINS."},
    {"BULWARK OATH","GUARDED HITS COST 25% LESS STAMINA."},
    {"RIPTIDE","RIPOSTES LAST LONGER AND HIT HARDER."},
    {"SUREFOOT","MOVE 8% FASTER OUTSIDE OF ATTACKS."},
    {"DEEP BREATH","REGAIN 8% MORE STAMINA WHILE UNGUARDED."}
}};
constexpr std::uint16_t boonBit(Boon boon) { return std::uint16_t{1}<<static_cast<unsigned>(boon); }
constexpr auto allBoons=boonBit(Boon::Count)-1;
constexpr int boonOfferCount=3;

struct ExpeditionStats {
    std::uint64_t defeats = 0, parries = 0, ripostes = 0, executions = 0, flaresUsed = 0, playTicks = 0;
};

struct Expedition {
    std::uint64_t cleared = 1;
    int health = baseVitality;
    int salvage = 0;
    int flares = 2;
    int crossings = 0;
    int blade = 0, coat = 0, vitalityRank = 0;
    int lastSite = 0;
    bool drakeDrivenOff = false;
    Character character = Character::Knight;
    bool warpstoneDelivered = false;
    Technique technique = Technique::Balanced;
    std::uint32_t boonSeed = 0;
    std::uint16_t boonMask = 0;
    int tidecallerWins = 0;
    ExpeditionStats stats;

    bool hasBoon(Boon boon) const { return (boonMask & boonBit(boon))!=0; }
    int ownedBoons() const;
    int clearedBosses() const;
    int pendingBoonRegion() const;
    std::array<Boon,boonOfferCount> boonOffers() const;
    bool chooseBoon(Boon boon);

    bool done(int node) const;
    bool carryingWarpstone() const { return done(finalNode) && !warpstoneDelivered; }
    bool deliverWarpstone();
    bool reachable(int node) const;
    bool regionalBossesDefeated() const;
    int courtKeyCount() const;
    int tokens(int region) const;
    int activeRegion() const;
    int maxHealth() const { return baseVitality + vitalityRank * vitalityPerRank; }
    int rank(Gear gear) const;
    int price(Gear gear) const { return 5 + rank(gear) * 3; }
    bool upgrade(Gear gear);
    void cycleTechnique();
    bool highTide() const { return crossings % 4 >= 2; }
    bool recover();
    DrakeTrail drake() const;
    void complete(int node, int remainingHealth, int remainingFlares, bool droveOffDrake=false);
};

bool load(const std::filesystem::path& path, Expedition& result);
bool save(const std::filesystem::path& path, const Expedition& expedition);

struct Input {
    Vec move;
    bool light = false, heavy = false, dodge = false, guard = false, flare = false;
};

struct Fighter {
    static constexpr float impactFlashDuration = .045f, burstDuration = .19f;
    // The part of a stagger that a launched body spends in the air.
    static constexpr float airtime = .58f;
    Vec position, facing{1, 0}, aim{1, 0}, recoil;
    // How far the drawn body still trails its position after being knocked aside. It is cosmetic.
    Vec slide;
    float health = 100, maxHealth = 100;
    Action action = Action::Idle, previousAction = Action::Idle;
    float timer = 0, guard = 0, flash = 0, cooldown = 0;
    float gait = 0, walkPhase = 0, pace = 0, fall = 0, windup = 0;
    float warningReach = 72, warningCone = .38f;
    float shieldRaise = 0, shieldImpact = 0;
    float impactFlash = 0;
    float burst = 0;
    // The last blow taken and how long it leaves an enemy reeling.
    Blow blow = Blow::Reel;
    float stun = .40f;
    int wounds = 0;
    bool stainedBlade = false;
    bool charged = false;
    Death death = Death::Fall;
    // A combo finisher kill records which of the hero's two executions to play; 0 is none.
    // It is cosmetic: the renderer stages the execution from the fall clock.
    std::uint8_t execution = 0;
};

struct DrakeDive {
    static constexpr float tracking = .65f, warning = .75f, radius = 54.f;
    static constexpr float recovery = 1.f, leapBack = .48f, retreatDistance = 180.f;
    Vec launch, retreat;
    int count = 0;
    float readyAt = 0;
};

inline bool airborne(Action action) { return action==Action::Takeoff || action==Action::Dive; }

struct Enemy {
    Fighter body;
    EnemyType type{};
    float phase = 0;
    int lunges = 0;
    bool pouncing = false, countering = false;
    float nextCast = 0, burn = 0;
    DrakeDive dive;
};

struct Surge {
    static constexpr float fireWarning = .92f;
    static constexpr float afterglow = .44f;

    Vec position;
    float age = 0;
    float radius = 0;
    TerrainHazard kind = TerrainHazard::Flood;
    bool vertical = false;
    Vec aim{};
    Vec drift{};
    float gap(Vec point) const;
    bool beam() const { return kind==TerrainHazard::Gaze || kind==TerrainHazard::Fire; }
    float warning() const {
        if (kind==TerrainHazard::Fire) return fireWarning;
        return kind==TerrainHazard::Cinders ? 1.04f : kind==TerrainHazard::Gaze ? .96f : .92f;
    }
};

struct Pickup {
    Vec position;
    Power kind;
};

struct Particle {
    Vec position, velocity;
    float lift, rise, size, age, lifetime, spin;
    Debris kind;
};

struct Stain {
    Vec position;
    float size;
    std::uint32_t pattern;
};

enum class Challenge { None, OneHit, NoFlares, Timed };
constexpr std::array challengeNames{"NORMAL REPLAY","ONE HIT","NO FLARES","30 SECONDS"};
constexpr float challengeTime=30.f;

enum class EnemyAttack { Strike, Lunge, Counter, Dive, FireBreath };

struct DamageSource {
    std::optional<EnemyType> enemy;
    EnemyAttack attack = EnemyAttack::Strike;
    TerrainHazard hazard = TerrainHazard::None;
};

struct Battle {
    Character character;
    Technique technique;
    Challenge challenge;
    Fighter player;
    std::vector<Enemy> enemies;
    std::vector<Surge> surges;
    std::vector<Event> events;
    std::vector<Particle> particles;
    std::vector<Stain> stains;
    std::vector<Pickup> pickups;
    const CourtKey* courtKey = nullptr;
    std::optional<Vec> keyPickup;
    std::optional<Vec> warpstonePickup;
    int node = 1, flares = 2;
    std::size_t waveStart = 0;
    int wave = 1, totalWaves = 1;
    bool drakeIntercepted = false;
    float nextWave = 0;
    float stamina = 100, time = 0, waveStartedAt = 0;
    float aftermath = 0, shake = 0, bossDefeat = 0;
    float riposte = 0, damageTaken = 0;
    float followTime = 0;
    float fury = 0, ward = 0, petrified = 0, powerNotice = 0;
    Power lastPower = Power::Vitality;
    int medusaPhase = 1;
    int chainHits = 0, bestChain = 0;
    // The directions whose strikes have connected so far, for the lesson that asks for all of them.
    std::array<bool, directions.size()> landed{};
    int parries = 0, executions = 0;
    std::optional<DamageSource> lastDamage;
    bool rising = false, won = false, lost = false, guarding = false;

    Battle(int site, const Expedition& expedition, Difficulty difficulty = Difficulty::Standard,
           Challenge challenge = Challenge::None);
    void update(float dt, const Input& input);
    std::size_t collectiblesRemaining() const {
        return pickups.size() + (keyPickup ? 1 : 0) + (warpstonePickup ? 1 : 0);
    }
    bool collecting() const { return fieldCleared && collectiblesRemaining()>0; }
    bool fightingSite() const { return wave>=firstSiteWave; }
    bool hasBoon(Boon boon) const { return (boonMask & boonBit(boon))!=0; }
    bool hasBoons() const { return boonMask!=0; }
    float riposteDuration() const { return hasBoon(Boon::Riptide) ? 3.25f : 2.5f; }
    bool canLink() const { return followTime>0 && (opensChain(lastHit) || lastHit==Action::Crosscut); }
    // The strike an attack button would start now, with the direction that is being held.
    Action next(bool heavy) const { return plan(heavy,heading(),canLink(),lastHit).action; }
    bool affords(Action strike) const { return stamina>=price(strike); }
    // The direction being held as one of four, or nothing.
    Vec heading() const;
    // Which side is forward: 1 for right and -1 for left. It is where the nearest foe stands.
    float front() const;
    // Where a blast is about to go off.
    Vec mark;
    // Where a blow from above last broke the floor, and how long ago. It is cosmetic.
    struct Rift { Vec position; float radius = 0, age = 9; } rift;
    // Where the step into a swing carries the hero, or an enemy that is winding up.
    Vec strikePoint(const Attack& attack) const;
    Vec strikePoint(const Enemy& enemy) const;
    // The world holds still for a moment when a blow lands.
    float frozen() const { return hitStop; }

private:
    Difficulty difficulty;
    DifficultyProfile profile;
    float regionTempo;
    std::uint16_t boonMask;
    bool secondWindUsed = false;
    void rewardKill();
    bool attackSlot(const Enemy& enemy) const;
    enum class Command { None, Light, Heavy, Dodge };
    Command queued = Command::None;
    Vec queuedMove;
    float commandTime = 0, flareTime = 0;
    // One axis of the stick or the keys: which way it is pushed and for how long, or how the last push ended.
    struct Push {
        int way = 0, last = 0;
        float held = 0, spell = 0, loose = 1;
        void follow(int now, float dt);
    };
    Push across, along;
    Vec steer;
    Vec queuedWay, givenWay;
    float sincePress = 1;
    struct Plan { Action action; Vec aim; int target; bool chained; };
    Plan plan(bool heavy, Vec way, bool linked, Action last) const;
    float price(Action strike) const;
    bool begin(const Plan& next);
    void aimBlast(const Attack& attack);
    void springBack(const Attack& attack, float dt);
    // While a swing is this fresh, a direction that arrives late can still turn it into another.
    bool turning = false, startedHeavy = false, startedLinked = false;
    Action startedAfter = Action::Idle;
    float spent = 0;
    int linkedHits = 0, quarry = -1;
    Action lastHit = Action::Idle;
    int swingHits = 1;
    std::uint64_t swingTargets = 0;
    float guardTime = 0, nextSurge = 0, staminaDelay = 0;
    float hitStop = 0;
    int blade = 0, coat = 0;
    int firstSiteWave = 1;
    bool alternateHazard = false;
    bool waveDrop = false;
    bool fieldCleared = false;
    bool dropsWarpstone = false;
    std::uint32_t effectsSeed = 41737;
    bool wasGuarding = false;
    bool executionTurn = false;
    void updatePlayer(float dt, const Input& input);
    void updateEnemy(Enemy& enemy, float dt);
    void updateSurges(float dt);
    void updateEffects(float dt);
    void updatePickups(float dt);
    void deployWave();
    void deploy(const std::array<EnemyType,2>& lineup, int count);
    void spray(Debris kind, Vec position, Vec direction, float elevation, int count);
    void impact(Fighter& target, Vec direction, bool heavy, Debris kind);
    float roll();
    void strike(const Attack& attack);
    void hurt(float damage, Vec origin, DamageSource source, Enemy* guardTarget = nullptr);
};

bool selfTest(const std::filesystem::path& directory);

}
