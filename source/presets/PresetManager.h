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
    float tuneCents = 0.f;    // justesse de l'échantillon (one-shots analysés)
    juce::var zones;          // source "multi" : [{file, root, tune, lo, hi, loopStart, loopEnd}]
    juce::var params;         // objet { "amp.attack": 2, "delay.on": true, "voice.mode": "legato", ... }
    juce::File file;          // vide pour les presets d'usine embarqués
    juce::String bank = "Usine";
    juce::String group;       // sous-famille affichée dans le navigateur (ex. « Flûtes », « Anches libres »)
};

// Banque importée par l'utilisateur : un dossier de sons, avec un manifeste bank.json facultatif
struct BankInfo
{
    juce::String name;
    juce::File folder;
    int count = 0;
    bool factory = false;
};

// Lit les presets JSON (embarqués + dossiers locaux) et fabrique les instruments.
class PresetManager
{
public:
    PresetManager();

    void scan();                                     // usine + dossiers locaux + banques importées
    const std::vector<BankInfo>& banks() const { return bankList; }
    bool importBank (const juce::File& folder);      // ajoute le dossier à la liste (rien n'est copié)
    void removeBank (const juce::File& folder);      // retire de la liste, les fichiers restent sur le disque
    static juce::String categoryFromManifest (const juce::String& value);   // "lead" -> "Leads", inconnu -> "Divers"
    static int noteFromName (const juce::String& fileName, int fallback);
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
    std::shared_ptr<SoundData> readFile (const juce::File& f);
    void addFromJson (const juce::String& json, const juce::File& file);
    void scanBank (const juce::File& folder);
    juce::StringArray loadBankFolders() const;
    void saveBankFolders (const juce::StringArray&) const;
    std::vector<BankInfo> bankList;

    std::vector<Preset> presets;
    std::map<juce::String, SoundPtr> cache;          // sons déjà chargés (chargement à la demande)
    juce::AudioFormatManager formats;
};
} // namespace tg
