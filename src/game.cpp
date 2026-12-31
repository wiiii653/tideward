#include "game.hpp"

#include <algorithm>
#include <cmath>

namespace tideward {
namespace {

using E = EnemyType;
constexpr E none = E::Raker;
// How long after an attack button a direction still belongs to it.
constexpr float directionGrace = .07f;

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

void knock(Fighter& fighter, Vec offset) {
    const Vec before=fighter.position;
    fighter.position=arena(fighter.position+offset);
    fighter.slide+=before-fighter.position;
}

void action(Fighter& fighter, Action state) {
    fighter.previousAction = fighter.action;
    fighter.action = state;
    fighter.timer = 0;
}

void stagger(Fighter& fighter, float stun = .40f, Blow blow = Blow::Reel) {
    action(fighter, Action::Stagger);
    fighter.stun = stun;
    fighter.blow = blow;
}

// Small foes can be lifted or tripped. The rest only give ground, guardians least of all.
bool small(EnemyType type) {
    return type==E::Raker || type==E::Stalker || type==E::Wisp || type==E::Caller;
}

float sway(EnemyType type) {
    return small(type) ? 1.f : type==E::Bulwark || type==E::Charger ? .65f : .30f;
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
    {200, 131, 118, 23, .61f, .53f},
    {240, 125, 102, 27, .62f, .64f},
    {67, 87, 81, 19, .62f, .82f},
    {40, 137, 64, 13, .43f, .57f},
    {40, 99, 69, 12, .53f, .60f},
}};

const Traits& rules(EnemyType type) { return traits[static_cast<int>(type)]; }

// Every strike that a direction calls for steps no further than the foe in front of it.
bool opensDirection(Action action) { return action>=Action::Thrust && action<=Action::Whirl; }

Event swingSound(Action action, const Attack& attack, Character character) {
    if (character==Character::Wizard) {
        const bool icy=!attack.heavy || action==Action::Lunge || action==Action::Hammerfall;
        return icy ? Event::Frost : Event::Lightning;
    }
    if (character==Character::Sorceress) return attack.heavy ? Event::FireRing : Event::Flame;
    switch (action) {
    case Action::Thrust: case Action::Parting: return Event::Jab;
    case Action::Rise: case Action::Upheaval: return Event::Uplift;
    case Action::Sweep: case Action::Whirl: return Event::Scythe;
    default: return character==Character::WarPrincess ? Event::PrincessSwing : Event::Swing;
    }
}

} // namespace

float length(Vec value) { return std::hypot(value.x, value.y); }

