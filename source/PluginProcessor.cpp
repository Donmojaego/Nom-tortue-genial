#include "PluginProcessor.h"
#if ! TG_HEADLESS
 #include "PluginEditor.h"
#endif
#include "Params.h"

TortueGenialProcessor::TortueGenialProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "TortueGenial", tg::params::createLayout())
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            raw.emplace_back (r->getParameterID().toStdString(), state.getRawParameterValue (r->getParameterID()));
    std::sort (raw.begin(), raw.end(), [] (auto& a, auto& b) { return a.first < b.first; });

    presets.scan();
    int start = presets.indexOf ("808 - Kame Saturated Glide");
    loadPreset (start >= 0 ? start : 0);
    startTimer (50);
}

TortueGenialProcessor::~TortueGenialProcessor() { stopTimer(); }

bool TortueGenialProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TortueGenialProcessor::prepareToPlay (double sr, int block)
{
    preparedBlock = juce::jmax (32, block);
    engine.prepare (sr, preparedBlock);
    fx.prepare (sr, preparedBlock);
    session.prepare (sr, preparedBlock);
    engineMidi.ensureSize (4096);
    monoScratch.setSize (2, preparedBlock);
    prepared = true;
    if (live != nullptr) engine.setInstrument (live);
}

float TortueGenialProcessor::f (const char* id) const
{
    size_t lo = 0, hi = raw.size();
    while (lo < hi)
    {
        const size_t mid = (lo + hi) / 2;
        const int cmp = std::strcmp (raw[mid].first.c_str(), id);
        if (cmp == 0) return raw[mid].second->load();
        if (cmp < 0) lo = mid + 1; else hi = mid;
    }
    jassertfalse;   // identifiant inconnu
    return 0.f;
}
bool TortueGenialProcessor::b (const char* id) const { return f (id) > 0.5f; }
int TortueGenialProcessor::c (const char* id) const { return (int) std::round (f (id)); }

tg::VoiceParams TortueGenialProcessor::readVoiceParams() const
{
    tg::VoiceParams p;
    p.attackMs = f ("amp.attack"); p.decayMs = f ("amp.decay"); p.sustain = f ("amp.sustain"); p.releaseMs = f ("amp.release");
    p.pitch = f ("pitch"); p.glideMs = f ("glide"); p.decay808Ms = f ("808.decay"); p.velocitySens = f ("velocity");
    p.start = juce::jmin (f ("sample.start"), f ("sample.end") - 0.001f); p.end = f ("sample.end"); p.crossfade = f ("sample.crossfade");
    p.loop = b ("sample.loop"); p.reverse = b ("sample.reverse");
    p.voiceMode = c ("voice.mode");
    p.punchDb = f ("transient.punch"); p.tAttackMs = f ("transient.attack"); p.tHoldMs = f ("transient.hold");
    p.sustainDb = f ("transient.sustain"); p.tMix = f ("transient.mix");
    p.maxVoices = polyphony.load();
    p.strumMs = f ("strum");
    return p;
}

