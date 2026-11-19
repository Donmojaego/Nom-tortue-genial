#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <vector>

namespace tg
{
// Effets de performance de la page Session (mode MODULATION).
// 0 Original, 1 Phaser, 2 Doubler, 3 Stutter, 4 Chop A (1/4), 5 Chop B (1/8), 6 Pitch Down, 7 Auto Pan
struct SessionParams
{
    int effect = 0;
    int phaserRate = 2; float phaserDepth = 0.7f, phaserMix = 0.5f;
    float dblDelayMs = 18, dblDetune = 9, dblWidth = 0.8f;
    int stutDiv = 2; float stutLength = 0.8f, stutMix = 1;
    int chopADiv = 1, chopBDiv = 2; float chopDepth = 1, chopSmoothMs = 4;
    float pitchRange = 12, pitchTimeMs = 450, pitchCurve = 0.5f;
    int panRate = 2; float panDepth = 0.9f, panPhaseDeg = 0;
    double bpm = 120, ppq = 0; bool playing = false;
};

class SessionFx
{
public:
    static constexpr int kNumEffects = 8;

    void prepare (double sampleRate, int maxBlock);   // alloue toutes les mémoires (hors thread audio)
    void requestReset() noexcept { resetRequested = true; }   // changement de preset / transport
    void process (juce::AudioBuffer<float>& buffer, const SessionParams& p);   // thread audio, sans allocation

    int currentEffect() const noexcept { return cur; }

private:
    void activate (int fx, const SessionParams& p);
    void render (int fx, const float* inL, const float* inR, float* outL, float* outR, int n, const SessionParams& p, double beat0);
    void resetAll();

    double sr = 48000;
    int maxBlock = 512;
    int cur = 0, prev = 0;
    float fade = 1.f;          // progression du fondu prev → cur (1 = terminé)
    float fadeStep = 0.f;
    std::atomic<bool> resetRequested { false };
    bool wasPlaying = false;
    double freeBeat = 0;

    juce::AudioBuffer<float> inBuf, bufA, bufB;

    // Phaser
    float apState[2][6] {}; float phFb[2] {};
    // Doubler
    std::vector<float> dblLine; int dblWrite = 0; int dblSize = 0; double dblLfo = 0;
    // Stutter : capture de la première tranche puis répétition
    std::vector<float> capL, capR; int capSize = 0; int stutPos = 0; int sliceLen = 1;
    // Chop
    float chopGain = 1.f;
    // Pitch Down : décaleur à deux têtes de lecture
    std::vector<float> psL, psR; int psSize = 0; int psWrite = 0; double psPhase = 0; double psTime = 0;
};
} // namespace tg