// Impact, end of the active window, recovery, follow-up, stamina, reach, damage, damage per rank, cone and advance,
// then heavy, lane width, blast radius, knockback, stagger and the kind of blow.
const Attack* attackProfile(Action action, Character character) {
    constexpr auto jolt=Blow::Jolt, launch=Blow::Launch, trip=Blow::Trip, slam=Blow::Slam;
    static constexpr Attack light{.10f,.15f,.32f,.19f,12,81,16,4,-.05f,12,false};
    static constexpr Attack heavy{.27f,.35f,.59f,.42f,26,109,29,6,-.05f,24,true,0,0,37};
    static constexpr Attack crosscut{.14f,.20f,.38f,.24f,14,90,19,4,-.32f,17,false};
    static constexpr Attack finisher{.25f,.34f,.53f,.40f,22,121,38,6,-.30f,30,true,0,0,53};
    static constexpr Attack lunge{.21f,.28f,.54f,.39f,24,115,26,5,.82f,49,true,0,0,37};
    static constexpr Attack thrust{.07f,.12f,.27f,.17f,10,120,12,3,0,20,false,17,0,18,.32f,jolt};
    static constexpr Attack rise{.15f,.22f,.46f,.30f,15,80,20,5,.30f,10,false,0,0,12,.60f,launch};
    static constexpr Attack sweep{.13f,.21f,.42f,.27f,14,98,11,3,-.55f,6,false,0,0,6,.68f,trip};
    static constexpr Attack parting{.09f,.14f,.37f,.26f,13,90,12,3,.10f,-56,false,0,0,24,.34f,jolt};
    static constexpr Attack upheaval{.31f,.40f,.74f,.52f,29,94,34,7,.25f,18,true,0,0,22,.80f,launch};
    static constexpr Attack hammerfall{.42f,.48f,.88f,.62f,32,56,44,8,0,16,true,0,50,10,1.f,slam};
    static constexpr Attack whirl{.24f,.38f,.66f,.47f,30,106,22,5,-1,0,true,0,0,60,.46f};

    static constexpr Attack frostBolt{.14f,.18f,.34f,.23f,12,190,14,4,0,0,false,22};
    static constexpr Attack forkedFrost{.16f,.21f,.38f,.26f,14,205,18,4,0,0,false,34};
    static constexpr Attack lightning{.32f,.38f,.65f,.48f,27,246,27,6,0,0,true,27,0,37};
    static constexpr Attack thunderclap{.28f,.35f,.58f,.44f,24,260,34,6,0,0,true,42,0,53};
    static constexpr Attack glacier{.29f,.39f,.62f,.45f,28,150,25,5,0,0,true,42,0,56,.46f};
    static constexpr Attack iceNeedle{.10f,.14f,.28f,.18f,10,236,10,3,0,0,false,13,0,20,.32f,jolt};
    static constexpr Attack iceSpire{.19f,.26f,.46f,.31f,15,176,17,5,0,0,false,0,36,8,.60f,launch};
    static constexpr Attack frostNova{.16f,.24f,.43f,.28f,14,92,10,3,-1,0,false,0,0,8,.68f,trip};
    static constexpr Attack winterStep{.11f,.15f,.39f,.27f,13,122,11,3,.42f,-60,false,0,0,24,.34f,jolt};
    static constexpr Attack stormPillar{.38f,.46f,.78f,.55f,31,230,30,6,0,0,true,0,38,16,.80f,launch};
    static constexpr Attack icefall{.50f,.56f,.96f,.70f,34,84,34,5,0,0,true,0,46,8,1.f,slam};
    static constexpr Attack thunderRing{.26f,.38f,.68f,.48f,30,110,21,5,-1,0,true,0,0,60,.46f};

    static constexpr Attack flameFan{.11f,.17f,.31f,.20f,12,96,17,4,.34f,0,false};
    static constexpr Attack wildfire{.15f,.22f,.36f,.25f,14,111,21,4,.04f,0,false};
    static constexpr Attack fireRing{.29f,.37f,.62f,.45f,27,120,28,6,-1,0,true,0,0,37};
    static constexpr Attack inferno{.25f,.34f,.54f,.41f,23,142,38,6,-1,0,true,0,0,53};
    static constexpr Attack wyrmfire{.27f,.38f,.64f,.46f,28,200,26,6,0,0,true,27,0,46};
    static constexpr Attack emberDart{.09f,.13f,.28f,.18f,10,172,12,3,0,0,false,14,0,20,.32f,jolt};
    static constexpr Attack flameSpout{.16f,.23f,.45f,.30f,15,116,19,5,0,0,false,0,34,10,.60f,launch};
    static constexpr Attack scorchWave{.14f,.22f,.42f,.27f,14,110,11,3,-.30f,0,false,0,0,6,.68f,trip};
    static constexpr Attack cinderVeil{.10f,.15f,.37f,.26f,13,94,12,3,.05f,-58,false,0,0,24,.34f,jolt};
    static constexpr Attack phoenix{.34f,.42f,.74f,.52f,30,130,34,7,0,0,true,0,48,20,.80f,launch};
    static constexpr Attack meteor{.46f,.52f,.92f,.66f,33,120,45,8,0,0,true,0,60,10,1.f,slam};
    static constexpr Attack backdraft{.24f,.32f,.66f,.47f,30,90,25,6,-1,-76,true,0,0,58,.46f};

    const auto own=[character](const Attack& sword, const Attack& frost, const Attack& fire) {
        return character==Character::Wizard ? &frost : character==Character::Sorceress ? &fire : &sword;
    };
    switch (action) {
    case Action::Light: return own(light,frostBolt,flameFan);
    case Action::Heavy: return own(heavy,lightning,fireRing);
    case Action::Crosscut: return own(crosscut,forkedFrost,wildfire);
    case Action::Finisher: return own(finisher,thunderclap,inferno);
    case Action::Lunge: return own(lunge,glacier,wyrmfire);
    case Action::Thrust: return own(thrust,iceNeedle,emberDart);
    case Action::Rise: return own(rise,iceSpire,flameSpout);
    case Action::Sweep: return own(sweep,frostNova,scorchWave);
    case Action::Parting: return own(parting,winterStep,cinderVeil);
    case Action::Upheaval: return own(upheaval,stormPillar,phoenix);
    case Action::Hammerfall: return own(hammerfall,icefall,meteor);
    case Action::Whirl: return own(whirl,thunderRing,backdraft);
    default: return nullptr;
    }
}

const char* strikeName(Action action, Character character) {
    const auto own=[character](const char* sword, const char* frost, const char* fire) {
        return character==Character::Wizard ? frost : character==Character::Sorceress ? fire : sword;
    };
    switch (action) {
    case Action::Light: return own("SLASH","FROST BOLT","FLAME FAN");
    case Action::Heavy: return own("CLEAVE","LIGHTNING LANCE","FIRE RING");
    case Action::Crosscut: return own("CROSSCUT","FORKED FROST","WILDFIRE");
    case Action::Finisher: return own("FINISHER","THUNDERCLAP","INFERNO");
    case Action::Lunge: return own("LUNGE","GLACIER","WYRMFIRE");
    case Action::Thrust: return own("THRUST","ICE NEEDLE","EMBER DART");
    case Action::Rise: return own("RISING CUT","ICE SPIRE","FLAME SPOUT");
    case Action::Sweep: return own("LOW SWEEP","FROST NOVA","SCORCH WAVE");
    case Action::Parting: return own("PARTING CUT","WINTER STEP","CINDER VEIL");
    case Action::Upheaval: return own("UPHEAVAL","STORM PILLAR","PHOENIX");
    case Action::Hammerfall: return own("HAMMERFALL","ICEFALL","METEOR");
    case Action::Whirl: return own("WHIRLWIND","THUNDER RING","BACKDRAFT");
    default: return "";
    }
}