tg::FxParams TortueGenialProcessor::readFxParams (const juce::AudioPlayHead::PositionInfo* pos) const
{
    tg::FxParams p;
    const float mv = f ("macro.movement"), sp = f ("macro.space"), gr = f ("macro.grit"), rh = f ("macro.rhythm");
    const float tp = b ("tortue.power") ? 1.f : 0.f;

    p.cutoff = f ("filter"); p.lowCut = f ("filter.hp"); p.resonance = f ("filter.res");
    p.lfoRate = f ("lfo.rate"); p.lfoShape = c ("lfo.shape"); p.lfoPhaseDeg = f ("lfo.phase");
    p.lfoDepth = juce::jmin (1.f, f ("lfo.depth") + mv * 0.7f + tp * 0.25f);
    if (mv > 0.f && p.cutoff > 8000.f) p.cutoff = 8000.f + (p.cutoff - 8000.f) * (1.f - mv); // Movement : le filtre se met à bouger

    p.eqOn = b ("eq.on"); p.eqLow = f ("eq.low"); p.eqMid = f ("eq.mid"); p.eqHigh = f ("eq.high");

    p.driveOn = b ("drive.on") || gr > 0.01f;
    p.drive = juce::jmin (1.f, (b ("drive.on") ? f ("drive.gain") : 0.f) + gr * 0.6f);
    p.driveTone = f ("drive.tone");
    p.driveMix = juce::jmin (1.f, (b ("drive.on") ? f ("drive.mix") : 0.f) + gr * 0.6f);

    p.chorusOn = b ("chorus.on") || tp > 0.f;
    p.chorusRate = f ("chorus.rate"); p.chorusDepth = f ("chorus.depth");
    p.chorusMix = juce::jmin (1.f, (b ("chorus.on") ? f ("chorus.mix") : 0.f) + tp * 0.35f);

    p.rotaryOn = b ("rotary.on"); p.rotarySpeed = c ("rotary.speed"); p.rotaryMix = f ("rotary.mix");
    p.flangerOn = b ("flanger.on"); p.flangerRate = f ("flanger.rate"); p.flangerFeedback = f ("flanger.feedback"); p.flangerMix = f ("flanger.mix");

    p.stutterOn = b ("stutter.on") || rh > 0.01f || tp > 0.f;
    p.stutterDivision = c ("stutter.division");
    p.stutterDepth = b ("stutter.on") ? f ("stutter.depth") : 0.8f;
    p.stutterMix = juce::jmin (1.f, (b ("stutter.on") ? f ("stutter.mix") : 0.f) + rh * 0.8f + tp * 0.2f);

    p.delayOn = b ("delay.on") || sp > 0.01f;
    p.delayTime = f ("delay.time"); p.delayFeedback = f ("delay.feedback");
    p.delayMix = juce::jmin (1.f, (b ("delay.on") ? f ("delay.mix") : 0.f) + sp * 0.4f);

    // molette Reverb : pousse la réverbe (plus de mix, salle plus grande, queue plus longue)
    const float rv = f ("macro.reverb");
    p.reverbOn = b ("reverb.on") || sp > 0.01f || rv > 0.01f;
    p.reverbSize = juce::jmin (1.f, f ("reverb.size") + (1.f - f ("reverb.size")) * rv * 0.7f);
    p.reverbDecay = juce::jmin (6.f, f ("reverb.decay") * (1.f + rv * 1.5f));
    p.reverbMix = juce::jmin (1.f, (b ("reverb.on") ? f ("reverb.mix") : 0.f) + sp * 0.5f + rv * 0.6f);

    p.width = juce::jmin (2.f, f ("width") + sp * 0.5f);
    p.pan = f ("pan"); p.volumeDb = f ("volume"); p.fxMix = f ("fx.mix");
    p.outputMode = c ("output.mode");

    if (pos != nullptr)
    {
        if (auto bpm = pos->getBpm()) p.bpm = *bpm;
        if (auto ppq = pos->getPpqPosition()) p.ppq = *ppq;
        p.playing = pos->getIsPlaying();
    }
    return p;
}

void TortueGenialProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    if (! prepared || total <= 0) { buffer.clear(); return; }
    keyboard.processNextMidiBuffer (midi, 0, total, true);

    // l'hôte peut envoyer un bloc plus grand que celui annoncé : on découpe
    if (total > preparedBlock)
    {
        for (int start = 0; start < total; start += preparedBlock)
        {
            const int n = juce::jmin (preparedBlock, total - start);
            juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, n);
            juce::MidiBuffer sub;
            for (const auto m : midi)
                if (m.samplePosition >= start && m.samplePosition < start + n)
                    sub.addEvent (m.getMessage(), m.samplePosition - start);
            processChunk (part, sub, start);
        }
        return;
    }
    processChunk (buffer, midi, 0);
}

