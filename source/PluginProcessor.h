#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/SampleEngine.h"
#include "engine/FxRack.h"
#include "engine/SessionFx.h"
#include "presets/PresetManager.h"
#include <array>
#include <map>
#include <vector>
#include <string>
#include <cstring>

class TortueGenialProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TortueGenialProcessor();
    ~TortueGenialProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- utilisé par l'interface
    juce::AudioProcessorValueTreeState state;
    tg::PresetManager presets;
    juce::MidiKeyboardState keyboard;            // notes jouées depuis les pads / le clavier de l'interface
    std::atomic<int> currentPreset { 0 };
    std::atomic<int> polyphony { 32 };
    std::atomic<double> hostBpm { 120.0 };

    void loadPreset (int index);
    juce::Array<juce::var> presetList() const;
    juce::Array<juce::var> soundOverview() const;     // forme d'onde du son chargé (pour l'affichage)
    juce::Array<juce::var> liveWave();                // forme d'onde de la sortie (affichage temps réel)
    double soundLengthSeconds() const;
    int activeVoices() const { return engine.activeVoices(); }

    // ---- Session / MODULATION
    void sessionPress (int fx);       // appui (souris, tactile, clavier) depuis l'interface
    void sessionRelease (int fx);
    int sessionActive() const noexcept { return sessionEffective.load(); }
    void flushPendingUpdates();       // applique un « Verrouiller » reçu par MIDI (thread message)
    std::atomic<int> sessionMidiBase { 0 };
    std::atomic<bool> sessionMidiLearn { false };   // apprentissage : la prochaine note jouée devient la touche 1   // 8 notes consécutives (par défaut 0 à 7)

    // ---- état d'interface mémorisé dans le projet
    juce::var getProjectUi() const;
    void setProjectUi (const juce::String& key, const juce::var& value);
    double currentSampleRate() const { return getSampleRate(); }

private:
    void timerCallback() override;
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&, int offset);
    tg::SessionParams readSessionParams (const tg::FxParams& fxp) const;
    tg::VoiceParams readVoiceParams() const;
    tg::FxParams readFxParams (const juce::AudioPlayHead::PositionInfo* pos) const;
    float f (const char* id) const;
    bool b (const char* id) const;
    int c (const char* id) const;

    tg::SampleEngine engine;
    tg::FxRack fx;
    tg::SessionFx session;
    juce::MidiBuffer engineMidi;              // MIDI sans les notes de Session (préalloué)
    std::atomic<int> uiMomentary { -1 }, midiMomentary { -1 }, midiLatchRequest { -1 };
    mutable std::atomic<int> sessionEffective { 0 };
    juce::CriticalSection uiLock;
    juce::NamedValueSet projectUi;
    // accès aux paramètres sans allocation (recherche dichotomique sur des chaînes figées)
    std::vector<std::pair<std::string, std::atomic<float>*>> raw;

    std::vector<std::pair<tg::InstrumentPtr, juce::uint32>> retired;  // garde les anciens sons en vie quelques secondes
    tg::InstrumentPtr live;
    int preparedBlock = 512;
    std::atomic<bool> prepared { false };
    juce::AudioBuffer<float> monoScratch;

    static constexpr int kWave = 8192;
    std::array<float, kWave> waveRing {};
    std::atomic<int> waveWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TortueGenialProcessor)
};
