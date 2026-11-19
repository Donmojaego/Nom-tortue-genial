#include "PresetManager.h"
#include "Params.h"
#include <BinaryData.h>

namespace tg
{
PresetManager::PresetManager() { formats.registerBasicFormats(); }

juce::File PresetManager::installFolder()
{
   #if JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("TortueGenial");
   #elif JUCE_MAC
    return juce::File ("/Library/Application Support/Room Labs/Tortue Genial");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TortueGenial");
   #endif
}

juce::File PresetManager::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Room Labs").getChildFile ("Tortue Genial");
}

juce::File PresetManager::sampleFolder() const { return installFolder().getChildFile ("Samples"); }

void PresetManager::addFromJson (const juce::String& json, const juce::File& file)
{
    auto v = juce::JSON::parse (json);
    if (! v.isObject()) return;
    Preset p;
    p.name = v.getProperty ("name", file.getFileNameWithoutExtension()).toString();
    p.category = v.getProperty ("category", "Divers").toString();
    if (auto* t = v.getProperty ("tags", {}).getArray()) for (auto& x : *t) p.tags.add (x.toString());
    auto snd = v.getProperty ("sound", {});
    p.source = snd.getProperty ("source", "factory:ep").toString();
    p.rootNote = (int) snd.getProperty ("rootNote", -1);
    p.transpose = (int) snd.getProperty ("transpose", 0);
    p.params = v.getProperty ("params", juce::var (new juce::DynamicObject()));
    p.file = file;
    for (auto& e : presets) if (e.name == p.name) { e = p; return; }   // un fichier local remplace l'usine
    presets.push_back (std::move (p));
}

void PresetManager::scan()
{
    presets.clear();
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        juce::String fname (BinaryData::originalFilenames[i]);
        if (! fname.endsWithIgnoreCase (".json")) continue;
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            addFromJson (juce::String::fromUTF8 (data, size), {});
    }
    for (auto dir : { installFolder().getChildFile ("Presets"), userFolder().getChildFile ("Presets") })
        if (dir.isDirectory())
            for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "*.json"))
                addFromJson (f.loadFileAsString(), f);

    static const juce::StringArray order { "Suitcase", "Piano", "Strings", "Brass", "Winds", "Mallets", "Bass", "Sub", "808", "Drums", "Synth", "FX" };
    std::stable_sort (presets.begin(), presets.end(), [] (const Preset& a, const Preset& b)
    {
        auto ia = order.indexOf (a.category), ib = order.indexOf (b.category);
        if (ia < 0) ia = 99;
        if (ib < 0) ib = 99;
        return ia != ib ? ia < ib : a.name < b.name;
    });
}

int PresetManager::indexOf (const juce::String& name) const
{
    for (size_t i = 0; i < presets.size(); ++i) if (presets[i].name == name) return (int) i;
    return -1;
}

SoundPtr PresetManager::factorySound (const juce::String& kind, int variant)
{
    auto key = kind + ":" + juce::String (variant);
    if (auto it = cache.find (key); it != cache.end()) return it->second;
    auto s = factory::render (kind, 48000.0, variant);
    cache[key] = s;
    return s;
}

SoundPtr PresetManager::loadFile (const juce::File& f)
{
    auto key = "file:" + f.getFullPathName();
    if (auto it = cache.find (key); it != cache.end()) return it->second;
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr) return nullptr;
    // V0.1 : lecture complète en RAM. Le streaming disque des sons longs arrive à l'étape 2.
    auto s = std::make_shared<SoundData>();
    s->sampleRate = r->sampleRate;
    s->audio.setSize ((int) juce::jmin (2u, r->numChannels), (int) r->lengthInSamples);
    r->read (&s->audio, 0, (int) r->lengthInSamples, 0, true, true);
    s->name = f.getFileNameWithoutExtension();
    cache[key] = s;
    return s;
}

InstrumentPtr PresetManager::buildInstrument (const Preset& p)
{
    auto inst = std::make_shared<Instrument>();
    inst->transpose = p.transpose;
    auto parts = juce::StringArray::fromTokens (p.source, ":", "");
    const auto type = parts[0];

    if (type == "factory-kit")
    {
        inst->isKit = true;
        inst->oneShot = true;
        const int variant = parts[1].getIntValue();
        auto pieces = factory::kitPieces();
        for (int i = 0; i < 8; ++i) inst->kit[(size_t) i] = factorySound (pieces[i], variant);
    }
    else if (type == "factory")
    {
        auto kind = parts[1];
        auto s = factorySound (kind, parts[2].getIntValue());
        if (p.rootNote >= 0 && s != nullptr)
        {
            auto copy = std::make_shared<SoundData> (*s);
            copy->rootNote = p.rootNote;
            s = copy;
        }
        inst->main = s;
        inst->oneShot = kind == "riser" || kind == "impact" || kind == "kick" || kind == "snare" || kind == "clap" || kind == "hat";
    }
    else if (type == "file")
    {
        auto f = sampleFolder().getChildFile (p.source.fromFirstOccurrenceOf ("file:", false, false));
        if (auto s = loadFile (f))
        {
            auto copy = std::make_shared<SoundData> (*s);
            copy->rootNote = p.rootNote >= 0 ? p.rootNote : 60;
            inst->main = copy;
        }
    }
    if (inst->main == nullptr && ! inst->isKit) inst->main = factorySound ("ep", 0);
    return inst;
}

void PresetManager::applyParams (const Preset& p, juce::AudioProcessorValueTreeState& st) const
{
    auto setNorm = [&st] (const juce::String& id, float norm)
    {
        if (auto* prm = st.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (juce::jlimit (0.f, 1.f, norm));
            prm->endChangeGesture();
        }
    };
    // 1) tout revient aux valeurs par défaut
    for (auto* prm : st.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            setNorm (r->getParameterID(), r->getDefaultValue());

    // 2) valeurs du preset
    if (auto* obj = p.params.getDynamicObject())
        for (auto& kv : obj->getProperties())
        {
            const auto id = kv.name.toString();
            auto* prm = st.getParameter (id);
            if (prm == nullptr) continue;
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (prm))
            {
                int idx = kv.value.isString() ? c->choices.indexOf (kv.value.toString()) : (int) kv.value;
                if (idx >= 0) setNorm (id, c->convertTo0to1 ((float) idx));
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr)
                setNorm (id, (bool) kv.value ? 1.f : 0.f);
            else if (auto* f = dynamic_cast<juce::AudioParameterFloat*> (prm))
                setNorm (id, f->convertTo0to1 ((float) kv.value));
        }
}
} // namespace tg
