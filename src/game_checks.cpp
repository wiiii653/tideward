#include "game.hpp"
#include "options.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>

namespace tideward {
using E=EnemyType;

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
    gorgon.health=gorgon.maxHealth*.60f;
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

static bool testBoons(const std::filesystem::path& path) {
    Expedition run;
    for (const int node : {1,4,2,5,floodgate,9,12,10,13,16,17}) run.complete(node,100,2);
    run.technique=Technique::Flow;
    run.character=Character::Sorceress;
    {
        std::ofstream old(path);
        old << "TIDEWARD-8\n" << run.cleared << ' ' << run.health << ' ' << run.salvage << ' '
            << run.flares << ' ' << run.crossings << " 0 0 " << run.lastSite << " 0 3 0 0 1\n";
    }
    Expedition migrated;
    if (!load(path,migrated) || migrated.character!=run.character || migrated.technique!=run.technique
        || migrated.boonMask || migrated.pendingBoonRegion()!=0 || migrated.stats.defeats
        || migrated.stats.parries || migrated.stats.ripostes || migrated.stats.executions
        || migrated.stats.flaresUsed || migrated.stats.playTicks) return false;

    migrated.boonSeed=204781769u;
    const auto offers=migrated.boonOffers();
    if (offers[0]==offers[1] || offers[0]==offers[2] || offers[1]==offers[2]
        || !migrated.chooseBoon(offers[1]) || migrated.chooseBoon(offers[1]) || migrated.pendingBoonRegion()!=1)
        return false;
    migrated.stats={2,12,10,8,7,362341};
    Expedition reload;
    if (!save(path,migrated) || !load(path,reload) || reload.boonSeed!=migrated.boonSeed
        || reload.boonMask!=boonBit(offers[1]) || reload.boonOffers()!=migrated.boonOffers()
        || reload.stats.defeats!=2 || reload.stats.parries!=12 || reload.stats.ripostes!=10
        || reload.stats.executions!=8 || reload.stats.flaresUsed!=7 || reload.stats.playTicks!=362341
        || !reload.chooseBoon(reload.boonOffers()[0]) || reload.pendingBoonRegion()!=-1) return false;
    for (const auto mask : {boonBit(Boon::Count),std::uint16_t{7}}) {
        reload.boonMask=mask;
        if (!save(path,reload) || load(path,run)) return false;
    }
    {
        std::ofstream invalid(path);
        invalid << "TIDEWARD-9\n1 100 0 2 0 0 0 0 0 0 0 0 0 0 -1 0 0 0 0 0 0 0\n";
    }
    if (load(path,run)) return false;
    {
        std::ofstream invalid(path);
        invalid << "TIDEWARD-9\n1 100 0 2 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 -1\n";
    }
    if (load(path,run)) return false;

    constexpr float step=1.f/120;
    Expedition supplies;
    supplies.boonMask=boonBit(Boon::SecondWind)|boonBit(Boon::Slipstream);
    Battle field(1,supplies);
    field.player.health=5;
    const auto hit=[&] {
        field.player.cooldown=0;
        field.surges.push_back({field.player.position,.917f,45,TerrainHazard::Flood});
        for (int i=0;i<12;++i) field.update(step,{});
    };
    hit();
    if (field.lost || field.player.health!=1) return false;
    hit();
    if (!field.lost) return false;
    Battle dodge(1,supplies);
    Input input;
    input.dodge=true;
    dodge.update(step,input);
    if (dodge.player.action!=Action::Dodge || dodge.stamina!=82) return false;
    supplies.boonMask=boonBit(Boon::Tidecaller);
    for (const int site : {1,4,2}) supplies.complete(site,100,0);
    return supplies.tidecallerWins==0 && supplies.flares==1;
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
        || preferences.integerScale || preferences.accessibleColors || preferences.reduceFlashes || !preferences.pixelArt
        || preferences.hudText!=HudText::Normal || preferences.crt) return false;
    preferences.difficulty=Difficulty::Hard;
    preferences.vsync=false;
    preferences.integerScale=true;
    preferences.accessibleColors=true;
    preferences.reduceFlashes=true;
    preferences.warnings=4;
    preferences.pixelArt=false;
    preferences.hudText=HudText::Large;
    preferences.crt=true;
    Options reloaded;
    if (!save(settings,preferences) || !load(settings,reloaded) || reloaded.difficulty!=Difficulty::Hard
        || reloaded.vsync || !reloaded.integerScale || !reloaded.accessibleColors || !reloaded.reduceFlashes || reloaded.warnings!=4
        || reloaded.pixelArt || reloaded.hudText!=HudText::Large || !reloaded.crt) return false;
    {
        // Version 4 preferences predate Pixel Art and turn it on.
        std::ofstream previous(settings);
        previous << "TIDEWARD-OPTIONS-4\n6 7 0 1 1 1 0 1 0 1 5";
        for (std::size_t i=0;i<bindingCount;++i) previous << ' ' << 4+i;
        for (std::size_t i=0;i<padBindingCount;++i) previous << ' ' << i;
        previous << '\n';
    }
    Options previous;
    if (!load(settings,previous) || !previous.pixelArt || !previous.reduceFlashes || previous.warnings!=5) return false;

