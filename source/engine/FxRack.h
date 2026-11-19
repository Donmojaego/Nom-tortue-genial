#pragma once
#include <juce_dsp/juce_dsp.h>

namespace tg
{
// Réglages effectifs (macros déjà appliquées) lus une fois par bloc
struct FxParams
{
    float cutoff = 20000, lowCut = 20, resonance = 0.1f;
    float lfoRate = 2, lfoDepth = 0, lfoPhaseDeg = 0; int lfoShape = 0;
    bool eqOn = true; float eqLow = 0, eqMid = 0, eqHigh = 0;
    bool driveOn = false; float drive = 0.25f, driveTone = 0.6f, driveMix = 0.35f;
    bool chorusOn = false; float chorusRate = 0.8f, chorusDepth = 0.4f, chorusMix = 0.3f;
    bool flangerOn = false; float flangerRate = 0.25f, flangerFeedback = 0.5f, flangerMix = 0.3f;
    bool rotaryOn = false; int rotarySpeed = 0; float rotaryMix = 1;
    bool stutterOn = false; int stutterDivision = 3; float stutterDepth = 0.8f, stutterMix = 0.5f;
    bool delayOn = false; float delayTime = 0, delayFeedback = 0.35f, delayMix = 0.18f;
    bool reverbOn = true; float reverbSize = 0.45f, reverbDecay = 1.6f, reverbMix = 0.12f;
    float width = 1, pan = 0, volumeDb = 0, fxMix = 1;
    int outputMode = 0; // 0 soft-clip, 1 limiteur, 2 aucun
    double bpm = 120, ppq = 0; bool playing = false;
};

class FxRack
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const FxParams& p);
    void protect (juce::AudioBuffer<float>& buffer, const FxParams& p);   // soft-clip / limiteur de sortie

private:
    double sr = 48000;
    juce::dsp::StateVariableTPTFilter<float> lp, hp;
    juce::dsp::IIR::Filter<float> eqL[3], eqR[3];
    float lastEq[3] { 99, 99, 99 };
    juce::dsp::Chorus<float> chorus, flanger;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay { 48000 * 4 };
    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> dry;
    double lfoPhase = 0, freeBeats = 0;
    float driveLpL = 0, driveLpR = 0, gateGain = 1, limGain = 1;
    // cabine rotative (type Leslie) : pavillon (aigus) et tambour (graves)
    std::vector<float> rotLine; int rotWrite = 0;
    double hornPh = 0, drumPh = 0, hornHz = 0.8, drumHz = 0.7;
    float rotLow = 0;
};
} // namespace tg
