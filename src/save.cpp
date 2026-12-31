#include "game.hpp"
#include "options.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <sstream>
#include <string>

namespace tideward {

template <typename UInt>
static bool readUnsigned(std::istream& file, UInt& value) {
    std::string token;
    if (!(file >> token)) return false;
    const auto parsed=std::from_chars(token.data(),token.data()+token.size(),value);
    return parsed.ec==std::errc{} && parsed.ptr==token.data()+token.size();
}

bool load(const std::filesystem::path& path, Expedition& result) {
    std::ifstream file(path);
    std::string magic;
    Expedition entry;
    if (!(file >> magic) || !readUnsigned(file,entry.cleared)
        || !(file >> entry.health >> entry.salvage >> entry.flares >> entry.crossings)) return false;
    const bool legacy = magic == "TIDEWARD-1";
    const bool hasBoons = magic == "TIDEWARD-9";
    const bool hasTechnique = magic == "TIDEWARD-8" || hasBoons;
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
    if (hasBoons) {
        auto& stats=entry.stats;
        if (!readUnsigned(file,entry.boonSeed) || !readUnsigned(file,entry.boonMask)
            || !(file >> entry.tidecallerWins) || !readUnsigned(file,stats.defeats)
            || !readUnsigned(file,stats.parries) || !readUnsigned(file,stats.ripostes)
            || !readUnsigned(file,stats.executions) || !readUnsigned(file,stats.flaresUsed)
            || !readUnsigned(file,stats.playTicks)) return false;
        if (entry.boonMask>allBoons || entry.ownedBoons()>entry.clearedBosses()
            || entry.tidecallerWins<0 || entry.tidecallerWins>2
            || (entry.tidecallerWins>0 && !entry.hasBoon(Boon::Tidecaller))) return false;
    }
    file >> std::ws;
    if (!file.eof() || file.bad()) return false;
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
    const auto& stats=expedition.stats;
    contents << "TIDEWARD-9\n" << expedition.cleared << ' ' << expedition.health << ' '
             << expedition.salvage << ' ' << expedition.flares << ' ' << expedition.crossings << ' '
             << expedition.blade << ' ' << expedition.coat << ' ' << expedition.lastSite << ' '
             << expedition.drakeDrivenOff << ' ' << static_cast<int>(expedition.character) << ' '
             << expedition.warpstoneDelivered << ' ' << expedition.vitalityRank << ' '
             << static_cast<int>(expedition.technique) << ' ' << expedition.boonSeed << ' '
             << expedition.boonMask << ' ' << expedition.tidecallerWins << ' '
             << stats.defeats << ' ' << stats.parries << ' ' << stats.ripostes << ' ' << stats.executions << ' '
             << stats.flaresUsed << ' ' << stats.playTicks << '\n';
    return persist(path, contents.str());
}

bool load(const std::filesystem::path& path, Options& options) {
    std::ifstream file(path);
    std::string magic;
    Options entry;
    int fullscreen, shake, gore;
    constexpr std::array versions{"TIDEWARD-OPTIONS-1","TIDEWARD-OPTIONS-2","TIDEWARD-OPTIONS-3",
        "TIDEWARD-OPTIONS-4","TIDEWARD-OPTIONS-5","TIDEWARD-OPTIONS-6","TIDEWARD-OPTIONS-7"};
    if (!(file >> magic >> entry.music >> entry.effects >> fullscreen >> shake >> gore)
        || entry.music < 0 || entry.music > 10 || entry.effects < 0 || entry.effects > 10
        || fullscreen < 0 || fullscreen > 1 || shake < 0 || shake > 1 || gore < 0 || gore > 1) return false;
    const auto format=std::find(versions.begin(),versions.end(),magic);
    if (format==versions.end()) return false;
    const auto version=format-versions.begin()+1;
    entry.fullscreen = fullscreen != 0;
    entry.shake = shake != 0;
    entry.gore = gore != 0;
    if (version>=2) {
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
    if (version>=4) {
        int reduceFlashes;
        if (!(file >> reduceFlashes >> entry.warnings) || reduceFlashes<0 || reduceFlashes>1
            || entry.warnings<0 || entry.warnings>10) return false;
        entry.reduceFlashes=reduceFlashes!=0;
    }
    if (version>=5) {
        int pixelArt;
        if (!(file >> pixelArt) || pixelArt<0 || pixelArt>1) return false;
        entry.pixelArt=pixelArt!=0;
    }
    if (version>=6) {
        int hudText, crt;
        if (!(file >> hudText >> crt) || hudText<0 || hudText>1 || crt<0 || crt>1) return false;
        entry.hudText=static_cast<HudText>(hudText);
        entry.crt=crt!=0;
    }
    if (version>=7) {
        int characterPixels;
        if (!(file >> characterPixels) || characterPixels<0 || characterPixels>=static_cast<int>(characterPixelNames.size())) return false;
        entry.characterPixels=static_cast<CharacterPixels>(characterPixels);
    }
    if (version>=3) {
        for (auto& key : entry.keys) if (!(file >> key) || key<0 || key>=512) return false;
        for (auto& button : entry.buttons) if (!(file >> button) || button<0 || button>32) return false;
    }
    if (version>=6) {
        file >> std::ws;
        if (!file.eof() || file.bad()) return false;
    }
    options = entry;
    return true;
}

bool save(const std::filesystem::path& path, const Options& options) {
    std::ostringstream contents;
    // Format 7 is format 6 plus Character Pixels.
    contents << "TIDEWARD-OPTIONS-7\n" << options.music << ' ' << options.effects << ' '
             << options.fullscreen << ' ' << options.shake << ' ' << options.gore << ' '
             << static_cast<int>(options.difficulty) << ' ' << options.integerScale << ' '
             << options.vsync << ' ' << options.accessibleColors << ' ' << options.reduceFlashes << ' ' << options.warnings << ' '
             << options.pixelArt << ' ' << static_cast<int>(options.hudText) << ' ' << options.crt << ' '
             << static_cast<int>(options.characterPixels);
    for (const int key : options.keys) contents << ' ' << key;
    for (const int button : options.buttons) contents << ' ' << button;
    contents << '\n';
    return persist(path, contents.str());
}

} // namespace tideward
