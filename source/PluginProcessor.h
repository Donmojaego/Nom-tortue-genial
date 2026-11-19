#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/SampleEngine.h"
#include "engine/FxRack.h"
#include "presets/PresetManager.h"
#include <array>
#include <map>
#include <vector>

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
    double currentSampleRate() const { return getSampleRate(); }

private:
    void timerCallback() override;
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    tg::VoiceParams readVoiceParams() const;
    tg::FxParams readFxParams (const juce::AudioPlayHead::PositionInfo* pos) const;
    float f (const char* id) const;
    bool b (const char* id) const;
    int c (const char* id) const;

    tg::SampleEngine engine;
    tg::FxRack fx;
    std::map<juce::String, std::atomic<float>*> raw;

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
