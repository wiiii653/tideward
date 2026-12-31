#include "sound.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tideward {
namespace {
constexpr float tau = 6.28318530718f;

float note(float frequency, float time) { return std::sin(tau * frequency * time); }

float noise(std::uint32_t value) {
    value = (value ^ 61u) ^ (value >> 16);
    value *= 9u;
    value ^= value >> 4;
    value *= 0x27d4eb2du;
    value ^= value >> 15;
    return static_cast<float>(value & 65535u) / 32768.f - 1;
}

struct Effect { float length, from, to, distortion, gain; };
constexpr Effect effects[]{
    {.17f,182,70,.83f,.19f}, {.21f,116,48,.65f,.14f}, {.18f,96,39,.63f,.28f},
    {.32f,139,42,.53f,.31f}, {.45f,690,331,.06f,.23f}, {.20f,340,141,.30f,.19f},
    {.26f,207,167,.13f,.10f}, {.63f,280,913,.22f,.22f}, {.83f,262,497,.04f,.19f},
    {.80f,151,72,.19f,.17f}, {.105f,427,531,.02f,.11f},
    {.32f,134,37,.56f,.40f}, {.51f,172,26,.66f,.43f}, {.26f,78,32,.31f,.29f},
    {.48f,807,439,.035f,.25f}, {.25f,460,208,.16f,.18f}, {.41f,392,990,.03f,.20f},
    {.25f,430,1190,.14f,.24f}, {.39f,960,103,.42f,.34f},
    {.23f,198,84,.58f,.24f}, {.47f,119,42,.49f,.36f},
    {.15f,376,125,.52f,.18f}, // War Princess
    {.10f,521,244,.44f,.16f}, {.21f,158,472,.60f,.19f}, // Jab and rising cut
    {.24f,243,118,.79f,.17f}, {.58f,91,24,.62f,.44f}, // Low sweep and broken ground
    {.46f,132,275,.37f,.25f}, {.38f,371,573,.47f,.24f}, // Flood and cinders
    {.54f,192,361,.29f,.22f}, {.52f,247,493,.13f,.24f}, // Current and gaze
    {.46f,680,345,.15f,.23f}, // Mirror Warden
    {.77f,80,164,.48f,.27f}, {.63f,424,87,.22f,.28f}, // Drake breath windup and dive lock
    {.53f,113,35,.60f,.43f}, {.52f,106,38,.85f,.37f}, // Landing and fire
    {.79f,164,92,.10f,.29f}, // Boss phase
};
static_assert(std::size(effects)==static_cast<std::size_t>(Event::Count));

bool isWarning(Event event) {
    return event==Event::Warning || (event>=Event::FloodWarning && event<=Event::DrakeDive)
        || event==Event::BossPhase;
}

bool isImpact(Event event) {
    switch (event) {
    case Event::Hit:
    case Event::HeavyHit:
    case Event::Hurt:
    case Event::Block:
    case Event::Finish:
    case Event::BodyFall:
    case Event::Quake:
    case Event::DrakeLanding:
        return true;
    default:
        return false;
    }
}

float bellNote(float frequency, float time) {
    if (time<0) return 0;
    return std::min(time*270,1.f)*std::exp(-time*12)
        * (note(frequency,time)+.34f*note(frequency*2.39f,time)+.14f*note(frequency*3.71f,time));
}

void synthesize(std::vector<float>& clip, Event event, int rate) {
    const auto effect=effects[static_cast<std::size_t>(event)];
    const bool impact=isImpact(event);
    const bool stinger=event==Event::Parry || event==Event::Win || event==Event::BossPhase;
    const int dryLength=static_cast<int>(rate*effect.length);
    constexpr std::array delays{.031f,.059f,.089f};
    constexpr std::array reflections{.18f,.11f,.07f};
    clip.resize(dryLength+(impact || stinger ? static_cast<int>(rate*delays.back()) : 0));
    float grain=0;
    for (int i=0;i<dryLength;++i) {
        const float t=static_cast<float>(i)/rate, phase=t/effect.length;
        const float sweep=std::sin(tau*t*(effect.from+(effect.to-effect.from)*phase*.5f));
        const float raw=noise(static_cast<std::uint32_t>(i));
        grain+=(raw-grain)*(event==Event::DrakeFire ? .10f : .23f);
        const float fade=(1-phase)*(1-phase);
        const float onset=std::min(t*(impact ? 480.f : 180.f),1.f);
        float sample=0;
        if (impact) {
            const float low=std::sin(tau*(effect.to*.76f*t+(effect.from-effect.to)*.010f*(1-std::exp(-t*48))));
            const float weight=event==Event::Block ? .17f : .66f;
            const float strike=std::exp(-t*38)*(.72f*(raw-grain)+.28f*note(effect.from*6.8f,t));
            const float body=weight*low*std::exp(-t*15.f)+.27f*sweep*std::exp(-t*9);
            sample=onset*fade*(body+strike+.48f*grain*std::exp(-t*12));
        } else if (event==Event::Parry) {
            sample=.88f*bellNote(1046.5f,t)+.63f*bellNote(1568.f,t-.045f);
        } else if (event==Event::Win) {
            sample=.64f*bellNote(392,t)+.63f*bellNote(493.88f,t-.095f)+.72f*bellNote(587.33f,t-.19f);
        } else if (event==Event::BossPhase) {
            sample=.54f*bellNote(293.66f,t)+.64f*bellNote(207.65f,t-.12f)
                +.68f*bellNote(146.83f,t-.25f)+.28f*std::exp(-t*5.f)*note(49,t);
        } else {
            const float texture=event==Event::DrakeFire ? 1.65f*grain+.20f*raw : .77f*grain+.23f*raw;
            const float tone=sweep+.24f*std::sin(tau*t*(effect.from*2.11f+(effect.to-effect.from)*phase));
            sample=onset*fade*(tone*(1-effect.distortion)+texture*effect.distortion);
        }
        const float release=stinger ? std::min((effect.length-t)*25,1.f) : 1.f;
        clip[i]=sample*effect.gain*release;
    }
    if (impact || stinger) {
        for (int i=static_cast<int>(clip.size())-1;i>=0;--i) {
            for (std::size_t tap=0;tap<delays.size();++tap) {
                const int source=i-static_cast<int>(rate*delays[tap]);
                if (source>=0 && source<dryLength) clip[i]+=clip[source]*reflections[tap];
            }
        }
    }
}
}

