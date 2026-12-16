#include "PluginEditor.h"
#include "licence/RLLicence.h"
#include <BinaryData.h>

// ---------------------------------------------------------------------------
UiPrefs::UiPrefs()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Tortue Genial";
    o.folderName = "Room Labs" + juce::File::getSeparatorString() + "Tortue Genial";
    o.filenameSuffix = "settings";
    o.osxLibrarySubFolder = "Application Support";
    props = std::make_unique<juce::PropertiesFile> (o);
}

juce::var UiPrefs::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("theme", props->getValue ("theme", "rose"));    // Rose au premier lancement
    o->setProperty ("zoom", props->getIntValue ("zoom", 100));
    o->setProperty ("tab", props->getValue ("tab", "session"));
    o->setProperty ("polyphony", props->getIntValue ("polyphony", 32));
    o->setProperty ("output", props->getValue ("output", "softclip"));
    return juce::var (o);
}

// ---------------------------------------------------------------------------
static const char* mimeFor (const juce::String& path)
{
    if (path.endsWith (".html")) return "text/html; charset=utf-8";
    if (path.endsWith (".js")) return "text/javascript; charset=utf-8";
    if (path.endsWith (".css")) return "text/css";
    if (path.endsWith (".webp")) return "image/webp";
    if (path.endsWith (".png")) return "image/png";
    if (path.endsWith (".svg")) return "image/svg+xml";
    if (path.endsWith (".json")) return "application/json";
    return "application/octet-stream";
}

std::optional<juce::WebBrowserComponent::Resource> TortueGenialEditor::serve (const juce::String& url)
{
    auto path = url.upToFirstOccurrenceOf ("?", false, false);
    if (path == "/" || path.isEmpty()) path = "/index.html";
    const auto fileName = path.fromLastOccurrenceOf ("/", false, false);
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (fileName != BinaryData::originalFilenames[i]) continue;
        int size = 0;
        auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        // BOM UTF-8 devant le texte : les accents s'affichent bien avec tous les moteurs web
        const bool text = path.endsWith (".html") || path.endsWith (".js") || path.endsWith (".css");
        const size_t off = text ? 3 : 0;
        std::vector<std::byte> bytes ((size_t) size + off);
        if (text) { bytes[0] = std::byte { 0xEF }; bytes[1] = std::byte { 0xBB }; bytes[2] = std::byte { 0xBF }; }
        std::memcpy (bytes.data() + off, data, (size_t) size);
        return juce::WebBrowserComponent::Resource { std::move (bytes), mimeFor (path) };
    }
    return std::nullopt;
}