Vec unit(Vec value) {
    const float magnitude = length(value);
    return magnitude > .001f ? value * (1.f / magnitude) : Vec{};
}

Battle::Battle(int site, const Expedition& expedition, Difficulty mode, Challenge challengeMode)
    : character(expedition.character), technique(expedition.technique), challenge(challengeMode),
      node(site), flares(challenge==Challenge::NoFlares ? 0 : expedition.flares), rising(expedition.highTide()),
      difficulty(mode), profile(difficultyProfiles[static_cast<std::size_t>(mode)]),
      regionTempo(1.f+.06f*sites[site].region), boonMask(expedition.boonMask),
      blade(expedition.blade), coat(expedition.coat) {
    // Alternate the hero's two executions, starting from a different one per site and hero.
    executionTurn=(site+static_cast<int>(character))%2==1;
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
        float health=node==mirrorWarden && enemy.type==E::Regent ? 221.f : rules(enemy.type).health;
        if (enemy.type==E::Medusa && difficulty==Difficulty::Story) health=160;
        enemy.body.health=enemy.body.maxHealth=health*profile.enemyHealth;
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
    target.burst = Fighter::burstDuration;
    const bool fatal = target.health <= 0;
    if (kind == Debris::Blood) target.wounds = std::min(target.wounds + (heavy ? 2 : 1), 4);
    spray(kind, target.position, direction, 37, fatal ? 36 : heavy ? 23 : 12);
    if (kind == Debris::Blood) {
        if (stains.size() == 96) stains.erase(stains.begin());
        stains.push_back({target.position + direction * 13, fatal ? 24.f : heavy ? 14.f : 8.f, effectsSeed});
    }
    if (fatal) {
        target.fall = 0;
        target.death = &target==&player ? Death::Fall : kind==Debris::Spark ? Death::Burn
            : kind==Debris::Brine ? Death::Freeze : Death::Fall;
        if (heavy && kind == Debris::Blood && &target != &player) {
            target.death = Death::Cleave;
            // Executions stage their own severed parts.
            if (!target.execution) {
                spray(Debris::Head, target.position, direction, 71, 1);
                spray(Debris::Gore, target.position, direction, 54, 7);
            }
        }
    }
    if (kind==Debris::Blood || kind==Debris::Shell)
        spray(Debris::Spark,target.position,direction,38,heavy ? 9 : 4);
    shake = std::max(shake, fatal ? .30f : heavy ? .21f : .087f);
    hitStop = std::max(hitStop, fatal ? .068f : heavy ? .041f : .016f);
}

void Battle::updateEffects(float dt) {
    shake = std::max(0.f, shake - dt);
    rift.age += dt;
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
        fighter.burst=std::max(0.f,fighter.burst-dt);
        fighter.slide=fighter.slide*std::exp(-dt*21.f);
        if (fighter.health > 0 || fighter.fall >= .7f) return;
        fighter.fall += dt;
        if (fighter.fall >= .39f && fighter.fall - dt < .39f
            && fighter.death != Death::Burn && fighter.death != Death::Freeze)
            events.push_back(Event::BodyFall);
    };
    updateFighterEffects(player);
    for (auto& enemy : enemies) updateFighterEffects(enemy.body);
}

void Battle::rewardKill() {
    if (player.health>0 && hasBoon(Boon::Bloodtide)) player.health=std::min(player.maxHealth,player.health+3.f);
}