    for (const int version : {2,3,5,6}) {
        {
            std::ofstream fixture(settings);
            fixture << "TIDEWARD-OPTIONS-" << version << "\n6 7 0 1 1 1 0 1 0";
            if (version>=5) fixture << " 1 5 0";
            if (version==6) fixture << " 2 0";
            if (version>=3) {
                for (std::size_t i=0;i<bindingCount;++i) fixture << ' ' << 4+i;
                for (std::size_t i=0;i<padBindingCount;++i) fixture << ' ' << i;
            }
            fixture << '\n';
        }
        if (version==6) {
            if (load(settings,previous)) return false;
        } else if (!load(settings,previous) || previous.pixelArt!=(version<5)
            || previous.hudText!=HudText::Normal || previous.crt) return false;
    }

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

// A finisher kill records one of the hero's two executions, and consecutive kills alternate.
static bool testExecutions() {
    constexpr float step=1.f/120;
    for (const auto character : playableCharacters) {
        Expedition hero;
        hero.character=character;
        Battle battle(1,hero);
        battle.enemies.resize(1);
        battle.enemies.push_back(battle.enemies.front());
        const int first=1+2*static_cast<int>(character);
        std::array<int,2> moves{};
        for (std::size_t k=0;k<moves.size();++k) {
            for (std::size_t i=k;i<battle.enemies.size();++i) {
                auto& body=battle.enemies[i].body;
                body.position=battle.player.position+(i==k ? Vec{60,0} : Vec{-170,0});
                body.health=body.maxHealth=200;
                body.action=Action::Breathe;
                body.timer=-10;
            }
            auto& target=battle.enemies[k].body;
            battle.stamina=100;
            Input input;
            input.light=true;
            battle.update(step,input);
            for (int i=0;i<60 && !battle.canLink();++i) battle.update(step,{});
            const float follow=attackProfile(Action::Light,character)->follow;
            for (int i=0;i<60 && battle.player.timer<follow;++i) battle.update(step,{});
            if (!battle.canLink() || target.execution!=0) return false;
            target.health=1;
            input={};
            input.heavy=true;
            battle.update(step,input);
            if (battle.player.action!=Action::Finisher) return false;
            for (int i=0;i<60;++i) battle.update(step,{});
            moves[k]=target.execution;
            if (target.health>0 || moves[k]<first || moves[k]>first+1 || battle.executions!=static_cast<int>(k+1)) return false;
            for (int i=0;i<90;++i) battle.update(step,{});
        }
        if (moves[0]==moves[1]) return false;
    }
    return true;
}

static bool testCorruptCheckpoints(const std::filesystem::path& directory) {
    constexpr std::array fields{
        "1 100 0 2 0", "1 100 0 2 0 0 0", "1 100 0 2 0 0 0 0 0",
        "1 100 0 2 0 0 0 0 0 0", "1 100 0 2 0 0 0 0 0 0 0",
        "1 100 0 2 0 0 0 0 0 0 0 0", "1 100 0 2 0 0 0 0 0 0 0 0",
        "1 100 0 2 0 0 0 0 0 0 0 0 0", "1 100 0 2 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0"
    };
    const auto path=directory/"corrupt.dat";
    const auto write=[&](const std::string& data) {
        std::ofstream file(path,std::ios::binary);
        file << data;
        file.close();
        return static_cast<bool>(file);
    };
    for (std::size_t i=0;i<fields.size();++i) {
        const auto header="TIDEWARD-"+std::to_string(i+1)+"\n";
        const auto valid=header+fields[i];
        Expedition entry;
        if (!write(valid) || !load(path,entry)) return false;
        entry.health=73;
        for (std::size_t bytes=0;bytes<valid.size();++bytes) {
            if (!write(valid.substr(0,bytes)) || load(path,entry) || entry.health!=73) return false;
        }
        for (auto mask : {"-18446744073709551615","18446744073709551616","1x"})
            if (!write(header+mask+(fields[i]+1)) || load(path,entry) || entry.health!=73) return false;
        if (!write(valid+" trailing garbage") || load(path,entry) || entry.health!=73) return false;
    }
    return true;
}

static bool testChallenges() {
    constexpr float step=1.f/120;
    Battle noFlares(1,{},Difficulty::Standard,Challenge::NoFlares);
    Input flare;
    flare.flare=true;
    noFlares.update(step,flare);
    if (noFlares.flares!=0 || !noFlares.events.empty()) return false;
    Battle oneHit(1,{},Difficulty::Story,Challenge::OneHit);
    oneHit.surges.push_back({oneHit.player.position,.917f,45.f,TerrainHazard::Flood});
    oneHit.update(step,{});
    if (!oneHit.lost || oneHit.player.health!=0) return false;
    Battle timed(1,{},Difficulty::Standard,Challenge::Timed);
    timed.time=challengeTime-step*.5f;
    timed.update(step,{});
    return timed.lost && !timed.won && timed.player.health>0;
}

static bool testWalking() {
    constexpr float step=1.f/120;
    for (float direction : {-1.f,1.f}) {
        Battle battle(1,{});
        auto& player=battle.player;
        player.position={480,348};
        for (auto& enemy : battle.enemies) enemy.body.position=player.position+Vec{300*direction,0};

        battle.update(step,Input{{direction,0}});
        if (direction*player.facing.x<=0 || player.walkPhase<=0) return false;
        const float forwardPhase=player.walkPhase;
        Input retreat{{-direction,0}};
        retreat.guard=true;
        battle.update(step,retreat);
        if (direction*player.facing.x<=0 || player.walkPhase>=forwardPhase) return false;

        const float stoppedPhase=player.walkPhase, idleMotion=player.gait;
        battle.update(step,{});
        if (player.walkPhase!=stoppedPhase || player.gait<=idleMotion) return false;
    }
    return true;
}

bool selfTest(const std::filesystem::path& directory) {
    if (!testVariants() || !testCombatOptions(directory) || !testCorruptCheckpoints(directory) || !testChallenges()
        || !testExecutions() || !testWalking()) return false;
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
    if (!testFortification(path) || !testBoons(path) || !testCasters(path)) return false;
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
    gorgon.enemies.front().body.health=gorgon.enemies.front().body.maxHealth*.25f;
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
