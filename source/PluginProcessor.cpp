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
            raw[r->getParameterID()] = state.getRawParameterValue (r->getParameterID());

    presets.scan();
    int start = presets.indexOf ("808 - Kame Saturated Glide");
    loadPreset (start >= 0 ? start : 0);
    startTimer (1000);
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
    monoScratch.setSize (2, preparedBlock);
    prepared = true;
    if (live != nullptr) engine.setInstrument (live);
}

float TortueGenialProcessor::f (const char* id) const { auto it = raw.find (id); return it != raw.end() ? it->second->load() : 0.f; }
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

    p.flangerOn = b ("flanger.on"); p.flangerRate = f ("flanger.rate"); p.flangerFeedback = f ("flanger.feedback"); p.flangerMix = f ("flanger.mix");

    p.stutterOn = b ("stutter.on") || rh > 0.01f || tp > 0.f;
    p.stutterDivision = c ("stutter.division");
    p.stutterDepth = b ("stutter.on") ? f ("stutter.depth") : 0.8f;
    p.stutterMix = juce::jmin (1.f, (b ("stutter.on") ? f ("stutter.mix") : 0.f) + rh * 0.8f + tp * 0.2f);

    p.delayOn = b ("delay.on") || sp > 0.01f;
    p.delayTime = f ("delay.time"); p.delayFeedback = f ("delay.feedback");
    p.delayMix = juce::jmin (1.f, (b ("delay.on") ? f ("delay.mix") : 0.f) + sp * 0.4f);

    p.reverbOn = b ("reverb.on") || sp > 0.01f;
    p.reverbSize = f ("reverb.size"); p.reverbDecay = f ("reverb.decay");
    p.reverbMix = juce::jmin (1.f, (b ("reverb.on") ? f ("reverb.mix") : 0.f) + sp * 0.5f);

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
            processChunk (part, sub);
        }
        return;
    }
    processChunk (buffer, midi);
}

void TortueGenialProcessor::processChunk (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{

    juce::Optional<juce::AudioPlayHead::PositionInfo> pos;
    if (auto* ph = getPlayHead()) pos = ph->getPosition();

    auto fxp = readFxParams (pos.hasValue() ? &*pos : nullptr);
    hostBpm = fxp.bpm;

    if (buffer.getNumChannels() < 2)
    {
        auto& tmp = monoScratch;
        tmp.setSize (2, buffer.getNumSamples(), false, false, true);
        engine.process (tmp, midi, readVoiceParams());
        fx.process (tmp, fxp);
        buffer.copyFrom (0, 0, tmp, 0, 0, buffer.getNumSamples());
        buffer.addFrom (0, 0, tmp, 1, 0, buffer.getNumSamples());
        buffer.applyGain (0.5f);
    }
    else
    {
        engine.process (buffer, midi, readVoiceParams());
        fx.process (buffer, fxp);
        for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, buffer.getNumSamples());
    }

    // copie pour l'affichage de la forme d'onde
    int w = waveWrite.load();
    const auto* L = buffer.getReadPointer (0);
    const auto* R = buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0);
    for (int i = 0; i < buffer.getNumSamples(); ++i) { waveRing[(size_t) w] = 0.5f * (L[i] + R[i]); w = (w + 1) % kWave; }
    waveWrite = w;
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
    currentPreset = index;
}

void TortueGenialProcessor::timerCallback()
{
    // libère les anciens sons quand plus aucune voix ne peut les lire
    const auto now = juce::Time::getMillisecondCounter();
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
const juce::String TortueGenialProcessor::getProgramName (int) { return "Tortue Génial"; }

void TortueGenialProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = state.copyState();
    auto& all = presets.all();
    const int idx = currentPreset.load();
    s.setProperty ("preset", juce::isPositiveAndBelow (idx, (int) all.size()) ? all[(size_t) idx].name : juce::String(), nullptr);
    s.setProperty ("version", TG_VERSION_STRING, nullptr);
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
        state.replaceState (tree);   // les valeurs du projet priment sur celles du preset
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