// ---------------------------------------------------------------------------
TortueGenialEditor::TortueGenialEditor (TortueGenialProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    proc.polyphony = prefs->file().getIntValue ("polyphony", 32);

    using WBC = juce::WebBrowserComponent;
    auto opts = WBC::Options{}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2{}
            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RoomLabs_TortueGenial"))
            .withStatusBarDisabled())
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withNativeIntegrationEnabled()
        .withInitialisationData ("prefs", mergedPrefs())
        .withInitialisationData ("version", TG_VERSION_STRING)
        .withInitialisationData ("licence", rl::Licence().toUi())
        .withInitialisationData ("tour", juce::SystemStats::getEnvironmentVariable ("TG_UI_TOUR", {}).isNotEmpty())
        .withResourceProvider ([this] (const juce::String& url) { return serve (url); })
        .withNativeFunction ("getState", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done)
        {
            done (stateForUi (true));
        })
        .withNativeFunction ("setParam", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            if (a.size() >= 2) setParamFromUi (a[0].toString(), (float) (double) a[1]);
            done ({});
        })
        .withNativeFunction ("gesture", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            if (a.size() >= 2)
                if (auto* prm = proc.state.getParameter (a[0].toString()))
                {
                    const auto id = a[0].toString();
                    if ((bool) a[1] && ! inGesture.count (id)) { inGesture.insert (id); prm->beginChangeGesture(); }
                    else if (! (bool) a[1] && inGesture.count (id)) { inGesture.erase (id); prm->endChangeGesture(); }
                }
            done ({});
        })
        .withNativeFunction ("noteOn", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.keyboard.noteOn (1, juce::jlimit (0, 127, (int) a[0]), juce::jlimit (0.05f, 1.f, (float) (double) a[1]));
            liveCountdown = 60;
            done ({});
        })
        .withNativeFunction ("noteOff", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.keyboard.noteOff (1, juce::jlimit (0, 127, (int) a[0]), 0.f);
            done ({});
        })
        .withNativeFunction ("loadPreset", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.loadPreset ((int) a[0]);
            done (stateForUi (false));
        })
        .withNativeFunction ("setPref", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            const auto key = a[0].toString();
            prefs->file().setValue (key, a[1]);      // préférence globale (nouveaux projets)
            prefs->file().saveIfNeeded();
            static const juce::StringArray perProject { "theme", "zoom", "category", "tab", "sessionMidiBase" };
            if (perProject.contains (key)) proc.setProjectUi (key, a[1]);   // et mémorisée dans le projet
            if (key == "zoom") applyZoom ((int) a[1]);
            if (key == "polyphony") proc.polyphony = juce::jlimit (1, 64, (int) a[1]);
            done ({});
        })
        .withNativeFunction ("sessionLearn", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.sessionMidiLearn = a.size() > 0 && (bool) a[0];   // la prochaine note jouée devient la touche 1
            done (proc.sessionMidiLearn.load());
        })
        .withNativeFunction ("sessionPress", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.sessionPress ((int) a[0]);
            done (proc.sessionActive());
        })
        .withNativeFunction ("sessionRelease", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.sessionRelease ((int) a[0]);
            done ({});
        })
        .withNativeFunction ("getBanks", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done)
        {
            done (banksForUi());
        })
        .withNativeFunction ("importBank", [this] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion done)
        {
            chooser = std::make_unique<juce::FileChooser> ("Choisir le dossier de la banque de sons",
                         juce::File::getSpecialLocation (juce::File::userMusicDirectory));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [this, done] (const juce::FileChooser& fc)
                {
                    const auto folder = fc.getResult();
                    const bool ok = folder.isDirectory() && proc.presets.importBank (folder);
                    if (ok) web->emitEventIfBrowserIsVisible ("presets", stateForUi (true));
                    done (ok);
                });
        })
        .withNativeFunction ("removeBank", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion done)
        {
            proc.presets.removeBank (juce::File (a[0].toString()));   // les fichiers restent sur le disque
            proc.currentPreset = juce::jlimit (0, juce::jmax (0, (int) proc.presets.all().size() - 1), proc.currentPreset.load());
            web->emitEventIfBrowserIsVisible ("presets", stateForUi (true));
            done (true);
        });

    web = std::make_unique<WBC> (opts);
    addAndMakeVisible (*web);

    setResizable (true, true);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setResizeLimits (baseW / 2, baseH / 2, baseW * kMaxZoom / 100, baseH * kMaxZoom / 100);
    // ouverture : jamais plus grande que l'écran (le zoom mémorisé est ramené si besoin)
    int z = (int) mergedPrefs().getProperty ("zoom", 100);
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = d->userBounds;
        const int fitPct = (int) std::floor (100.0 * juce::jmin (area.getWidth() * 0.95 / baseW, area.getHeight() * 0.90 / baseH));
        z = juce::jmin (z, juce::jmax (50, fitPct));
    }
    applyZoom (z);

    web->goToURL (WBC::getResourceProviderRoot());
    startTimerHz (30);
}

TortueGenialEditor::~TortueGenialEditor()
{
    stopTimer();
    for (auto& id : inGesture)
        if (auto* prm = proc.state.getParameter (id)) prm->endChangeGesture();
}

void TortueGenialEditor::applyZoom (int percent)
{
    percent = juce::jlimit (50, kMaxZoom, percent);
    setSize (baseW * percent / 100, baseH * percent / 100);
}

void TortueGenialEditor::resized() { if (web) web->setBounds (getLocalBounds()); }