// v0.5.0 : niveau de sortie −2 dB (règle Room Labs du 01/12/2026). Le potard Volume reste libre (jusqu'à +6 dB).
static constexpr float kMasterTrim = 0.7943282f;

void TortueGenialProcessor::processChunk (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiIn, int offset)
{
    juce::Optional<juce::AudioPlayHead::PositionInfo> pos;
    if (auto* ph = getPlayHead()) pos = ph->getPosition();

    auto fxp = readFxParams (pos.hasValue() ? &*pos : nullptr);
    if (offset > 0) fxp.ppq += offset * fxp.bpm / 60.0 / getSampleRate();
    hostBpm = fxp.bpm;

    // Notes MIDI de Session : elles pilotent les modulations et ne jouent pas de son
    engineMidi.clear();
    const bool latch = c ("sess.behavior") == 1;
    for (const auto m : midiIn)
    {
        const auto msg = m.getMessage();
        if (sessionMidiLearn.load() && msg.isNoteOn())
        {
            sessionMidiBase = juce::jlimit (0, 120, msg.getNoteNumber());
            sessionMidiLearn = false;
        }
        const int base = sessionMidiBase.load();
        if ((msg.isNoteOn() || msg.isNoteOff()) && msg.getNoteNumber() >= base && msg.getNoteNumber() < base + 8)
        {
            const int k = msg.getNoteNumber() - base;
            if (msg.isNoteOn())
            {
                if (k == 0) { midiMomentary = -1; midiLatchRequest = 0; }
                else if (latch) { midiLatchRequest = k; }
                else midiMomentary = k;
            }
            else if (! latch && midiMomentary.load() == k) midiMomentary = -1;
            continue;
        }
        engineMidi.addEvent (msg, m.samplePosition);
    }
    auto& midi = engineMidi;

    if (buffer.getNumChannels() < 2)
    {
        auto& tmp = monoScratch;
        tmp.setSize (2, buffer.getNumSamples(), false, false, true);
        engine.process (tmp, midi, readVoiceParams());
        fx.process (tmp, fxp);
        session.process (tmp, readSessionParams (fxp));
        tmp.applyGain (kMasterTrim);
        fx.protect (tmp, fxp);
        buffer.copyFrom (0, 0, tmp, 0, 0, buffer.getNumSamples());
        buffer.addFrom (0, 0, tmp, 1, 0, buffer.getNumSamples());
        buffer.applyGain (0.5f);
    }
    else
    {
        engine.process (buffer, midi, readVoiceParams());
        fx.process (buffer, fxp);
        session.process (buffer, readSessionParams (fxp));
        buffer.applyGain (kMasterTrim);
        fx.protect (buffer, fxp);
        for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, buffer.getNumSamples());
    }

    // copie pour l'affichage de la forme d'onde
    int w = waveWrite.load();
    const auto* L = buffer.getReadPointer (0);
    const auto* R = buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0);
    for (int i = 0; i < buffer.getNumSamples(); ++i) { waveRing[(size_t) w] = 0.5f * (L[i] + R[i]); w = (w + 1) % kWave; }
    waveWrite = w;
}

tg::SessionParams TortueGenialProcessor::readSessionParams (const tg::FxParams& fxp) const
{
    tg::SessionParams p;
    const int ui = uiMomentary.load(), md = midiMomentary.load();
    p.effect = ui >= 0 ? ui : md >= 0 ? md : c ("sess.effect");
    sessionEffective = p.effect;
    p.phaserRate = c ("sess.phaser.rate"); p.phaserDepth = f ("sess.phaser.depth"); p.phaserMix = f ("sess.phaser.mix");
    p.dblDelayMs = f ("sess.doubler.delay"); p.dblDetune = f ("sess.doubler.detune"); p.dblWidth = f ("sess.doubler.width");
    p.stutDiv = c ("sess.stutter.division"); p.stutLength = f ("sess.stutter.length"); p.stutMix = f ("sess.stutter.mix");
    p.chopADiv = c ("sess.chop4.division"); p.chopBDiv = c ("sess.chop8.division");
    p.chopDepth = f ("sess.chop.depth"); p.chopSmoothMs = f ("sess.chop.smooth");
    p.pitchRange = f ("sess.pitch.range"); p.pitchTimeMs = f ("sess.pitch.time"); p.pitchCurve = f ("sess.pitch.curve");
    p.panRate = c ("sess.pan.rate"); p.panDepth = f ("sess.pan.depth"); p.panPhaseDeg = f ("sess.pan.phase");
    p.bpm = fxp.bpm; p.ppq = fxp.ppq; p.playing = fxp.playing;
    return p;
}

