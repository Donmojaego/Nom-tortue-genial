#include "FxRack.h"
#include <cmath>

namespace tg
{
void FxRack::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    lp.prepare (spec); hp.prepare (spec);
    lp.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    hp.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    juce::dsp::ProcessSpec mono { sampleRate, (juce::uint32) maxBlock, 1 };
    for (int i = 0; i < 3; ++i) { eqL[i].prepare (mono); eqR[i].prepare (mono); }
    for (auto& v : lastEq) v = 99;
    chorus.prepare (spec); flanger.prepare (spec);
    chorus.setCentreDelay (7.0f);
    flanger.setCentreDelay (1.5f);
    delay.setMaximumDelayInSamples ((int) (sampleRate * 4));
    delay.prepare (spec);
    reverb.prepare (spec);
    dry.setSize (2, maxBlock);
    rotLine.assign ((size_t) (sampleRate * 0.02) + 8, 0.f);
    reset();
}

void FxRack::reset()
{
    lp.reset(); hp.reset(); chorus.reset(); flanger.reset(); delay.reset(); reverb.reset();
    for (int i = 0; i < 3; ++i) { eqL[i].reset(); eqR[i].reset(); }
    lfoPhase = 0; gateGain = 1; limGain = 1; driveLpL = driveLpR = 0;
    std::fill (rotLine.begin(), rotLine.end(), 0.f); rotWrite = 0; rotLow = 0; hornPh = drumPh = 0;
}

static float lfoValue (int shape, double ph)
{
    ph -= std::floor (ph);
    switch (shape)
    {
        case 1: return ph < 0.5 ? 1.f : -1.f;
        case 2: return (float) (ph < 0.5 ? 4 * ph - 1 : 3 - 4 * ph);
        case 3: return (float) (2 * ph - 1);
        default: return (float) std::sin (ph * juce::MathConstants<double>::twoPi);
    }
}

