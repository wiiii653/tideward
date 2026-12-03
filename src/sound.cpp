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
constexpr std::array<Effect,static_cast<std::size_t>(Event::Count)> effects{{
    {.17f,182,70,.83f,.19f}, {.21f,116,48,.65f,.14f}, {.18f,96,39,.63f,.28f},
    {.32f,139,42,.53f,.31f}, {.45f,690,331,.06f,.23f}, {.20f,340,141,.30f,.19f},
    {.26f,207,167,.13f,.10f}, {.63f,280,913,.22f,.22f}, {.83f,262,497,.04f,.19f},
    {.80f,151,72,.19f,.17f}, {.105f,427,531,.02f,.11f},
    {.32f,134,37,.56f,.40f}, {.51f,172,26,.66f,.43f}, {.26f,78,32,.31f,.29f},
    {.48f,807,439,.035f,.25f}, {.25f,460,208,.16f,.18f}, {.41f,392,990,.03f,.20f},
    {.25f,430,1190,.14f,.24f}, {.39f,960,103,.42f,.34f},
    {.23f,198,84,.58f,.24f}, {.47f,119,42,.49f,.36f},
}};
}

Sound::Sound() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
    SDL_AudioSpec desired{};
    desired.freq = rate;
    desired.format = AUDIO_F32SYS;
    desired.channels = 2;
    desired.samples = 1024;
    desired.callback = callback;
    desired.userdata = this;
    device = SDL_OpenAudioDevice(nullptr,0,&desired,nullptr,0);
    if (!device) return;

    constexpr float beat = .5f;
    constexpr int beats = 32;
    constexpr std::array<float, 8> lows{55,55,65.375f,49,55,55,73.375f,49};
    constexpr std::array<float, 8> bells{220,329.625f,261.625f,293.625f,220,329.625f,293.625f,196};
    constexpr std::array<std::array<float, 8>, regionCount> motifs{{
        {55,55,65.375f,49,55,55,73.375f,49},
        {49,49,58.27f,51.91f,49,73.42f,58.27f,51.91f},
        {41.2f,61.74f,43.65f,46.25f,41.2f,55.f,51.91f,46.25f},
        {46.25f,49.f,58.27f,43.65f,46.25f,61.74f,48.99f,43.65f}
    }};
    coast.resize(static_cast<int>(rate*beat*beats));
    for (auto& track : battle) track.resize(coast.size());
    for (std::size_t i=0;i<coast.size();i++) {
        const float t=static_cast<float>(i)/rate;
        const int beatIndex=static_cast<int>(t/beat);
        const float barTime=std::fmod(t,beat*4);
        const float beatTime=std::fmod(t,beat);
        const float level=std::sin(barTime / (beat*4) * tau*.5f);
        const float fundamental=lows[beatIndex/4];
        const float bell=bells[beatIndex/4];
        const float swell=.018f*level*(note(fundamental,t)+.45f*note(fundamental*1.5f,t));
        const float chime=.039f*std::exp(-barTime*3.4f)*std::min(1.f,barTime*125)
            * (note(bell,barTime)+.26f*note(bell*2.502f,barTime));
        const float drum=.037f*std::exp(-beatTime*12)*note(49*beatTime-21*beatTime*beatTime+39,beatTime);
        const float wash=.009f*level*(noise(static_cast<std::uint32_t>(i/67))*.35f+note(29,t)*.35f);
        coast[i]=swell+chime+wash;
        const float barAttack=std::min(1.f,barTime*125);
        for (int j=0;j<regionCount;j++) {
            const float root=motifs[j][beatIndex/4];
            const float bass=.026f*level*(note(root,barTime)+.39f*note(root*2,barTime));
            const float strike=std::exp(-barTime*(2+j))*barAttack*.032f;
            const float tone=note(root*(j==2 ? 9 : 6),barTime)+.26f*note(root*10.4f,barTime);
            battle[j][i]=drum*(j==1 ? 1.25f : j==2 ? .72f : 1.f)+bass+strike*tone+wash;
        }
    }

    for (std::size_t j=0;j<effects.size();j++) {
        const auto effect=effects[j];
        auto& sample=samples[j];
        sample.resize(static_cast<int>(rate*effect.length));
        for (std::size_t i=0;i<sample.size();i++) {
            const float t=static_cast<float>(i)/rate, phase=t/effect.length;
            const float oscillator=std::sin(tau*t*(effect.from+(effect.to-effect.from)*phase*.5f));
            const float attack=std::min(1.f,phase*18);
            const float tail=(1-phase)*(1-phase);
            const float crunch = j==static_cast<std::size_t>(Event::Finish)
                ? note(27,t)*.45f + noise(static_cast<std::uint32_t>(i/19))*std::exp(-t*18)*.5f : 0;
            sample[i]=effect.gain*attack*tail
                *(oscillator*(1-effect.distortion)+noise(static_cast<std::uint32_t>(i))*effect.distortion+crunch);
        }
    }
    SDL_PauseAudioDevice(device,0);
}

Sound::~Sound() { if (device) SDL_CloseAudioDevice(device); }

void Sound::play(Event event) {
    if (!device) return;
    SDL_LockAudioDevice(device);
    auto slot=std::find_if(voices.begin(),voices.end(),[](const Voice& v) { return !v.active; });
    if (slot==voices.end()) slot=voices.begin();
    *slot={event,0,true};
    SDL_UnlockAudioDevice(device);
}

void Sound::intensity(bool active, int chapter) {
    if (!device) return;
    SDL_LockAudioDevice(device);
    fighting=active;
    region=chapter;
    SDL_UnlockAudioDevice(device);
}

void Sound::volume(int music, int effects) {
    if (!device) return;
    SDL_LockAudioDevice(device);
    musicLevel=music/10.f;
    effectLevel=effects/10.f;
    SDL_UnlockAudioDevice(device);
}

void Sound::callback(void* context, Uint8* stream, int bytes) {
    static_cast<Sound*>(context)->mix(reinterpret_cast<float*>(stream), bytes / (2 * sizeof(float)));
}

void Sound::mix(float* output, int frames) {
    for (int i=0;i<frames;i++) {
        blend+=((fighting ? 1.f : 0.f)-blend)*.00011f;
        const float music=(coast[position]*(1-blend)+battle[region][position]*blend)*musicLevel;
        float effect=0;
        for (auto& voice : voices) {
            if (!voice.active) continue;
            const auto& clip=samples[static_cast<std::size_t>(voice.event)];
            effect+=clip[voice.sample++];
            voice.active=voice.sample<clip.size();
        }
        output[i*2]=std::clamp(music+effect*effectLevel,-1.f,1.f);
        output[i*2+1]=std::clamp(music*.97f+effect*effectLevel,-1.f,1.f);
        position=(position+1)%coast.size();
    }
}

}
