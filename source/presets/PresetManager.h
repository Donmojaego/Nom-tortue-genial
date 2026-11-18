#pragma once
#include "engine/SampleEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <map>

namespace tg
{
struct Preset
{
    juce::String name, category;
    juce::StringArray tags;
    juce::String source;      // "factory:808:2", "factory-kit:0", "file:Bass/finger_A1.flac"
    int rootNote = -1;        // -1 : celle du son
    int transpose = 0;
    juce::var params;         // objet { "amp.attack": 2, "delay.on": true, "voice.mode": "legato", ... }
    juce::File file;          // vide pour les presets d'usine embarqués
};

// Lit les presets JSON (embarqués + dossiers locaux) et fabrique les instruments.
class PresetManager
{
public:
    PresetManager();

    void scan();                                     // usine + dossiers locaux
    const std::vector<Preset>& all() const { return presets; }
    int indexOf (const juce::String& name) const;

    InstrumentPtr buildInstrument (const Preset& p);  // thread message
    void applyParams (const Preset& p, juce::AudioProcessorValueTreeState& state) const;

    static juce::File installFolder();               // C:\Program Files\TortueGenial (Windows)
    static juce::File userFolder();                  // Documents\Room Labs\Tortue Genial
    juce::File sampleFolder() const;

private:
    SoundPtr factorySound (const juce::String& kind, int variant);
    SoundPtr loadFile (const juce::File& f);
    void addFromJson (const juce::String& json, const juce::File& file);

    std::vector<Preset> presets;
    std::map<juce::String, SoundPtr> cache;          // sons déjà chargés (chargement à la demande)
    juce::AudioFormatManager formats;
};
} // namespace tg