static void setParamValue (juce::AudioProcessorValueTreeState& st, const char* id, float plain)
{
    if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (st.getParameter (id)))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
        prm->endChangeGesture();
    }
}

void TortueGenialProcessor::sessionPress (int k)
{
    k = juce::jlimit (0, 7, k);
    if (k == 0) { uiMomentary = -1; midiMomentary = -1; setParamValue (state, "sess.effect", 0.f); return; }
    if (c ("sess.behavior") == 1) { uiMomentary = -1; setParamValue (state, "sess.effect", (float) k); }   // Verrouiller
    else uiMomentary = k;                                                                                   // Maintenir
}

void TortueGenialProcessor::sessionRelease (int k)
{
    if (uiMomentary.load() == k) uiMomentary = -1;
}

juce::var TortueGenialProcessor::getProjectUi() const
{
    const juce::ScopedLock sl (uiLock);
    auto* o = new juce::DynamicObject();
    for (auto& kv : projectUi) o->setProperty (kv.name, kv.value);
    o->setProperty ("sessionMidiBase", sessionMidiBase.load());
    return juce::var (o);
}

void TortueGenialProcessor::setProjectUi (const juce::String& key, const juce::var& value)
{
    if (key == "sessionMidiBase") { sessionMidiBase = juce::jlimit (0, 120, (int) value); return; }
    const juce::ScopedLock sl (uiLock);
    projectUi.set (key, value);
}

// ---------------------------------------------------------------------------
void TortueGenialProcessor::loadPreset (int index)
{
    auto& all = presets.all();
    if (all.empty()) return;
    index = juce::jlimit (0, (int) all.size() - 1, index);
    const auto& p = all[(size_t) index];
    auto inst = presets.buildInstrument (p);
    presets.applyParams (p, state);
    if (live != nullptr) retired.push_back ({ live, juce::Time::getMillisecondCounter() });
    live = inst;
    engine.setInstrument (inst);
    session.requestReset();
    currentPreset = index;
}

void TortueGenialProcessor::flushPendingUpdates()
{
    // une note MIDI en mode Verrouiller met à jour le paramètre (hors thread audio)
    const int req = midiLatchRequest.exchange (-1);
    if (req >= 0) setParamValue (state, "sess.effect", (float) req);
}

void TortueGenialProcessor::timerCallback()
{
    flushPendingUpdates();

    // libère les anciens sons quand plus aucune voix ne peut les lire
    const auto now = juce::Time::getMillisecondCounter();
    if (! retired.empty())
        retired.erase (std::remove_if (retired.begin(), retired.end(),
                       [now] (auto& r) { return now - r.second > 3000; }), retired.end());
}

juce::Array<juce::var> TortueGenialProcessor::presetList() const
{
    juce::Array<juce::var> out;
    for (auto& p : presets.all())
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", p.name);
        o->setProperty ("category", p.category);
        o->setProperty ("bank", p.bank);
        o->setProperty ("group", p.group);
        o->setProperty ("tags", p.tags.joinIntoString (","));
        out.add (juce::var (o));
    }
    return out;
}