void TortueGenialEditor::setParamFromUi (const juce::String& id, float value)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id));
    if (prm == nullptr) return;
    const float norm = prm->convertTo0to1 (value);
    const bool own = ! inGesture.count (id);
    if (own) prm->beginChangeGesture();
    prm->setValueNotifyingHost (norm);
    if (own) prm->endChangeGesture();
    sent[id] = prm->convertFrom0to1 (prm->getValue());
}

juce::var TortueGenialEditor::mergedPrefs() const
{
    auto v = prefs->toVar();
    auto proj = proc.getProjectUi();
    if (auto* o = proj.getDynamicObject())
        for (auto& kv : o->getProperties())
            v.getDynamicObject()->setProperty (kv.name, kv.value);
    return v;
}

juce::var TortueGenialEditor::banksForUi() const
{
    juce::Array<juce::var> out;
    for (auto& b : proc.presets.banks())
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", b.name);
        o->setProperty ("folder", b.folder.getFullPathName());
        o->setProperty ("count", b.count);
        o->setProperty ("factory", b.factory);
        o->setProperty ("missing", ! b.factory && ! b.folder.isDirectory());
        out.add (juce::var (o));
    }
    return out;
}

juce::var TortueGenialEditor::stateForUi (bool full) const
{
    auto* o = new juce::DynamicObject();
    auto* params = new juce::DynamicObject();
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            params->setProperty (r->getParameterID(), r->convertFrom0to1 (r->getValue()));
    o->setProperty ("params", juce::var (params));
    o->setProperty ("preset", proc.currentPreset.load());
    o->setProperty ("overview", proc.soundOverview());
    o->setProperty ("soundLength", proc.soundLengthSeconds());
    if (full)
    {
        o->setProperty ("presets", proc.presetList());
        o->setProperty ("sampleRate", proc.currentSampleRate());
        o->setProperty ("version", TG_VERSION_STRING);
        o->setProperty ("installFolder", tg::PresetManager::installFolder().getFullPathName());
        o->setProperty ("banks", banksForUi());
    }
    o->setProperty ("session", proc.sessionActive());
    return juce::var (o);
}

void TortueGenialEditor::timerCallback()
{
    // 1) valeurs changées par l'hôte (automation, preset de projet…) → interface
    //    (aucune allocation tant que rien ne change)
    juce::DynamicObject::Ptr changed;
    for (auto* p : proc.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const float v = r->convertFrom0to1 (r->getValue());
            auto it = sent.find (r->getParameterID());
            if (it == sent.end() || std::abs (it->second - v) > 1e-5f)
            {
                sent[r->getParameterID()] = v;
                if (changed == nullptr) changed = new juce::DynamicObject();
                changed->setProperty (r->getParameterID(), v);
            }
        }
    if (changed != nullptr)
        web->emitEventIfBrowserIsVisible ("params", juce::var (changed.get()));

    // 1 bis) note MIDI de Session apprise au clavier → interface + préférences
    const int base = proc.sessionMidiBase.load();
    if (base != lastMidiBase)
    {
        if (lastMidiBase >= 0) { prefs->file().setValue ("sessionMidiBase", base); prefs->file().saveIfNeeded(); }
        lastMidiBase = base;
        auto* o = new juce::DynamicObject();
        o->setProperty ("base", base);
        o->setProperty ("learning", proc.sessionMidiLearn.load());
        web->emitEventIfBrowserIsVisible ("sessionBase", juce::var (o));
    }

    // 2) modulation Session effectivement active (souris, MIDI, automation)
    const int sess = proc.sessionActive();
    if (sess != lastSession)
    {
        lastSession = sess;
        web->emitEventIfBrowserIsVisible ("session", sess);
    }

    // 3) forme d'onde temps réel + diagnostics
    const int voices = proc.activeVoices();
    if (voices > 0) liveCountdown = 45;
    if (liveCountdown > 0)
    {
        --liveCountdown;
        auto* o = new juce::DynamicObject();
        o->setProperty ("wave", proc.liveWave());
        o->setProperty ("voices", voices);
        o->setProperty ("sampleRate", proc.currentSampleRate());
        o->setProperty ("bpm", proc.hostBpm.load());
        web->emitEventIfBrowserIsVisible ("live", juce::var (o));
    }
}
