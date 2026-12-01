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

juce::File PresetManager::sampleFolder() const
{
    // 1) variable d'environnement (tests), 2) dossier « Samples » à côté du plugin (version portable), 3) dossier installé
    auto env = juce::SystemStats::getEnvironmentVariable ("TG_SAMPLES_DIR", {});
    if (env.isNotEmpty() && juce::File (env).isDirectory()) return juce::File (env);
   #ifdef TG_SAMPLES_DIR
    if (juce::File (TG_SAMPLES_DIR).isDirectory()) return juce::File (TG_SAMPLES_DIR);
   #endif
    auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    for (auto d = exe.getParentDirectory(); d.exists() && ! d.isRoot(); d = d.getParentDirectory())
        if (d.getChildFile ("Samples").getChildFile ("OS").isDirectory()) return d.getChildFile ("Samples");
    return installFolder().getChildFile ("Samples");
}

void PresetManager::addFromJson (const juce::String& json, const juce::File& file)
{
    auto v = juce::JSON::parse (json);
    if (! v.isObject()) return;
    Preset p;
    p.name = v.getProperty ("name", file.getFileNameWithoutExtension()).toString();
    p.category = v.getProperty ("category", "Divers").toString();
    p.group = v.getProperty ("group", "").toString();
    if (auto* t = v.getProperty ("tags", {}).getArray()) for (auto& x : *t) p.tags.add (x.toString());
    auto snd = v.getProperty ("sound", {});
    p.source = snd.getProperty ("source", "factory:ep").toString();
    p.rootNote = (int) snd.getProperty ("rootNote", -1);
    p.transpose = (int) snd.getProperty ("transpose", 0);
    p.tuneCents = (float) (double) snd.getProperty ("tune", 0.0);
    p.zones = snd.getProperty ("zones", {});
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

    // banques importées
    bankList.clear();
    int factoryCount = (int) presets.size();
    bankList.push_back ({ "Banque d'usine", {}, factoryCount, true });
    for (auto& path : loadBankFolders())
    {
        juce::File folder (path);
        const auto before = presets.size();
        if (folder.isDirectory()) scanBank (folder);
        BankInfo info;
        info.folder = folder;
        auto manifest = juce::JSON::parse (folder.getChildFile ("bank.json"));
        info.name = manifest.getProperty ("name", folder.getFileName()).toString();
        info.count = (int) (presets.size() - before);
        bankList.push_back (info);
    }

    static const juce::StringArray order { "Suitcase", "Piano", "Organ", "Chords", "Strings", "Brass", "Winds", "Mallets", "Leads", "Pads",
                                           "Bass", "Sub", "808", "Drums", "Synth", "FX", "Divers" };
    std::stable_sort (presets.begin(), presets.end(), [] (const Preset& a, const Preset& b)
    {
        auto ia = order.indexOf (a.category), ib = order.indexOf (b.category);
        if (ia < 0) ia = 99;
        if (ib < 0) ib = 99;
        return ia != ib ? ia < ib : a.name < b.name;
    });
}

// ---------------------------------------------------------------------------
// Banques
// ---------------------------------------------------------------------------
juce::String PresetManager::categoryFromManifest (const juce::String& v)
{
    const auto k = v.trim().toLowerCase();
    static const std::pair<const char*, const char*> map[] {
        { "suitcase", "Suitcase" }, { "ep", "Suitcase" }, { "keys", "Suitcase" }, { "piano", "Piano" },
        { "strings", "Strings" }, { "string", "Strings" }, { "brass", "Brass" }, { "sax", "Brass" },
        { "winds", "Winds" }, { "flute", "Winds" }, { "mallets", "Mallets" }, { "mallet", "Mallets" },
        { "lead", "Leads" }, { "leads", "Leads" }, { "pad", "Pads" }, { "pads", "Pads" },
        { "bass", "Bass" }, { "sub", "Sub" }, { "808", "808" }, { "drums", "Drums" }, { "drum", "Drums" },
        { "synth", "Synth" }, { "fx", "FX" }, { "organ", "Organ" }, { "orgue", "Organ" }, { "chords", "Chords" }, { "chord", "Chords" } };
    for (auto& m : map) if (k == m.first) return m.second;
    return "Divers";   // catégorie inconnue d'une ancienne banque : le son reste utilisable
}