void FxRack::process (juce::AudioBuffer<float>& buf, const FxParams& p)
{
    const int n = buf.getNumSamples();
    if (buf.getNumChannels() < 2) return;
    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);

    // ---- Filtres LP/HP, coupure modulée par le LFO (mise à jour tous les 16 échantillons)
    lp.setResonance (0.5f + p.resonance * 6.f);
    hp.setResonance (0.707f);
    hp.setCutoffFrequency (juce::jlimit (20.f, 20000.f, p.lowCut));
    for (int start = 0; start < n; start += 16)
    {
        const int len = juce::jmin (16, n - start);
        const float l = lfoValue (p.lfoShape, lfoPhase + p.lfoPhaseDeg / 360.0);
        const float fc = p.cutoff * std::pow (2.f, l * p.lfoDepth * 3.f);
        lp.setCutoffFrequency (juce::jlimit (30.f, (float) (sr * 0.45), fc));
        lfoPhase += p.lfoRate * len / sr;
        juce::dsp::AudioBlock<float> blk (buf);
        auto sub = blk.getSubBlock ((size_t) start, (size_t) len);
        juce::dsp::ProcessContextReplacing<float> ctx (sub);
        hp.process (ctx);
        lp.process (ctx);
    }
    lfoPhase -= std::floor (lfoPhase);

    // copie « sèche » pour le mix global
    dry.setSize (2, n, false, false, true);
    dry.copyFrom (0, 0, L, n); dry.copyFrom (1, 0, R, n);

    // ---- EQ 3 bandes
    if (p.eqOn)
    {
        const float g[3] { p.eqLow, p.eqMid, p.eqHigh };
        for (int b = 0; b < 3; ++b)
        {
            if (std::abs (g[b] - lastEq[b]) > 0.01f)
            {
                lastEq[b] = g[b];
                const float lin = juce::Decibels::decibelsToGain (g[b]);
                auto c = b == 0 ? juce::dsp::IIR::Coefficients<float>::makeLowShelf (sr, 200.f, 0.707f, lin)
                       : b == 1 ? juce::dsp::IIR::Coefficients<float>::makePeakFilter (sr, 1000.f, 0.8f, lin)
                                : juce::dsp::IIR::Coefficients<float>::makeHighShelf (sr, 5000.f, 0.707f, lin);
                *eqL[b].coefficients = *c; *eqR[b].coefficients = *c;
            }
            if (std::abs (g[b]) > 0.01f)
                for (int i = 0; i < n; ++i) { L[i] = eqL[b].processSample (L[i]); R[i] = eqR[b].processSample (R[i]); }
        }
    }

    // ---- Drive / saturation
    if (p.driveOn && p.driveMix > 0.001f)
    {
        const float k = 1.f + p.drive * 30.f, norm = 1.f / std::tanh (k);
        const float a = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * (800.0 + p.driveTone * 15000.0) / sr));
        for (int i = 0; i < n; ++i)
        {
            float wl = std::tanh (k * L[i]) * norm, wr = std::tanh (k * R[i]) * norm;
            driveLpL += a * (wl - driveLpL); driveLpR += a * (wr - driveLpR);
            L[i] += p.driveMix * (driveLpL * 0.8f - L[i]);
            R[i] += p.driveMix * (driveLpR * 0.8f - R[i]);
        }
    }

    juce::dsp::AudioBlock<float> block (buf);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // ---- Chorus / Flanger
    if (p.chorusOn && p.chorusMix > 0.001f)
    {
        chorus.setRate (p.chorusRate); chorus.setDepth (p.chorusDepth); chorus.setFeedback (0.f); chorus.setMix (p.chorusMix * 0.5f);
        chorus.process (ctx);
    }
    if (p.flangerOn && p.flangerMix > 0.001f)
    {
        flanger.setRate (p.flangerRate); flanger.setDepth (0.6f); flanger.setFeedback (p.flangerFeedback); flanger.setMix (p.flangerMix * 0.5f);
        flanger.process (ctx);
    }

    // ---- Cabine rotative (Hammond) : pavillon avec effet Doppler, tambour avec modulation d'amplitude
    if (p.rotaryOn && p.rotaryMix > 0.001f && ! rotLine.empty())
    {
        const double hornTarget = p.rotarySpeed == 1 ? 6.7 : 0.8, drumTarget = p.rotarySpeed == 1 ? 5.7 : 0.67;
        const double hornAcc = 1.0 / (0.7 * sr), drumAcc = 1.0 / (3.0 * sr);   // le tambour accélère plus lentement
        const float xo = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 800.0 / sr));
        const int size = (int) rotLine.size();
        const double base = 0.0012 * sr, depth = 0.0006 * sr;
        auto readAt = [&] (double d)
        {
            double pos = rotWrite - d; while (pos < 0) pos += size;
            const int i0 = (int) pos % size, i1 = (i0 + 1) % size; const float fr = (float) (pos - std::floor (pos));
            return rotLine[(size_t) i0] + fr * (rotLine[(size_t) i1] - rotLine[(size_t) i0]);
        };
        for (int i = 0; i < n; ++i)
        {
            hornHz += (hornTarget - hornHz) * hornAcc * 3.0;
            drumHz += (drumTarget - drumHz) * drumAcc * 3.0;
            hornPh += hornHz / sr; drumPh += drumHz / sr;
            if (hornPh > 1) hornPh -= 1;
            if (drumPh > 1) drumPh -= 1;
            const float m = 0.5f * (L[i] + R[i]);
            rotLow += xo * (m - rotLow);
            const float high = m - rotLow;
            rotLine[(size_t) rotWrite] = high;
            const double hs = std::sin (hornPh * juce::MathConstants<double>::twoPi), hc = std::cos (hornPh * juce::MathConstants<double>::twoPi);
            const double ds = std::sin (drumPh * juce::MathConstants<double>::twoPi);
            const float hornL = readAt (base + depth * hs) * (float) (1.0 + 0.35 * hs);
            const float hornR = readAt (base - depth * hs) * (float) (1.0 - 0.35 * hs + 0.1 * hc);
            const float drumL = rotLow * (float) (1.0 + 0.25 * ds), drumR = rotLow * (float) (1.0 - 0.25 * ds);
            rotWrite = (rotWrite + 1) % size;
            L[i] += p.rotaryMix * ((hornL + drumL) - L[i]);
            R[i] += p.rotaryMix * ((hornR + drumR) - R[i]);
        }
    }

    // ---- Stutter calé sur le tempo de l'hôte
    {
        static const double beatsPerStep[6] { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
        const double step = beatsPerStep[juce::jlimit (0, 5, p.stutterDivision)];
        const double beatsPerSample = p.bpm / 60.0 / sr;
        double beat = p.playing ? p.ppq : freeBeats;
        const float amount = p.stutterOn ? p.stutterDepth * p.stutterMix : 0.f;
        const float smooth = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));
        for (int i = 0; i < n; ++i)
        {
            double ph = std::fmod (beat / step, 1.0);
            float target = (amount > 0.f && ph >= 0.5) ? 1.f - amount : 1.f;
            gateGain += smooth * (target - gateGain);
            L[i] *= gateGain; R[i] *= gateGain;
            beat += beatsPerSample;
        }
        freeBeats = std::fmod (freeBeats + n * beatsPerSample, 64.0);
    }

    // ---- Delay synchronisé
    if (p.delayOn && p.delayMix > 0.001f)
    {
        static const double beats[4] { 0.25, 0.5, 1.0, 2.0 };
        const double secs = beats[juce::jlimit (0, 3, (int) std::round (p.delayTime * 3))] * 60.0 / juce::jmax (30.0, p.bpm);
        delay.setDelay ((float) juce::jlimit (1.0, sr * 3.9, secs * sr));
        for (int i = 0; i < n; ++i)
        {
            float dl = delay.popSample (0), dr = delay.popSample (1);
            delay.pushSample (0, L[i] + dr * p.delayFeedback);   // ping-pong léger
            delay.pushSample (1, R[i] + dl * p.delayFeedback);
            L[i] += dl * p.delayMix; R[i] += dr * p.delayMix;
        }
    }

    // ---- Reverb
    if (p.reverbOn && p.reverbMix > 0.001f)
    {
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = juce::jlimit (0.f, 0.98f, p.reverbSize * 0.55f + p.reverbDecay / 13.f);
        rp.damping = 0.45f;
        rp.wetLevel = p.reverbMix * 0.6f;
        rp.dryLevel = 1.f;
        rp.width = 1.f;
        reverb.setParameters (rp);
        reverb.process (ctx);
    }

    // ---- Mix global des effets
    if (p.fxMix < 0.999f)
        for (int i = 0; i < n; ++i)
        {
            L[i] = dry.getSample (0, i) + p.fxMix * (L[i] - dry.getSample (0, i));
            R[i] = dry.getSample (1, i) + p.fxMix * (R[i] - dry.getSample (1, i));
        }

    // ---- Largeur, panoramique, volume
    const float vol = juce::Decibels::decibelsToGain (p.volumeDb, -47.9f);
    const float pl = std::cos ((p.pan + 1.f) * juce::MathConstants<float>::pi * 0.25f) * juce::MathConstants<float>::sqrt2;
    const float pr = std::sin ((p.pan + 1.f) * juce::MathConstants<float>::pi * 0.25f) * juce::MathConstants<float>::sqrt2;
    for (int i = 0; i < n; ++i)
    {
        float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * p.width;
        L[i] = (m + s) * vol * juce::jmin (1.f, pl);
        R[i] = (m - s) * vol * juce::jmin (1.f, pr);
    }

}

void FxRack::protect (juce::AudioBuffer<float>& buf, const FxParams& p)
{
    const int n = buf.getNumSamples();
    if (buf.getNumChannels() < 2) return;
    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);
    // ---- Protection de sortie
    if (p.outputMode == 0)
    {
        for (int i = 0; i < n; ++i)
        {
            auto sc = [] (float x) { const float a = std::abs (x); return a < 0.7f ? x : std::copysign (0.7f + 0.3f * std::tanh ((a - 0.7f) / 0.3f), x); };
            L[i] = sc (L[i]); R[i] = sc (R[i]);
        }
    }
    else if (p.outputMode == 1)
    {
        const float rel = (float) std::exp (-1.0 / (0.08 * sr));
        for (int i = 0; i < n; ++i)
        {
            const float peak = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            const float want = peak > 0.95f ? 0.95f / peak : 1.f;
            limGain = want < limGain ? want : want + rel * (limGain - want);
            L[i] *= limGain; R[i] *= limGain;
        }
    }
}
} // namespace tg