void Battle::strike(const Attack& attack) {
    const bool charged = player.charged;
    const bool heavy = attack.heavy;
    float damage = attack.damage + blade * attack.upgrade + (fury>0 ? 10.f : 0.f);
    const bool finisher=player.action==Action::Finisher;
    const bool breaker=finisher && technique==Technique::Breaker;
    const bool flow=finisher && technique==Technique::Flow;
    if (flow) damage*=.78f;
    if (charged) damage += hasBoon(Boon::Riptide) ? 20.f : 15.f;
    bool connected = false;
    const bool firstContact=swingTargets==0;
    for (std::size_t i=0;i<enemies.size();++i) {
        const auto targetBit=std::uint64_t{1}<<i;
        if (swingTargets & targetBit) continue;
        auto& enemy=enemies[i];
        Fighter& target = enemy.body;
        const Vec offset = target.position - player.position;
        if (target.health <= 0 || airborne(target.action)) continue;
        if (attack.blast>0) {
            if (length(target.position-mark)>attack.blast) continue;
        } else if (attack.laneWidth>0) {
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
        // A low sweep goes in under a shell.
        const bool guarded=shell && !heavy && attack.blow!=Blow::Trip;
        const bool deflected=scales || (guarded && !charged);
        target.health = std::max(0.f, target.health - (deflected ? damage * .45f : damage));
        if (finisher && target.health<=0 && target.execution==0) {
            target.execution=static_cast<std::uint8_t>(1+2*static_cast<int>(character)+(executionTurn ? 1 : 0));
            executionTurn=!executionTurn;
            ++executions;
        }
        if (target.health<=0) rewardKill();
        else if (finisher && hasBoon(Boon::EmberEdge)) {
            enemy.burn=1.5f;
            spray(Debris::Spark,target.position,unit(offset),40,8);
        }
        target.flash = .16f;
        const Debris kind = character==Character::Sorceress ? Debris::Spark
            : character==Character::Wizard || enemy.type==E::Wisp || enemy.type==E::Caller ? Debris::Brine
            : scales || guarded ? Debris::Shell : Debris::Blood;
        if (kind == Debris::Blood) player.stainedBlade = true;
        target.blow=attack.blow;
        impact(target, unit(offset), heavy || charged, kind);
        if (shell && heavy) spray(Debris::Shell, target.position, unit(offset), 48, 9);
        const bool braced = (enemy.type == E::Regent && target.action == Action::Windup)
            || (enemy.type==E::Medusa && target.action!=Action::Recover);
        const bool interrupt = small(enemy.type)
            && (player.action==Action::Crosscut || attack.blow==Blow::Launch || attack.blow==Blow::Trip);
        const bool reeling=charged || (!drake && ((heavy && (!braced || breaker)) || interrupt || target.action==Action::Recover));
        const float push=breaker ? 72.f : flow ? 30.f : attack.knockback;
        if (target.health<=0 || (target.action!=Action::Landed && reeling)) {
            const float extra=attack.stagger-.40f;
            stagger(target,.40f+(extra>0 ? extra*sway(enemy.type) : charged ? 0.f : extra),attack.blow);
            knock(target,unit(offset)*push);
        } else if (attack.blow==Blow::Jolt && !scales) {
            // A quick thrust moves a foe that keeps its footing.
            knock(target,unit(offset)*(push*.55f*sway(enemy.type)));
        }
        if (charged) spray(Debris::Spark, target.position, unit(offset), 46, 13);
        events.push_back(target.health <= 0 ? Event::Finish : heavy ? Event::HeavyHit : Event::Hit);
    }
    if (!connected || !firstContact) return;
    lastHit=player.action;
    landed[static_cast<std::size_t>(directionOf(lastHit))]=true;
    followTime=attack.recovery-player.timer+.19f;
    chainHits=swingHits;
    bestChain = std::max(bestChain,chainHits);
    if (charged) events.push_back(Event::Riposte);
    if (swingHits>1) events.push_back(Event::Chain);
}

bool Battle::attackSlot(const Enemy& enemy) const {
    if (profile.simultaneousAttackers>=static_cast<int>(enemies.size()-waveStart)) return true;
    const auto active=std::count_if(enemies.begin()+waveStart,enemies.end(),[&](const Enemy& other) {
        const auto state=other.body.action;
        return &other!=&enemy && other.body.health>0 && (state==Action::Windup
            || state==Action::Strike || state==Action::Breathe || airborne(state));
    });
    return active<profile.simultaneousAttackers;
}

void Battle::hurt(float damage, Vec origin, DamageSource source, Enemy* enemy) {
    if (player.action == Action::Dodge || player.cooldown > 0) return;
    damage*=profile.incomingDamage;
    if (enemy && guarding && dot(unit(origin - player.position), player.facing) > -.05f) {
        const auto shieldContact=[&](int sparks) {
            player.shieldRaise = 1;
            player.shieldImpact = 1;
            const float edge=player.facing.x<0 ? -23.f : 23.f;
            spray(Debris::Spark,player.position+Vec{edge,0},player.facing,46,sparks);
        };
        if (guardTime <= profile.parryWindow) {
            stagger(enemy->body);
            enemy->body.flash = .23f;
            shieldContact(16);
            shake = std::max(shake, .13f);
            stamina = std::min(100.f, stamina + 16.f);
            if (sites[node].region==3) ward=std::max(ward,1.35f);
            riposte = riposteDuration();
            if (hasBoon(Boon::Undertow)) {
                for (auto& other : enemies) {
                    const Vec offset=other.body.position-player.position;
                    if (other.body.health>0 && !airborne(other.body.action) && length(offset)<145)
                        knock(other.body,unit(offset)*37.f);
                }
            }
            ++parries;
            events.push_back(Event::Parry);
            return;
        }
        const float guardCost=damage*(enemy->type==E::Drake ? 1.15f : .8f)
            *(hasBoon(Boon::BulwarkOath) ? .75f : 1.f);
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
    player.health = challenge==Challenge::OneHit ? 0.f : std::max(0.f,player.health-damage*(1.f-coat*.13f));
    if (player.health<=0 && challenge!=Challenge::OneHit && hasBoon(Boon::SecondWind) && !secondWindUsed) {
        player.health=1;
        secondWindUsed=true;
    }
    damageTaken += std::max(0.f,priorHealth-player.health);
    lastDamage=source;
    player.flash = .22f;
    player.cooldown = .38f;
    chainHits = 0;
    followTime = 0;
    impact(player, unit(player.position - origin), damage >= 21, enemy ? Debris::Blood : Debris::Brine);
    knock(player,unit(player.position-origin)*25.f);
    stagger(player);
    events.push_back(Event::Hurt);
}

void Battle::Push::follow(int now, float dt) {
    if (now!=way) {
        if (way!=0) {
            last=way;
            spell=held;
            loose=0;
        }
        way=now;
        held=0;
    } else {
        held+=dt;
        loose+=dt;
    }
}

Vec Battle::heading() const {
    if (across.way!=0 && along.way!=0) {
        // The steeper axis wins. On a true diagonal, as keys give it, whichever was pushed last does.
        const float flat=std::abs(steer.x), steep=std::abs(steer.y);
        const bool upright=steep>flat*1.15f || (steep>flat*.87f && along.held<=across.held);
        return upright ? Vec{0,static_cast<float>(along.way)} : Vec{static_cast<float>(across.way),0};
    }
    return {static_cast<float>(across.way),static_cast<float>(along.way)};
}

float Battle::front() const {
    float distance=10000, across=0;
    for (const auto& enemy : enemies) {
        const Vec offset=enemy.body.position-player.position;
        if (enemy.body.health<=0 || length(offset)>=distance) continue;
        distance=length(offset);
        across=offset.x;
    }
    // Straight above or below, the side last struck at decides.
    if (std::abs(across)<1) across=player.aim.x;
    return across<0 ? -1.f : 1.f;
}

float Battle::price(Action strike) const {
    const float cost=attackProfile(strike,character)->cost;
    if (strike!=Action::Finisher) return cost;
    return cost+(technique==Technique::Flow ? -8.f : technique==Technique::Breaker ? 6.f : 0.f);
}

// Which strike a button and a direction ask for, and which foe it is meant for.
Battle::Plan Battle::plan(bool heavy, Vec way, bool linked, Action last) const {
    const auto closest=[&](auto suits) {
        int found=-1;
        float distance=10000;
        for (std::size_t i=0;i<enemies.size();++i) {
            const Vec offset=enemies[i].body.position-player.position;
            if (enemies[i].body.health<=0 || length(offset)>=distance || !suits(offset)) continue;
            distance=length(offset);
            found=static_cast<int>(i);
        }
        return found;
    };
    const auto toward=[&](int foe) {
        if (foe<0) return player.facing;
        const Vec offset=enemies[static_cast<std::size_t>(foe)].body.position-player.position;
        return length(offset)>.001f ? unit(offset) : player.facing;
    };
    int target=closest([](Vec) { return true; });
    Vec aim=toward(target);
    Toward direction=Toward::Neutral;
    if (way.y!=0) direction=way.y<0 ? Toward::Up : Toward::Down;
    else if (way.x!=0) {
        // Strike at a foe on that side if there is one in reach. Failing that, the push is away from one on
        // the other side, and the hero cuts loose from it.
        constexpr float near=150, side=.35f;
        const auto beside=[&](float sign) {
            return closest([&](Vec offset) { return length(offset)<near && dot(unit(offset),way)*sign>side; });
        };
        const float bearing=target<0 ? 1.f : dot(aim,way);
        direction=Toward::Forward;
        if (target<0) aim=way;
        else if (bearing<=side) {
            const int ahead=beside(1), behind=bearing<-side ? target : beside(-1);
            if (ahead>=0) target=ahead;
            else if (behind>=0 || way.x!=front()) {
                if (behind>=0) target=behind;
                direction=Toward::Back;
            }
            aim=toward(target);
        }
    }
    const Action own=strikeFor(direction,heavy);
    const bool plain=direction==Toward::Neutral || direction==Toward::Forward;
    // A chain runs on with its own blows, or with any other strike once a direction asks for one.
    if (linked && heavy) return {plain ? Action::Finisher : own,aim,target,true};
    if (linked && opensChain(last) && (plain || own==last)) return {Action::Crosscut,aim,target,true};
    return {own,aim,target,linked && !plain};
}

// Pays for a strike and starts it, or turns the one that has only just begun.
bool Battle::begin(const Plan& next) {
    const float cost=price(next.action), refund=turning ? spent : 0.f;
    if (stamina+refund<cost) return false;
    const float elapsed=turning ? player.timer : 0.f;
    const Action previous=turning ? player.previousAction : player.action;
    stamina+=refund-cost;
    spent=cost;
    player.facing=player.aim=next.aim;
    quarry=next.target;
    swingHits=next.chained ? linkedHits+1 : 1;
    action(player,next.action);
    player.timer=elapsed;
    player.previousAction=previous;
    aimBlast(*attackProfile(next.action,character));
    return true;
}

void Battle::aimBlast(const Attack& attack) {
    if (attack.blast<=0) return;
    const bool found=quarry>=0 && enemies[static_cast<std::size_t>(quarry)].body.health>0;
    const Vec foe=found ? enemies[static_cast<std::size_t>(quarry)].body.position : player.position+player.aim*1000.f;
    if (found && length(foe-player.position)>.001f) player.aim=player.facing=unit(foe-player.position);
    const Vec from=player.position+player.aim*attack.advance;
    mark=arena(from+player.aim*std::clamp(dot(foe-from,player.aim),std::min(26.f,attack.reach),attack.reach));
}

// The hero cuts loose with the blow and lands well clear of where it fell.
void Battle::springBack(const Attack& attack, float dt) {
    if (attack.advance>=0 || player.timer<attack.impact || player.timer-dt>=attack.follow) return;
    player.position=arena(player.position+player.aim*(attack.advance*dt/(attack.follow-attack.impact)));
}

void Battle::updatePlayer(float dt, const Input& input) {
    player.shieldImpact = std::max(0.f, player.shieldImpact-dt*7.f);
    if (petrified>0) return;
    const auto* active=attackProfile(player.action,character);
    if (turning && active) {
        // Pressed together, the button often lands a moment before the direction does.
        if (player.timer+dt*2>=active->impact || sincePress>directionGrace) turning=false;
        else if (queuedWay.x!=givenWay.x || queuedWay.y!=givenWay.y) {
            givenWay=queuedWay;
            const auto next=plan(startedHeavy,queuedWay,startedLinked,startedAfter);
            if (next.action!=player.action && begin(next)) active=attackProfile(player.action,character);
        }
    }
    player.timer += dt;
    if (active && player.timer<active->impact*.6f) aimBlast(*active);
    if (active && player.timer>=active->impact && player.timer-dt<active->activeEnd) {
        if (player.timer-dt<active->impact) {
            player.position=strikePoint(*active);
            events.push_back(swingSound(player.action,*active,character));
            if (active->blow==Blow::Slam) {
                // It breaks the ground whether or not anyone stands there.
                for (const Vec direction : {Vec{1,0},Vec{-1,0},Vec{0,1},Vec{0,-1}}) spray(Debris::Dust,mark,direction,0,5);
                rift={mark,active->blast,0};
                shake=std::max(shake,.19f);
                events.push_back(Event::Quake);
            }
        }
        strike(*active);
    }
    if (active) springBack(*active,dt);
    const bool linked=canLink();
    const bool followWindow=active && player.timer>=active->follow && followTime>0 && (queued==Command::Dodge
        || (linked && queued!=Command::None && plan(queued==Command::Heavy,queuedWay,true,lastHit).chained));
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
    player.guard = guarding ? (guardTime <= profile.parryWindow ? 1.f : .55f) : 0;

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
                    rewardKill();
                    enemy.body.death = Death::Burn;
                    events.push_back(Event::Finish);
                }
                stagger(enemy.body);
            }
        }
        bool started=false;
        const float dodgeCost=hasBoon(Boon::Slipstream) ? 18.f : 24.f;
        if (queued == Command::Dodge && stamina >= dodgeCost) {
            stamina -= dodgeCost;
            player.aim = length(queuedMove) > .1f ? unit(queuedMove) : forward * -1;
            action(player, Action::Dodge);
            spray(Debris::Dust,player.position,player.aim*-1.f,0,12);
            events.push_back(Event::Dodge);
            started=true;
        } else if (queued == Command::Heavy || queued == Command::Light) {
            turning=false;
            startedHeavy=queued==Command::Heavy;
            startedLinked=linked;
            startedAfter=lastHit;
            linkedHits=chainHits;
            givenWay=queuedWay;
            if (begin(plan(startedHeavy,queuedWay,linked,lastHit))) {
                player.charged = riposte > 0;
                riposte = 0;
                swingTargets=0;
                chainHits=0;
                turning=true;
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
            player.position = arena(player.position + unit(input.move) * (dt * (guarding ? 113.f : 221.f) * (hasBoon(Boon::Surefoot) ? 1.08f : 1.f)));
        }
        staminaDelay = std::max(0.f, staminaDelay - dt);
        const bool hotGround=sites[node].region==1 && std::any_of(surges.begin(),surges.end(),[&](const Surge& surge) {
            return surge.kind==TerrainHazard::Cinders && surge.age>=surge.warning() && surge.gap(player.position)<surge.radius;
        });
        if (staminaDelay == 0 && !hotGround) stamina = std::min(100.f, stamina + (guarding ? 12.f : hasBoon(Boon::DeepBreath) ? 36.72f : 34.f) * dt);
    } else if (player.action == Action::Dodge) {
        player.position = arena(player.position + player.aim * (dt * 434.f));
    }
    player.shieldRaise = std::clamp(player.shieldRaise+dt*(guarding ? 19.f : -13.f),0.f,1.f);
}