int PresetManager::noteFromName (const juce::String& fileName, int fallback)
{
    // cherche un nom de note dans le nom du fichier : « Bass_C2 », « 808 F#1 », « Pad-Bb3 »
    // convention scientifique : C4 = 60 (do central)
    auto tokens = juce::StringArray::fromTokens (fileName.replaceCharacters ("-.()[]", "      "), "_ ", "");
    for (int t = tokens.size(); --t >= 0;)
    {
        auto tok = tokens[t].trim();
        if (tok.length() < 2 || tok.length() > 4) continue;
        const juce::juce_wchar letter = juce::CharacterFunctions::toUpperCase (tok[0]);
        static const int base[] { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        if (letter < 'A' || letter > 'G') continue;
        int semi = base[letter - 'A'];
        int idx = 1;
        if (tok[idx] == '#') { ++semi; ++idx; }
        else if (tok[idx] == 'b' && tok.length() > 2) { --semi; ++idx; }
        auto rest = tok.substring (idx);
        if (rest.isEmpty() || ! rest.containsOnly ("-0123456789") || rest == "-") continue;
        return juce::jlimit (0, 127, (rest.getIntValue() + 1) * 12 + semi);
    }
    return fallback;
}

juce::StringArray PresetManager::loadBankFolders() const
{
    juce::StringArray out;
    auto v = juce::JSON::parse (userFolder().getChildFile ("banks.json"));
    if (auto* a = v.getArray()) for (auto& x : *a) out.addIfNotAlreadyThere (x.toString());
    return out;
}

void PresetManager::saveBankFolders (const juce::StringArray& list) const
{
    juce::Array<juce::var> a;
    for (auto& s : list) a.add (s);
    userFolder().createDirectory();
    userFolder().getChildFile ("banks.json").replaceWithText (juce::JSON::toString (juce::var (a)));
}

bool PresetManager::importBank (const juce::File& folder)
{
    if (! folder.isDirectory()) return false;
    auto list = loadBankFolders();
    list.addIfNotAlreadyThere (folder.getFullPathName());
    saveBankFolders (list);
    scan();
    return true;
}

void PresetManager::removeBank (const juce::File& folder)
{
    auto list = loadBankFolders();
    list.removeString (folder.getFullPathName());
    saveBankFolders (list);
    scan();
}

void PresetManager::scanBank (const juce::File& folder)
{
    auto manifest = juce::JSON::parse (folder.getChildFile ("bank.json"));
    const auto bankName = manifest.getProperty ("name", folder.getFileName()).toString();
    const auto defaultCat = manifest.hasProperty ("category") ? categoryFromManifest (manifest["category"].toString()) : juce::String();

    auto addSound = [&] (const juce::File& f, juce::String name, juce::String cat, int root, const juce::StringArray& tags)
    {
        Preset p;
        p.name = bankName + " - " + name;
        p.category = cat;
        p.tags = tags;
        p.source = "file-abs:" + f.getFullPathName();
        p.rootNote = root;
        p.params = juce::var (new juce::DynamicObject());
        p.bank = bankName;
        for (auto& e : presets) if (e.name == p.name) { e = p; return; }
        presets.push_back (std::move (p));
    };

    if (auto* sounds = manifest.getProperty ("sounds", {}).getArray())
    {
        for (auto& snd : *sounds)
        {
            auto f = folder.getChildFile (snd.getProperty ("file", "").toString());
            if (! f.existsAsFile()) continue;
            auto cat = snd.hasProperty ("category") ? categoryFromManifest (snd["category"].toString())
                                                    : (defaultCat.isNotEmpty() ? defaultCat : juce::String ("Divers"));
            juce::StringArray tags;
            if (auto* t = snd.getProperty ("tags", {}).getArray()) for (auto& x : *t) tags.add (x.toString());
            const int fallback = (cat == "Bass" || cat == "Sub" || cat == "808") ? 36 : 60;
            addSound (f, snd.getProperty ("name", f.getFileNameWithoutExtension()).toString(), cat,
                      (int) snd.getProperty ("rootNote", noteFromName (f.getFileNameWithoutExtension(), fallback)), tags);
        }
        return;
    }

    // pas de liste dans le manifeste : tous les fichiers audio du dossier
    for (auto& f : folder.findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.ogg"))
    {
        juce::String cat = defaultCat;
        if (cat.isEmpty())
        {
            // sous-dossier ou nom de fichier
            const auto hint = (f.getParentDirectory().getFileName() + " " + f.getFileName()).toLowerCase();
            for (auto* key : { "808", "sub", "bass", "kick", "snare", "hat", "clap", "perc", "drum", "lead", "pad", "piano", "rhodes",
                               "string", "violin", "brass", "sax", "flute", "marimba", "kalimba", "fx", "riser", "impact" })
                if (hint.contains (key))
                {
                    juce::String k (key);
                    cat = (k == "kick" || k == "snare" || k == "hat" || k == "clap" || k == "perc" || k == "drum") ? "Drums"
                        : (k == "rhodes") ? "Suitcase" : (k == "violin") ? "Strings" : (k == "riser" || k == "impact") ? "FX"
                        : categoryFromManifest (k);
                    break;
                }
            if (cat.isEmpty()) cat = "Divers";
        }
        const int fallback = (cat == "Bass" || cat == "Sub" || cat == "808") ? 36 : 60;
        addSound (f, f.getFileNameWithoutExtension(), cat, noteFromName (f.getFileNameWithoutExtension(), fallback), {});
    }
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

std::shared_ptr<SoundData> PresetManager::readFile (const juce::File& f)
{
    // échantillons de la bibliothèque (Ogg) : lus à la demande, sans copie ni cache (RAM = instrument chargé seulement)
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr) return nullptr;
    auto s = std::make_shared<SoundData>();
    s->sampleRate = r->sampleRate;
    s->audio.setSize ((int) juce::jmin (2u, r->numChannels), (int) r->lengthInSamples);
    r->read (&s->audio, 0, (int) r->lengthInSamples, 0, true, true);
    s->name = f.getFileNameWithoutExtension();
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
    // libère les échantillons qui ne servent plus à aucun instrument (RAM)
    for (auto it = cache.begin(); it != cache.end();)
        if (it->first.startsWith ("file:") && it->second.use_count() == 1) it = cache.erase (it); else ++it;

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
    else if (type == "multi")
    {
        if (auto* arr = p.zones.getArray())
            for (auto& z : *arr)
            {
                auto copy = readFile (sampleFolder().getChildFile (z.getProperty ("file", "").toString()));
                if (copy == nullptr) continue;
                copy->rootNote = (int) z.getProperty ("root", 60);
                copy->tuneCents = (float) (double) z.getProperty ("tune", 0.0);
                const int ls = (int) z.getProperty ("loopStart", -1), le = (int) z.getProperty ("loopEnd", -1);
                if (ls >= 0 && le > ls + 64 && le <= copy->audio.getNumSamples()) { copy->loopStart = ls; copy->loopEnd = le; copy->loopable = true; }
                inst->zones.push_back ({ (int) z.getProperty ("lo", 0), (int) z.getProperty ("hi", 127), copy });
            }
        if (! inst->zones.empty()) inst->main = inst->zones.front().sound;
    }
    else if (p.source.startsWith ("file-abs:"))
    {
        // son d'une banque importée : chargé ici (thread message), jamais dans le thread audio
        if (auto snd = loadFile (juce::File (p.source.fromFirstOccurrenceOf ("file-abs:", false, false))))
        {
            auto copy = std::make_shared<SoundData> (*snd);
            copy->rootNote = p.rootNote >= 0 ? p.rootNote : 60;
            inst->main = copy;
        }
        inst->oneShot = p.category == "Drums" || p.category == "FX";
    }
    else if (type == "file")
    {
        auto f = sampleFolder().getChildFile (p.source.fromFirstOccurrenceOf ("file:", false, false));
        if (auto copy = readFile (f))
        {
            copy->rootNote = p.rootNote >= 0 ? p.rootNote : 60;
            copy->tuneCents = p.tuneCents;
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