Sound::Sound(bool captureMode) : offline(captureMode) {
    if (!offline && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
    SDL_AudioSpec desired{};
    desired.freq = rate;
    desired.format = AUDIO_F32SYS;
    desired.channels = 2;
    desired.samples = 1024;
    desired.callback = callback;
    desired.userdata = this;
    if (!offline) device = SDL_OpenAudioDevice(nullptr,0,&desired,nullptr,0);
    if (!device && !offline) return;

    constexpr float beat = .5f;
    constexpr int beats = 32;
    constexpr std::array<float, 8> bells{220,329.625f,261.625f,293.625f,220,329.625f,293.625f,196};
    constexpr std::array<std::array<float, 8>, regionCount> motifs{{
        {55,55,65.375f,49,55,55,73.375f,49},
        {49,49,58.27f,51.91f,49,73.42f,58.27f,51.91f},
        {41.2f,61.74f,43.65f,46.25f,41.2f,55.f,51.91f,46.25f},
        {46.25f,49.f,58.27f,43.65f,46.25f,61.74f,48.99f,43.65f}
    }};
    const auto length=static_cast<std::size_t>(rate*beat*beats);
    climaxDrums.resize(length);
    for (auto& track : chart) track.resize(length);
    for (auto& track : battle) track.resize(length);
    for (std::size_t i=0;i<length;i++) {
        const float t=static_cast<float>(i)/rate;
        const int beatIndex=static_cast<int>(t/beat);
        const float barTime=std::fmod(t,beat*4);
        const float beatTime=std::fmod(t,beat);
        const float level=std::sin(barTime / (beat*4) * tau*.5f);
        const float drum=.037f*std::exp(-beatTime*12)*note(49*beatTime-21*beatTime*beatTime+39,beatTime);
        const float wash=.009f*level*(noise(static_cast<std::uint32_t>(i/67))*.35f+note(29,t)*.35f);
        const float step=beat*.25f;
        const int subdivision=static_cast<int>(t/step)%8;
        const float subTime=std::fmod(t,step);
        const float drumOnset=std::min(subTime*680,1.f);
        const float kick=subdivision==0 || subdivision==3 || subdivision==6
            ? .055f*std::exp(-subTime*31)*note(122-325*subTime,subTime) : 0;
        const float rattle=(subdivision==2 || subdivision==7 ? .023f : .01f)
            *std::exp(-subTime*55)*noise(static_cast<std::uint32_t>(i/3+553));
        climaxDrums[i]=drumOnset*(kick+rattle);
        const float barAttack=std::min(1.f,barTime*125);
        for (int j=0;j<regionCount;j++) {
            const float root=motifs[j][beatIndex/4];
            const float bell=j==0 ? bells[beatIndex/4] : root*(j==2 ? 3 : 4);
            const float swell=.018f*level*(note(root,barTime)+.45f*note(root*1.5f,barTime));
            const float chime=.035f*std::exp(-barTime*(2.8f+.45f*j))*barAttack
                *(note(bell,barTime)+.26f*note(bell*(j==3 ? 3.006f : 2.502f),barTime));
            chart[j][i]=swell+chime+wash;
            const float bass=.026f*level*(note(root,barTime)+.39f*note(root*2,barTime));
            const float strike=std::exp(-barTime*(2+j))*barAttack*.032f;
            const float tone=note(root*(j==2 ? 9 : 6),barTime)+.26f*note(root*10.4f,barTime);
            battle[j][i]=drum*(j==1 ? 1.25f : j==2 ? .72f : 1.f)+bass+strike*tone+wash;
        }
    }

    for (std::size_t j=0;j<std::size(effects);j++) synthesize(samples[j],static_cast<Event>(j),rate);
    if (device) SDL_PauseAudioDevice(device,0);
}

Sound::~Sound() { if (device) SDL_CloseAudioDevice(device); }

void Sound::play(Event event) {
    if (!device && !offline) return;
    if (device) SDL_LockAudioDevice(device);
    auto slot=std::find_if(voices.begin(),voices.end(),[](const Voice& v) { return !v.active; });
    if (slot==voices.end())
        slot=std::find_if(voices.begin(),voices.end(),[](const Voice& v) { return !isWarning(v.event); });
    if (slot==voices.end() && isWarning(event)) slot=voices.begin();
    if (slot==voices.end()) {
        if (device) SDL_UnlockAudioDevice(device);
        return;
    }
    *slot={event,0,true};
    if (device) SDL_UnlockAudioDevice(device);
}

void Sound::intensity(bool active, int chapter, bool finalPhase) {
    if (!device && !offline) return;
    if (device) SDL_LockAudioDevice(device);
    fighting=active;
    climax=active && finalPhase;
    region=chapter;
    if (device) SDL_UnlockAudioDevice(device);
}

void Sound::volume(int music, int effects, int warnings) {
    if (!device && !offline) return;
    if (device) SDL_LockAudioDevice(device);
    musicLevel=music/10.f;
    effectLevel=effects/10.f;
    warningLevel=warnings/10.f;
    if (device) SDL_UnlockAudioDevice(device);
}

void Sound::capture(float* output, int frames) {
    if (offline) mix(output,frames);
}

void Sound::callback(void* context, Uint8* stream, int bytes) {
    static_cast<Sound*>(context)->mix(reinterpret_cast<float*>(stream), bytes / (2 * sizeof(float)));
}

void Sound::mix(float* output, int frames) {
    for (int i=0;i<frames;i++) {
        blend+=((fighting ? 1.f : 0.f)-blend)*.00011f;
        climaxBlend+=((climax ? 1.f : 0.f)-climaxBlend)*.00011f;
        combatDrive=std::clamp(combatDrive+(fighting ? 1.f : -4.f)/(rate*18.f),0.f,1.f);
        float effect=0, warning=0;
        bool cueActive=false;
        for (auto& voice : voices) {
            if (!voice.active) continue;
            const auto& clip=samples[static_cast<std::size_t>(voice.event)];
            const float sample=clip[voice.sample++];
            if (isWarning(voice.event)) {
                warning+=sample;
                cueActive=true;
            } else effect+=sample;
            voice.active=voice.sample<clip.size();
        }
        const float targetDuck=cueActive ? warningLevel : 0.f;
        warningDuck+=(targetDuck-warningDuck)*(targetDuck>warningDuck ? .006f : .00018f);
        const float drive=blend*(.18f+.53f*combatDrive)+.29f*climaxBlend;
        const float music=(chart[region][position]*(1-blend)+battle[region][position]*blend
            +climaxDrums[position]*drive)*musicLevel*(1-.60f*warningDuck);
        const float foreground=effect*effectLevel*(1-.48f*warningDuck)+warning*warningLevel;
        output[i*2]=std::clamp(music+foreground,-1.f,1.f);
        output[i*2+1]=std::clamp(music*.97f+foreground,-1.f,1.f);
        position=(position+1)%climaxDrums.size();
    }
}

}