Vec Battle::strikePoint(const Attack& attack) const {
    float step=std::max(0.f,attack.advance);
    if (player.action==Action::Lunge || opensDirection(player.action)) {
        // Stop short of whoever is in the way instead of stepping through them.
        constexpr float room=30;
        for (const auto& enemy : enemies) {
            const Vec offset=enemy.body.position-player.position;
            const float ahead=dot(offset,player.aim);
            if (enemy.body.health>0 && ahead>0 && std::abs(dot(offset,Vec{-player.aim.y,player.aim.x}))<room)
                step=std::min(step,std::max(0.f,ahead-room));
        }
    }
    return arena(player.position+player.aim*step);
}

Vec Battle::strikePoint(const Enemy& enemy) const {
    const Fighter& body=enemy.body;
    const bool boss=enemy.type==E::Drowned || enemy.type==E::Regent || enemy.type==E::Tideheart || enemy.type==E::Medusa;
    const float advance=enemy.pouncing ? (enemy.type==E::Charger ? 84.f : 53.f) : boss ? 25.f : 17.f;
    const float room=std::max(0.f,dot(player.position-body.position,body.aim)-24.f);
    return arena(body.position+body.aim*std::min(advance,room));
}

void Battle::updateEnemy(Enemy& enemy, float dt) {
    Fighter& body = enemy.body;
    body.timer += dt;
    if (body.health <= 0) return;
    if (enemy.burn>0) {
        body.health=std::max(0.f,body.health-4.f*std::min(dt,enemy.burn));
        enemy.burn=std::max(0.f,enemy.burn-dt);
        if (body.health<=0) {
            rewardKill();
            impact(body,unit(body.position-player.position),false,Debris::Spark);
            stagger(body);
            events.push_back(Event::Finish);
            return;
        }
    }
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
        && attackSlot(enemy) && time>=enemy.dive.readyAt && body.health<=body.maxHealth*(2-enemy.dive.count)/3.f) {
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
            if (range<DrakeDive::radius) hurt(31,body.position,{E::Drake,EnemyAttack::Dive});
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
        if (caller && range>=84 && range<315 && time>=enemy.nextCast && attackSlot(enemy)) {
            body.facing=forward;
            action(body,Action::Breathe);
            enemy.nextCast=time+3.4f*profile.attackCooldown/regionTempo;
            surges.push_back({player.position,0,45.f,TerrainHazard::Flood});
            events.push_back(Event::FloodWarning);
            break;
        }
        if (drake && time>=nextSurge && attackSlot(enemy)) {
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
        if (range <= stats.reach*.84f+(pounce ? rush-10 : 0) && body.timer > (.21f+enemy.phase*.065f)*profile.attackCooldown/regionTempo && attackSlot(enemy)) {
            enemy.pouncing=pounce;
            enemy.countering=false;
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
            body.position = arena(body.position + rotate(forward, sidestep) * (stats.speed * pace * regionTempo * (enraged ? 1.25f : 1.f) * dt));
        }
        break;
    }
    case Action::Windup: {
        if (body.timer < (enemy.pouncing ? .07f : .17f)) body.facing = body.aim = forward;
        const float tempo=enraged ? (enemy.type==E::Tideheart ? .89f : .76f) : 1.f;
        const float windup=(stats.windup+(enemy.pouncing ? .13f : 0))*tempo*profile.windup/regionTempo;
        body.windup=std::min(1.f,body.timer/windup);
        if (body.windup >= 1.f) {
            action(body, Action::Strike);
            body.position=strikePoint(enemy);
            ++enemy.lunges;
            const Vec impact = player.position - body.position;
            if (length(impact)<stats.reach && dot(unit(impact),body.aim)>body.warningCone) {
                const float damage=enemy.type==E::Medusa && difficulty==Difficulty::Story ? 18.f : stats.damage;
                const auto attack=enemy.pouncing ? EnemyAttack::Lunge
                    : enemy.countering ? EnemyAttack::Counter : EnemyAttack::Strike;
                hurt(damage + (enraged ? 5.f : 0.f),body.position,{enemy.type,attack},&enemy);
            }
        }
        break;
    }
    case Action::Strike: {
        if (body.timer <= .16f) break;
        const bool mirrorCounter=node==mirrorWarden && enemy.type==E::Regent && enraged && enemy.lunges%2==1;
        if (((drake && enraged && enemy.pouncing) || mirrorCounter) && range<stats.reach+25) {
            enemy.pouncing=false;
            enemy.countering=true;
            body.aim=body.facing=range>.01f ? forward : body.facing;
            if (mirrorCounter) knock(body,Vec{-forward.y,forward.x}*46);
            body.windup=0;
            body.warningReach=stats.reach+(mirrorCounter ? 25 : 17);
            body.warningCone=-.15f;
            action(body,Action::Windup);
            events.push_back(Event::Warning);
        } else action(body,Action::Recover);
        break;
    }
    case Action::Breathe:
        if (body.timer>=(caller ? .54f : Surge::fireWarning+Surge::afterglow)) action(body,Action::Recover);
        break;
    case Action::Recover:
        if ((wisp || stalker) && range<147)
            body.position=arena(body.position-forward*(dt*(stalker ? 102.f : 63.f)));
        if (body.timer >= stats.recovery*profile.attackCooldown/regionTempo) action(body, Action::Idle);
        break;
    case Action::Stagger: {
        const float landing=body.stun*Fighter::airtime;
        if (body.blow==Blow::Launch && small(enemy.type) && body.timer>=landing && body.timer-dt<landing) {
            for (const Vec direction : {Vec{1,0},Vec{-1,0}}) spray(Debris::Dust,body.position,direction,0,5);
            shake=std::max(shake,.09f);
            events.push_back(Event::BodyFall);
        }
        if (body.timer > body.stun) action(body, Action::Recover);
        break;
    }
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
            if (phase==3 && difficulty!=Difficulty::Story) {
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
            const bool brace=guarding && surge.kind==TerrainHazard::Current && site.region==2;
            if (brace && stamina>=18) {
                stamina-=18;
                staminaDelay=.22f;
                player.shieldImpact=1;
                events.push_back(Event::Block);
                continue;
            }
            hurt(surge.kind==TerrainHazard::Gaze ? (difficulty==Difficulty::Story ? 23.f : 29.f) : surge.kind==TerrainHazard::Fire ? 23.f : surge.kind==TerrainHazard::Flood ? 17.f : 20.f,
                 surge.position,surge.kind==TerrainHazard::Fire ? DamageSource{E::Drake,EnemyAttack::FireBreath}
                     : DamageSource{std::nullopt,EnemyAttack::Strike,surge.kind});
            if (player.health>=health) continue;
            if (surge.kind==TerrainHazard::Gaze)
                petrified=difficulty==Difficulty::Story ? .42f : difficulty==Difficulty::Hard ? .95f : .78f;
            if (surge.kind==TerrainHazard::Flood && site.region==0)
                knock(player,{rising ? 28.f : -18.f,10});
            if (surge.kind==TerrainHazard::Current && site.region==2)
                knock(player,surge.vertical ? Vec{0,32} : Vec{44,0});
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
        steer=input.move;
        const bool leaning=length(steer)>.45f;
        const auto push=[&](float part, float other) {
            return leaning && std::abs(part)>.4f*std::abs(other) ? (part>0 ? 1 : part<0 ? -1 : 0) : 0;
        };
        across.follow(push(steer.x,steer.y),dt);
        along.follow(push(steer.y,steer.x),dt);
        const Vec way=heading();
        sincePress+=dt;
        if (input.dodge || input.heavy || input.light) {
            queued = input.dodge ? Command::Dodge : input.heavy ? Command::Heavy : Command::Light;
            commandTime = .16f;
            queuedMove = input.move;
            queuedWay = way;
            sincePress = 0;
            turning = false;
            if (way.x==0 && way.y==0) {
                // A tap of the stick that ended just before the button still counts.
                const auto tapped=[](const Push& axis) { return axis.last!=0 && axis.loose<=.05f && axis.spell<=.15f; };
                if (tapped(along)) queuedWay={0,static_cast<float>(along.last)};
                else if (tapped(across)) queuedWay={static_cast<float>(across.last),0};
            }
        } else if (sincePress<=directionGrace && (way.x!=0 || way.y!=0) && (way.y!=0 ? along : across).held<sincePress) {
            queuedWay = way;
        }
        if (input.flare) flareTime = .16f;
    }
    if (hitStop > 0) {
        hitStop -= dt;
        return;
    }
    updateEffects(dt);
    const auto animate = [&](Fighter& fighter, Vec before) {
        const Vec movement = fighter.position - before;
        const float distance = fighter.action == Action::Idle ? length(movement) : 0;
        const float target = std::min(1.f, distance / (dt * 130.f));
        fighter.pace += (target - fighter.pace) * std::min(1.f, dt * 18.f);
        fighter.gait += dt * (5.f + 10.f * fighter.pace);
        if (distance > 0) {
            const float direction = dot(movement, fighter.facing) < 0 ? -1.f : 1.f;
            // Shorter strides cover less ground per radian of the walk cycle.
            fighter.walkPhase += direction * distance / (14.f * std::max(.25f,target));
        }
    };
    if (won || lost) {
        aftermath += dt;
        bossDefeat=std::max(0.f,bossDefeat-dt);
        if (won) {
            // The swing that ended the fight still plays out.
            const auto* last=attackProfile(player.action,character);
            player.timer += dt;
            if (last) springBack(*last,dt);
            animate(player, player.position);
            if (player.action != Action::Idle && player.timer >= std::max(.60f,last ? last->recovery : 0.f))
                action(player, Action::Idle);
        }
        return;
    }
    time += dt;
    petrified=std::max(0.f,petrified-dt);
    player.flash = std::max(0.f, player.flash - dt);
    player.cooldown = std::max(0.f, player.cooldown - dt);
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
        if (sites[node].kind==Kind::Boss) bossDefeat=1.2f;
        surges.clear();
        petrified=0;
        if (courtKey) keyPickup=Vec{480,308};
        if (dropsWarpstone) warpstonePickup=enemies.back().body.position;
    }
    updatePickups(dt);
    bossDefeat=std::max(0.f,bossDefeat-dt);
    lost = player.health <= 0 || (challenge==Challenge::Timed && time>=challengeTime);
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

} // namespace tideward
