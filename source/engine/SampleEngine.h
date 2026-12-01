#pragma once
#include "FactorySounds.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include <atomic>

namespace tg
{
// Ce qu'un preset charge : un son (ou un kit de 8 sons) + son comportement.
struct Instrument
{
    SoundPtr main;
    std::array<SoundPtr, 8> kit;   // utilisé si isKit (notes 36 à 43, puis répété par octave)
    // instrument multi-échantillonné (soundfonts, séries de notes) : une zone par plage de touches
    struct Zone { int lo = 0, hi = 127; SoundPtr sound; };
    std::vector<Zone> zones;
    bool isKit = false;
    bool oneShot = false;          // drums / FX : la note joue jusqu'au bout
    int transpose = 0;
};
using InstrumentPtr = std::shared_ptr<const Instrument>;

// Valeurs lues une fois par bloc (copie simple, pas d'allocation)
struct VoiceParams
{
    float attackMs = 4, decayMs = 320, sustain = 0.72f, releaseMs = 380;
    float pitch = 0, glideMs = 120, decay808Ms = 1200, velocitySens = 1;
    float start = 0, end = 1, crossfade = 0.5f;
    bool loop = false, reverse = false;
    int voiceMode = 0; // 0 poly, 1 mono, 2 legato
    float punchDb = 0, tAttackMs = 12, tHoldMs = 80, sustainDb = 0, tMix = 1;
    int maxVoices = 32;
    float strumMs = 0;   // accords égrenés (harpe, banjo, ukulélé…)
};

class SampleEngine
{
public:
    static constexpr int kMaxVoices = 64;

    void prepare (double sampleRate, int maxBlock);
    void setInstrument (InstrumentPtr inst);   // thread message
    InstrumentPtr getInstrument() const;

    // thread audio
    void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const VoiceParams& p);
    void allNotesOff();

    int activeVoices() const noexcept { return numActive.load(); }

private:
    struct Voice
    {
        bool active = false, released = false;
        int note = -1;
        float vel = 1;
        const SoundData* sound = nullptr;
        double pos = 0, inc = 1, targetInc = 1;
        double ageSamples = 0;
        juce::ADSR adsr;
        uint64_t order = 0;
        bool oneShot = false;
        bool is808 = false;
        float releaseFade = 1.f;
    };

    void startNote (int note, float vel, const VoiceParams& p);
    void stopNote (int note, const VoiceParams& p);
    void renderVoice (Voice& v, float* L, float* R, int n, const VoiceParams& p);
    double incFor (const SoundData& s, int note, const VoiceParams& p, int transpose) const;
    const SoundData* soundFor (const Instrument& inst, int note, int& rootOut) const;

    double sr = 48000.0;
    std::array<Voice, kMaxVoices> voices;
    uint64_t counter = 0;
    std::atomic<int> numActive { 0 };

    juce::SpinLock instLock;
    InstrumentPtr pending, current;   // pending écrit par le thread message
    bool held[128] {};
    int lastNote = -1;

    // notes d'accord retardées par le strum (file fixe, sans allocation)
    struct Pending { int note = -1; float vel = 0; int64_t due = 0; bool released = false; };
    std::array<Pending, 64> strumQueue {};
    int64_t clock = 0, lastOnTime = -1000000;
    int chordIndex = 0;
};
} // namespace tg
