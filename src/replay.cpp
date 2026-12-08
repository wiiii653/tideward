#include "replay.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <random>

namespace tideward {
namespace {

// Pick a reachable escape direction, accounting for the edge of the arena and
// overlapping warnings. The replay sees this observation only after its delay.
Input escapeWarning(const Battle& battle) {
    constexpr std::array<Vec,8> directions{{
        {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}
    }};
    const Vec position=battle.player.position;
    const auto clearance=[&](Vec point) {
        float gap=200;
        for (const auto& surge : battle.surges) {
            const float until=surge.warning()-surge.age;
            if (surge.age>=0 && until>0 && surge.gap(position)<surge.radius+14)
                gap=std::min(gap,surge.gap(point)-surge.radius);
        }
        return gap;
    };
    Input input;
    float best=clearance(position);
    if (best>=200) return input;
    for (Vec direction : directions) {
        direction=unit(direction);
        Vec end=position+direction*104;
        end={std::clamp(end.x,106.f,854.f),std::clamp(end.y,247.f,444.f)};
        const float gap=clearance(end);
        if (gap>best) {
            best=gap;
            input.move=direction;
        }
    }
    for (const auto& surge : battle.surges) {
        const float until=surge.warning()-surge.age;
        if (until>0 && until<.42f && surge.gap(position)<surge.radius+5)
            input.dodge=true;
    }
    return input;
}

} // namespace

Input replayInput(const Battle& battle, bool* warning) {
    const auto& player=battle.player;
    Input input;
    if (battle.collecting()) {
        const auto target=battle.warpstonePickup ? *battle.warpstonePickup
            : battle.keyPickup ? *battle.keyPickup : battle.pickups.front().position;
        input.move=unit(target-player.position);
        return input;
    }
    input=escapeWarning(battle);
    if (input.dodge || length(input.move)>0) {
        if (warning) *warning=true;
        return input;
    }
    if (battle.node==finalNode && player.action==Action::Idle) {
        for (const auto& pickup : battle.pickups) {
            const auto need=pickup.kind==Power::Vitality ? player.health<66
                : pickup.kind==Power::Stamina ? battle.stamina<35 : true;
            if (need && length(pickup.position-player.position)<205) {
                input.move=unit(pickup.position-player.position);
                return input;
            }
        }
    }
    const Enemy* closest=nullptr;
    float distance=std::numeric_limits<float>::max();
    for (const auto& enemy : battle.enemies) {
        const float gap=length(enemy.body.position-player.position);
        if (enemy.body.health>0 && gap<distance) {
            distance=gap;
            closest=&enemy;
        }
    }
    if (!closest || player.action!=Action::Idle) return input;
    if (airborne(closest->body.action)) {
        if (closest->body.action==Action::Dive && distance<DrakeDive::radius+10)
            input.move={closest->body.position.x<480 ? 1.f : -1.f,0};
        return input;
    }
    if (closest->body.action==Action::Windup || closest->body.action==Action::Strike) {
        if (battle.character==Character::Wizard && distance>closest->body.warningReach+12 && distance<230
            && battle.stamina>=28) {
            input.heavy=true;
            return input;
        }
        const bool timeParry=closest->type==EnemyType::Medusa || closest->type==EnemyType::Drake;
        input.guard=!timeParry || closest->body.windup>.77f;
        return input;
    }
    const bool wizard=battle.character==Character::Wizard;
    if (distance>(wizard ? 181.f : 89.f)) input.move=unit(closest->body.position-player.position);
    else if (battle.stamina>=31) input.heavy=true;
    else if (battle.stamina>=18 && distance<(wizard ? 179.f : 72.f)
        && closest->type!=EnemyType::Bulwark && closest->type!=EnemyType::Charger) input.light=true;
    if (battle.flares>0 && distance<105 && (sites[battle.node].kind==Kind::Boss || player.health<28))
        input.flare=true;
    return input;
}

namespace {

struct ReplaySkill {
    const char* name;
    int reactionTicks, greedPercent, missedDodgePercent;
};

float runReplay(Battle& match, const ReplaySkill& skill, std::uint32_t seed) {
    constexpr int timeout=simulationHz*90;
    constexpr float step=1.f/simulationHz;
    struct Observation { Input input; bool warning = false; };
    std::array<Observation,30> history{};
    std::mt19937 rng(seed);
    int frames=0, commitment=0;
    Input intent;
    for (;frames<timeout && !match.won && !match.lost;++frames) {
        const int slot=frames%skill.reactionTicks;
        const auto observed=history[slot];
        history[slot].warning=false;
        history[slot].input=replayInput(match,&history[slot].warning);
        if (frames>=skill.reactionTicks && commitment==0) {
            intent=observed.input;
            const bool threat=intent.guard || intent.dodge || observed.warning;
            if (threat && static_cast<int>(rng()%100)<skill.greedPercent) {
                intent.guard=false;
                intent.dodge=false;
                intent.heavy=true;
                if (observed.warning) intent.move={};
            } else if (intent.dodge && static_cast<int>(rng()%100)<skill.missedDodgePercent) {
                intent.dodge=false;
                intent.move={-intent.move.y,intent.move.x};
            }
            commitment=threat ? 22 : 6;
        }
        match.update(step,intent);
        intent.light=intent.heavy=intent.dodge=intent.flare=false;
        if (commitment>0) --commitment;
    }
    return frames*step;
}

} // namespace

bool sampleReplays(const std::filesystem::path& captures) {
    constexpr std::array skills{ReplaySkill{"NOVICE",30,45,38},ReplaySkill{"REGULAR",24,28,24},
                                ReplaySkill{"EXPERT",18,12,10}};
    constexpr std::array difficulties{Difficulty::Story,Difficulty::Standard,Difficulty::Hard};
    constexpr std::array names{"KNIGHT","WAR PRINCESS","WIZARD","SORCERESS"};
    constexpr int trials=3;
    Expedition supplies;
    for (int pass=0;pass<regionCount;++pass) {
        for (int node=1;node<nodeCount;++node) {
            if (!supplies.done(node) && supplies.reachable(node)) supplies.complete(node,100,2);
        }
    }
    if (supplies.crossings!=nodeCount-1 || !supplies.upgrade(Gear::Blade) || !supplies.upgrade(Gear::Coat)) return false;
    supplies.drakeDrivenOff=true;

    std::ofstream report(captures/"replay-results.tsv"), summary(captures/"replay-by-site.tsv");
    std::ofstream boonReport(captures/"replay-boons.tsv");
    if (!report || !summary || !boonReport) return false;
    boonReport << "site\tdifficulty\tskill\tboon\tclears\tbaseline_clears\ttrials\n";
    report << "site\tcharacter\tdifficulty\tskill\ttrial\tresult\tseconds\tdamage\tparries\n";
    summary << "site\tdifficulty\tskill\tclears\ttrials\tclear_percent\tmean_seconds\tmean_damage\n";
    report << std::fixed << std::setprecision(2);
    summary << std::fixed << std::setprecision(2);
    for (int node=1;node<nodeCount;++node) {
        for (const auto difficulty : difficulties) {
            const auto difficultyName=difficultyNames[static_cast<std::size_t>(difficulty)];
            for (const auto& skill : skills) {
                int clears=0;
                std::array<int,boons.size()+1> boonClears{};
                float seconds=0, damage=0;
                for (const auto character : playableCharacters) {
                    supplies.character=character;
                    for (int trial=0;trial<trials;++trial) {
                        // Pair reaction randomness across difficulty, skill and boon loadouts.
                        const auto seed=173u*node+11u*static_cast<unsigned>(character)+static_cast<unsigned>(trial);
                        Battle match(node,supplies,difficulty);
                        const float duration=runReplay(match,skill,seed);
                        auto equipped=supplies;
                        for (std::size_t i=0;i<boons.size();++i) {
                            equipped.boonMask=boonBit(static_cast<Boon>(i));
                            Battle withBoon(node,equipped,difficulty);
                            runReplay(withBoon,skill,seed);
                            boonClears[i]+=withBoon.won;
                        }
                        equipped.boonMask=0;
                        equipped.boonSeed=seed^0x9e3779b9u;
                        std::mt19937 picks(equipped.boonSeed);
                        const int earned=sites[node].region+(node==finalNode);
                        for (int pick=0;pick<earned;++pick)
                            equipped.chooseBoon(equipped.boonOffers()[picks()%boonOfferCount]);
                        Battle withBoons(node,equipped,difficulty);
                        runReplay(withBoons,skill,seed);
                        boonClears.back()+=withBoons.won;
                        clears+=match.won;
                        seconds+=duration;
                        damage+=match.damageTaken;
                        report << sites[node].name << '\t' << names[static_cast<std::size_t>(character)] << '\t'
                               << difficultyName << '\t' << skill.name << '\t' << trial+1 << '\t'
                               << (match.won ? "CLEARED" : match.lost ? "DEFEATED" : "TIMEOUT") << '\t'
                               << duration << '\t' << match.damageTaken << '\t' << match.parries << '\n';
                    }
                }
                const auto attempts=trials*playableCharacters.size();
                summary << sites[node].name << '\t' << difficultyName << '\t' << skill.name << '\t'
                        << clears << '\t' << attempts << '\t' << 100.f*clears/attempts << '\t'
                        << seconds/attempts << '\t' << damage/attempts << '\n';
                for (std::size_t i=0;i<boonClears.size();++i)
                    boonReport << sites[node].name << '\t' << difficultyName << '\t' << skill.name << '\t'
                               << (i<boons.size() ? boons[i].name : "RANDOM LOADOUT") << '\t'
                               << boonClears[i] << '\t' << clears << '\t' << attempts << '\n';
            }
        }
    }
    report.close();
    summary.close();
    boonReport.close();
    return report && summary && boonReport;
}

} // namespace tideward
