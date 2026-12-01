#include "SampleEngine.h"
#include <cmath>
#include <cstdint>
#include <climits>

namespace tg
{
void SampleEngine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& v : voices) { v = Voice{}; v.adsr.setSampleRate (sr); }
    numActive = 0;
}

void SampleEngine::setInstrument (InstrumentPtr inst)
{
    const juce::SpinLock::ScopedLockType sl (instLock);
    pending = std::move (inst);
}

InstrumentPtr SampleEngine::getInstrument() const
{
    const juce::SpinLock::ScopedLockType sl (instLock);
    return pending != nullptr ? pending : current;
}

void SampleEngine::allNotesOff()
{
    for (auto& v : voices)
        if (v.active) { v.released = true; v.oneShot = false; v.releaseFade = juce::jmin (v.releaseFade, 0.999f); }
    std::fill (std::begin (held), std::end (held), false);
    lastNote = -1;
}

const SoundData* SampleEngine::soundFor (const Instrument& inst, int note, int& root) const
{
    if (inst.isKit)
    {
        auto idx = ((note - 36) % 8 + 8) % 8;
        auto* s = inst.kit[(size_t) idx].get();
        root = note; // pas de transposition sur un kit
        return s;
    }
    if (! inst.zones.empty())
    {
        const Instrument::Zone* best = &inst.zones.front();
        int dist = 1000;
        for (auto& z : inst.zones)
        {
            if (note >= z.lo && note <= z.hi) { best = &z; dist = 0; break; }
            const int d = note < z.lo ? z.lo - note : note - z.hi;
            if (d < dist) { dist = d; best = &z; }
        }
        if (best->sound == nullptr) return nullptr;
        root = best->sound->rootNote;
        return best->sound.get();
    }
    if (inst.main == nullptr) return nullptr;
    root = inst.main->rootNote;
    return inst.main.get();
}

double SampleEngine::incFor (const SoundData& s, int note, const VoiceParams& p, int transpose) const
{
    juce::ignoreUnused (s);
    return std::pow (2.0, (note + p.pitch + transpose) / 12.0);
}

void SampleEngine::startNote (int note, float vel, const VoiceParams& p)
{
    if (current == nullptr) return;
    int root = 60;
    auto* snd = soundFor (*current, note, root);
    if (snd == nullptr) return;

    const double baseInc = std::pow (2.0, (note - root - snd->tuneCents / 100.0 + (current->isKit ? 0.0 : p.pitch) + current->transpose) / 12.0)
                         * snd->sampleRate / sr;
    held[note & 127] = true;

    juce::ADSR::Parameters env { p.attackMs / 1000.f, p.decayMs / 1000.f, p.sustain, p.releaseMs / 1000.f };
    if (current->oneShot) env = { 0.0005f, 0.0f, 1.0f, 0.05f };

    // Mono / Legato : une seule voix, glide de hauteur
    if (! current->isKit && p.voiceMode != 0)
    {
        Voice* mv = nullptr;
        for (auto& v : voices) if (v.active && ! v.released) { mv = &v; break; }
        if (mv != nullptr)
        {
            for (auto& v : voices) if (&v != mv && v.active) v.released = true, v.adsr.noteOff();
            mv->note = note;
            mv->targetInc = baseInc;
            if (p.glideMs <= 0.5f) mv->inc = baseInc;
            if (p.voiceMode == 1) // mono : on relance le son mais on garde la glisse
            {
                mv->pos = p.reverse ? (double) snd->audio.getNumSamples() * p.end - 1.0 : (double) snd->audio.getNumSamples() * p.start;
                mv->ageSamples = 0;
                mv->vel = vel;
                mv->adsr.setParameters (env);
                mv->adsr.noteOn();
            }
            lastNote = note;
            return;
        }
    }

    // choisir une voix libre, sinon voler la plus ancienne
    Voice* v = nullptr;
    const int limit = juce::jlimit (1, kMaxVoices, (! current->isKit && p.voiceMode != 0) ? 1 : p.maxVoices);
    int used = 0;
    for (auto& x : voices) if (x.active) ++used;
    for (auto& x : voices) if (! x.active) { v = &x; break; }
    if (v == nullptr || used >= limit)
    {
        Voice* oldest = nullptr;
        for (auto& x : voices) if (x.active && (oldest == nullptr || x.order < oldest->order)) oldest = &x;
        if (oldest != nullptr && used >= limit) { oldest->released = true; oldest->oneShot = false; oldest->releaseFade = 0.999f; }
        if (v == nullptr) v = oldest;
    }
    if (v == nullptr) return;

    const int len = snd->audio.getNumSamples();
    v->active = true;
    v->released = false;
    v->releaseFade = 1.f;
    v->note = note;
    v->vel = vel;
    v->sound = snd;
    v->is808 = snd->is808;
    v->oneShot = current->oneShot;
    v->pos = p.reverse ? (double) len * p.end - 1.0 : (double) len * p.start;
    v->targetInc = baseInc;
    v->inc = (p.voiceMode != 0 && lastNote >= 0 && p.glideMs > 0.5f && ! current->isKit)
                 ? std::pow (2.0, (lastNote - note) / 12.0) * baseInc : baseInc;
    v->ageSamples = 0;
    v->order = ++counter;
    v->adsr.setSampleRate (sr);
    v->adsr.setParameters (env);
    v->adsr.reset();
    v->adsr.noteOn();
    lastNote = note;
}