juce::Array<juce::var> TortueGenialProcessor::soundOverview() const
{
    juce::Array<juce::var> out;
    auto inst = live;
    const tg::SoundData* s = inst ? (inst->isKit ? inst->kit[0].get() : inst->main.get()) : nullptr;
    if (s == nullptr) return out;
    const int n = s->audio.getNumSamples(), bins = 400;
    for (int b = 0; b < bins; ++b)
    {
        int a = (int) ((int64_t) n * b / bins), e = juce::jmax (a + 1, (int) ((int64_t) n * (b + 1) / bins));
        out.add (s->audio.getMagnitude (0, a, juce::jmin (e, n) - a));
    }
    return out;
}

double TortueGenialProcessor::soundLengthSeconds() const
{
    auto inst = live;
    const tg::SoundData* s = inst ? (inst->isKit ? inst->kit[0].get() : inst->main.get()) : nullptr;
    return s ? s->audio.getNumSamples() / s->sampleRate : 0.0;
}

juce::Array<juce::var> TortueGenialProcessor::liveWave()
{
    juce::Array<juce::var> out;
    const int w = waveWrite.load(), span = 4096, bins = 256;
    for (int b = 0; b < bins; ++b)
    {
        float m = 0;
        for (int k = 0; k < span / bins; ++k)
        {
            int idx = (w - span + b * (span / bins) + k + kWave) % kWave;
            m = juce::jmax (m, std::abs (waveRing[(size_t) idx]));
        }
        out.add (m);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Les presets sont gérés par l'interface du plugin, pas par la liste de programmes de l'hôte :
// certains hôtes (FL Studio) changent de programme pendant le chargement de l'état.
int TortueGenialProcessor::getNumPrograms() { return 1; }
void TortueGenialProcessor::setCurrentProgram (int) {}
const juce::String TortueGenialProcessor::getProgramName (int) { return JucePlugin_Name; }

void TortueGenialProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = state.copyState();
    auto& all = presets.all();
    const int idx = currentPreset.load();
    s.setProperty ("preset", juce::isPositiveAndBelow (idx, (int) all.size()) ? all[(size_t) idx].name : juce::String(), nullptr);
    s.setProperty ("version", TG_VERSION_STRING, nullptr);
    {
        const juce::ScopedLock sl (uiLock);
        juce::ValueTree ui ("UI");
        for (auto& kv : projectUi) ui.setProperty (kv.name, kv.value, nullptr);
        ui.setProperty ("sessionMidiBase", sessionMidiBase.load(), nullptr);
        s.removeChild (s.getChildWithName ("UI"), nullptr);
        s.appendChild (ui, nullptr);
    }
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void TortueGenialProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (state.state.getType())) return;
        const int idx = presets.indexOf (tree.getProperty ("preset").toString());
        if (idx >= 0)
        {
            auto inst = presets.buildInstrument (presets.all()[(size_t) idx]);
            if (live != nullptr) retired.push_back ({ live, juce::Time::getMillisecondCounter() });
            live = inst;
            engine.setInstrument (inst);
            currentPreset = idx;
        }
        // interface mémorisée dans le projet (absente des anciens projets : on garde les réglages actuels)
        auto ui = tree.getChildWithName ("UI");
        if (ui.isValid())
        {
            const juce::ScopedLock sl (uiLock);
            for (int i = 0; i < ui.getNumProperties(); ++i)
            {
                auto name = ui.getPropertyName (i);
                if (name.toString() == "sessionMidiBase") sessionMidiBase = juce::jlimit (0, 120, (int) ui.getProperty (name));
                else projectUi.set (name, ui.getProperty (name));
            }
            tree.removeChild (ui, nullptr);
        }
        uiMomentary = -1; midiMomentary = -1;
        const bool hadSession = tree.getChildWithProperty ("id", "sess.effect").isValid();
        state.replaceState (tree);   // les valeurs du projet priment sur celles du preset
        if (! hadSession) setParamValue (state, "sess.effect", 0.f);   // ancien projet : Original
        session.requestReset();
    }
}

juce::AudioProcessorEditor* TortueGenialProcessor::createEditor()
{
   #if TG_HEADLESS
    return nullptr;
   #else
    return new TortueGenialEditor (*this);
   #endif
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TortueGenialProcessor(); }