void SampleEngine::stopNote (int note, const VoiceParams& p)
{
    held[note & 127] = false;

    if (current != nullptr && ! current->isKit && p.voiceMode != 0)
    {
        // revenir à une autre note encore tenue (legato)
        int back = -1;
        for (int n = 127; n >= 0; --n) if (held[n]) { back = n; break; }
        for (auto& v : voices)
        {
            if (! v.active || v.released || v.note != note) continue;
            if (back >= 0)
            {
                int root = v.sound != nullptr ? v.sound->rootNote : 60;
                v.note = back;
                v.targetInc = std::pow (2.0, (back - root + p.pitch + current->transpose) / 12.0) * (v.sound ? v.sound->sampleRate : sr) / sr;
                lastNote = back;
            }
            else { v.released = true; v.adsr.noteOff(); }
        }
        return;
    }

    for (auto& v : voices)
        if (v.active && ! v.released && v.note == note && ! v.oneShot)
        {
            v.released = true;
            v.adsr.noteOff();
        }
}

static inline float hermite (const float* d, int len, double pos)
{
    const int i = (int) std::floor (pos);
    const float f = (float) (pos - i);
    auto at = [d, len] (int k) { return (k >= 0 && k < len) ? d[k] : 0.f; };
    const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

void SampleEngine::renderVoice (Voice& v, float* L, float* R, int n, const VoiceParams& p)
{
    const auto& a = v.sound->audio;
    const int len = a.getNumSamples();
    const float* dl = a.getReadPointer (0);
    const float* dr = a.getNumChannels() > 1 ? a.getReadPointer (1) : dl;

    const bool sustainLoop = v.sound->loopStart >= 0 && v.sound->loopEnd > v.sound->loopStart + 64 && ! p.reverse;
    const double s0 = sustainLoop ? (double) v.sound->loopStart : juce::jlimit (0.0, (double) len - 2, (double) len * p.start);
    const double s1 = sustainLoop ? (double) v.sound->loopEnd : juce::jlimit (s0 + 1.0, (double) len, (double) len * p.end);
    const double loopLen = s1 - s0;
    const double xf = loopLen * juce::jmax (sustainLoop ? 0.6f : 0.f, p.crossfade) * 0.25;
    const bool loop = (p.loop || sustainLoop) && ! v.oneShot;

    const double glideCoef = p.glideMs > 0.5f ? 1.0 - std::exp (-1.0 / (p.glideMs * 0.001 * sr / 3.0)) : 1.0;
    const float velGain = 0.5f * ((1.f - p.velocitySens) + p.velocitySens * v.vel);   // -6 dB de marge par voix
    const float fadeStep = (float) (1.0 / (0.006 * sr));
    const double tA = p.tAttackMs * 0.001 * sr, tH = p.tHoldMs * 0.001 * sr, tX = 0.03 * sr;
    const float punch = juce::Decibels::decibelsToGain (p.punchDb), sus = juce::Decibels::decibelsToGain (p.sustainDb);
    const double tau808 = juce::jmax (1.0, p.decay808Ms * 0.001 * sr / 3.0);

    for (int i = 0; i < n; ++i)
    {
        v.inc += (v.targetInc - v.inc) * glideCoef;

        // lecture avec boucle / reverse
        if (! p.reverse)
        {
            if (v.pos >= s1)
            {
                if (loop) v.pos -= loopLen;
                else { v.active = false; break; }
            }
        }
        else if (v.pos < s0)
        {
            if (loop) v.pos += loopLen;
            else { v.active = false; break; }
        }

        float sl = hermite (dl, len, v.pos), sr_ = dr == dl ? sl : hermite (dr, len, v.pos);
        if (loop && xf > 1.0)
        {
            const double edge = p.reverse ? (v.pos - s0) : (s1 - v.pos);
            if (edge < xf)
            {
                const float w = (float) (1.0 - edge / xf);
                const double other = p.reverse ? v.pos + loopLen : v.pos - loopLen;
                const float ol = hermite (dl, len, other), orr = dr == dl ? ol : hermite (dr, len, other);
                sl = sl * (1.f - w) + ol * w;
                sr_ = sr_ * (1.f - w) + orr * w;
            }
        }

        float g = v.adsr.getNextSample() * velGain;

        // Attaque (transient) : punch pendant attack+hold puis vers sustain
        float tg = 1.f;
        const double age = v.ageSamples;
        if (age < tA) tg = 1.f + (punch - 1.f) * (float) (age / juce::jmax (1.0, tA));
        else if (age < tA + tH) tg = punch;
        else if (age < tA + tH + tX) tg = punch + (sus - punch) * (float) ((age - tA - tH) / tX);
        else tg = sus;
        g *= 1.f + p.tMix * (tg - 1.f);

        if (v.is808) g *= (float) std::exp (-age / tau808);

        if (v.releaseFade < 1.f)
        {
            v.releaseFade -= fadeStep;
            if (v.releaseFade <= 0.f) { v.active = false; break; }
            g *= v.releaseFade;
        }

        L[i] += sl * g;
        R[i] += sr_ * g;

        v.pos += p.reverse ? -v.inc : v.inc;
        v.ageSamples += 1.0;

        if (v.released && ! v.adsr.isActive()) { v.active = false; break; }
    }
}

void SampleEngine::process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const VoiceParams& p)
{
    // Changement d'instrument (sans attendre si le verrou est pris)
    if (instLock.tryEnter())
    {
        if (pending != nullptr)
        {
            for (auto& v : voices) if (v.active) { v.releaseFade = juce::jmin (v.releaseFade, 0.999f); v.oneShot = false; }
            current = std::move (pending);
            pending = nullptr;
            lastNote = -1;
        }
        instLock.exit();
    }

    out.clear();
    auto* L = out.getWritePointer (0);
    auto* R = out.getNumChannels() > 1 ? out.getWritePointer (1) : L;
    const int total = out.getNumSamples();
    int pos = 0;

    const int64_t blockStart = clock;
    auto renderSpan = [&] (int end)
    {
        if (end <= pos) return;
        for (auto& v : voices)
            if (v.active && v.sound != nullptr)
                renderVoice (v, L + pos, R + pos, end - pos, p);
        pos = end;
    };
    // rend jusqu'à `end` en démarrant au bon moment les notes égrenées par le strum
    auto renderTo = [&] (int end)
    {
        for (;;)
        {
            int64_t next = INT64_MAX; int which = -1;
            for (int k = 0; k < (int) strumQueue.size(); ++k)
                if (strumQueue[(size_t) k].note >= 0 && strumQueue[(size_t) k].due < next) { next = strumQueue[(size_t) k].due; which = k; }
            if (which < 0 || next >= blockStart + end) break;
            renderSpan (juce::jlimit (pos, end, (int) (next - blockStart)));
            auto& pe = strumQueue[(size_t) which];
            startNote (pe.note, pe.vel, p);
            if (pe.released) stopNote (pe.note, p);
            pe.note = -1;
        }
        renderSpan (end);
    };

    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, total, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int64_t now = blockStart + meta.samplePosition;
            chordIndex = (now - lastOnTime < (int64_t) (0.03 * sr)) ? chordIndex + 1 : 0;   // notes d'un même accord
            lastOnTime = now;
            const int64_t delay = (int64_t) (chordIndex * p.strumMs * 0.001 * sr);
            bool queued = false;
            if (delay > 0)
                for (auto& pe : strumQueue)
                    if (pe.note < 0) { pe = { m.getNoteNumber(), m.getFloatVelocity(), now + delay, false }; queued = true; break; }
            if (! queued) startNote (m.getNoteNumber(), m.getFloatVelocity(), p);
        }
        else if (m.isNoteOff())
        {
            bool wasPending = false;
            for (auto& pe : strumQueue) if (pe.note == m.getNoteNumber()) { pe.released = true; wasPending = true; }
            if (! wasPending) stopNote (m.getNoteNumber(), p);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { for (auto& pe : strumQueue) pe.note = -1; allNotesOff(); }
    }
    renderTo (total);
    clock += total;

    if (R == L) {} // mono : rien à faire
    int n = 0;
    for (auto& v : voices) if (v.active) ++n;
    numActive = n;
}
} // namespace tg
