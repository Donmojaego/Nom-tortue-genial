#include "SessionFx.h"
#include <cmath>

namespace tg
{
namespace
{
constexpr double kTwoPi = juce::MathConstants<double>::twoPi;
constexpr double kPi = juce::MathConstants<double>::pi;
const double phaserBeats[6] { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5 };   // 4/1 … 1/8
const double stutBeats[4] { 1.0, 0.5, 0.25, 0.125 };             // 1/4 … 1/32
const double chopBeats[4] { 2.0, 1.0, 0.5, 0.25 };               // 1/2 … 1/16
const double panBeats[5] { 4.0, 2.0, 1.0, 0.5, 0.25 };           // 1/1 … 1/16

inline float readLinear (const float* buf, int size, double pos)
{
    while (pos < 0) pos += size;
    const int i0 = (int) pos % size;
    const int i1 = (i0 + 1) % size;
    const float f = (float) (pos - std::floor (pos));
    return buf[i0] + f * (buf[i1] - buf[i0]);
}
} // namespace

void SessionFx::prepare (double sampleRate, int block)
{
    sr = sampleRate;
    maxBlock = juce::jmax (32, block);
    inBuf.setSize (2, maxBlock);
    bufA.setSize (2, maxBlock);
    bufB.setSize (2, maxBlock);

    dblSize = (int) (sr * 0.12) + 4;               // Doubler : 120 ms
    dblLine.assign ((size_t) dblSize * 2, 0.f);
    capSize = (int) (sr * 2.5) + 4;                // Stutter : jusqu'à une noire à 24 BPM
    capL.assign ((size_t) capSize, 0.f);
    capR.assign ((size_t) capSize, 0.f);
    psSize = (int) (sr * 0.25) + 4;                // Pitch Down : fenêtre 70 ms, marge 250 ms
    psL.assign ((size_t) psSize, 0.f);
    psR.assign ((size_t) psSize, 0.f);
    cur = prev = 0;
    fade = 1.f;
    resetAll();
}

void SessionFx::resetAll()
{
    for (auto& ch : apState) for (auto& s : ch) s = 0;
    phFb[0] = phFb[1] = 0;
    std::fill (dblLine.begin(), dblLine.end(), 0.f); dblWrite = 0; dblLfo = 0;
    stutPos = 0; sliceLen = 1;
    chopGain = 1.f;
    std::fill (psL.begin(), psL.end(), 0.f); std::fill (psR.begin(), psR.end(), 0.f);
    psWrite = 0; psPhase = 0; psTime = 0;
}

void SessionFx::activate (int fx, const SessionParams& p)
{
    switch (fx)
    {
        case 3:   // Stutter : nouvelle capture, longueur calée sur le tempo
        {
            const double secs = stutBeats[juce::jlimit (0, 3, p.stutDiv)] * 60.0 / juce::jmax (24.0, p.bpm);
            sliceLen = juce::jlimit (16, capSize - 1, (int) (secs * sr));
            stutPos = 0;
            break;
        }
        case 4: case 5: chopGain = 1.f; break;
        case 6: psTime = 0; psPhase = 0; break;
        case 1: for (auto& ch : apState) for (auto& s : ch) s = 0; phFb[0] = phFb[1] = 0; break;
        default: break;
    }
}

void SessionFx::process (juce::AudioBuffer<float>& buffer, const SessionParams& p)
{
    const int n = buffer.getNumSamples();
    if (n <= 0 || buffer.getNumChannels() < 2 || n > maxBlock) return;

    // Remise à zéro demandée (preset) ou départ du transport
    const bool startPlay = p.playing && ! wasPlaying;
    wasPlaying = p.playing;
    if (resetRequested.exchange (false) || startPlay)
    {
        resetAll();
        activate (cur, p);
    }

    const double beatsPerSample = p.bpm / 60.0 / sr;
    const double beat0 = p.playing ? p.ppq : freeBeat;
    freeBeat = std::fmod (freeBeat + n * beatsPerSample, 4096.0);

    // Les têtes d'enregistrement du Doubler et du Pitch Down restent alimentées
    // seulement quand l'effet sert : sinon, rien n'est calculé (économie CPU).
    const int target = juce::jlimit (0, kNumEffects - 1, p.effect);
    if (target != cur)
    {
        prev = (fade < 1.f) ? prev : cur;   // un changement pendant un fondu repart de l'effet sortant
        cur = target;
        fade = 0.f;
        const bool slow = cur == 6 || prev == 6;   // le Pitch Down revient plus doucement
        fadeStep = (float) (1.0 / ((slow ? 0.12 : 0.03) * sr));
        activate (cur, p);
    }

    if (cur == 0 && fade >= 1.f) return;   // Original : aucun traitement

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    inBuf.copyFrom (0, 0, L, n);
    inBuf.copyFrom (1, 0, R, n);
    const float* iL = inBuf.getReadPointer (0);
    const float* iR = inBuf.getReadPointer (1);

    render (cur, iL, iR, bufA.getWritePointer (0), bufA.getWritePointer (1), n, p, beat0);
    if (fade < 1.f)
    {
        render (prev, iL, iR, bufB.getWritePointer (0), bufB.getWritePointer (1), n, p, beat0);
        const float* aL = bufA.getReadPointer (0); const float* aR = bufA.getReadPointer (1);
        const float* bL = bufB.getReadPointer (0); const float* bR = bufB.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float g = fade < 1.f ? fade : 1.f;
            L[i] = aL[i] * g + bL[i] * (1.f - g);
            R[i] = aR[i] * g + bR[i] * (1.f - g);
            fade = juce::jmin (1.f, fade + fadeStep);
        }
    }
    else
    {
        buffer.copyFrom (0, 0, bufA, 0, 0, n);
        buffer.copyFrom (1, 0, bufA, 1, 0, n);
    }
}

void SessionFx::render (int fx, const float* iL, const float* iR, float* oL, float* oR, int n, const SessionParams& p, double beat0)
{
    const double bps = p.bpm / 60.0 / sr;
    switch (fx)
    {
        default:
        case 0:   // Original
            std::copy (iL, iL + n, oL); std::copy (iR, iR + n, oR);
            break;

        case 1:   // Phaser stéréo, balayage calé sur le tempo
        {
            const double period = phaserBeats[juce::jlimit (0, 5, p.phaserRate)];
            const double fLo = 180.0, fHi = 180.0 * std::pow (2.0, 1.0 + p.phaserDepth * 4.5);
            for (int i = 0; i < n; ++i)
            {
                const double beat = beat0 + i * bps;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const double ph = beat / period + (ch == 1 ? 0.25 : 0.0);
                    const double tri = 1.0 - std::abs (2.0 * (ph - std::floor (ph)) - 1.0);   // 0..1
                    const double f = fLo * std::pow (fHi / fLo, tri);
                    const double t = std::tan (kPi * juce::jmin (f, sr * 0.45) / sr);
                    const float a = (float) ((t - 1.0) / (t + 1.0));
                    const float in = ch == 0 ? iL[i] : iR[i];
                    float x = in + phFb[ch] * 0.35f;
                    for (int s = 0; s < 6; ++s)
                    {
                        const float y = a * x + apState[ch][s];
                        apState[ch][s] = x - a * y;
                        x = y;
                    }
                    phFb[ch] = x;
                    const float wet = 0.5f * (in + x);
                    (ch == 0 ? oL : oR)[i] = in + p.phaserMix * (wet - in);
                }
            }
            break;
        }

        case 2:   // Doubler : deux copies retardées, légère variation de hauteur, largeur contrôlée
        {
            const double base = juce::jlimit (5.0, 40.0, (double) p.dblDelayMs) * 0.001 * sr;
            const double fA = 0.27, fB = 0.33;
            auto amp = [&] (double f) { return juce::jmin (base * 0.6, p.dblDetune * 0.000578 * sr / (kTwoPi * f)); };
            const double ampA = amp (fA), ampB = amp (fB);
            const float w = p.dblWidth;
            const float gainComp = 0.74f;   // compensation de niveau
            float* line = dblLine.data();
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (iL[i] + iR[i]);
                line[dblWrite] = m;
                dblLfo += 1.0 / sr;
                const double dA = base + ampA * std::sin (kTwoPi * fA * dblLfo);
                const double dB = base * 1.37 + ampB * std::sin (kTwoPi * fB * dblLfo + 1.7);
                const float cA = readLinear (line, dblSize, dblWrite - dA);
                const float cB = readLinear (line, dblSize, dblWrite - dB);
                const float panA = 0.5f + 0.5f * w, panB = 0.5f - 0.5f * w;
                oL[i] = (iL[i] + 0.55f * (cA * panA + cB * panB)) * gainComp;
                oR[i] = (iR[i] + 0.55f * (cA * panB + cB * panA)) * gainComp;
                dblWrite = (dblWrite + 1) % dblSize;
            }
            break;
        }

        case 3:   // Stutter : la 1re tranche passe en direct et s'enregistre, puis se répète
        {
            const int playLen = juce::jmax (8, (int) (sliceLen * p.stutLength));
            const int f = juce::jmax (1, juce::jmin ((int) (0.0025 * sr), playLen / 4));
            for (int i = 0; i < n; ++i)
            {
                const int pos = stutPos % sliceLen;
                float sl, srr;
                if (stutPos < sliceLen) { capL[(size_t) pos] = iL[i]; capR[(size_t) pos] = iR[i]; sl = iL[i]; srr = iR[i]; }
                else { sl = capL[(size_t) pos]; srr = capR[(size_t) pos]; }
                float g = 0.f;
                if (pos < playLen)
                {
                    g = 1.f;
                    if (stutPos >= sliceLen && pos < f) g = (float) pos / f;           // entrée de répétition
                    if (pos > playLen - f) g = juce::jmin (g, (float) (playLen - pos) / f); // sortie
                }
                oL[i] = iL[i] * (1.f - p.stutMix) + sl * g * p.stutMix;
                oR[i] = iR[i] * (1.f - p.stutMix) + srr * g * p.stutMix;
                if (++stutPos >= sliceLen * 2) stutPos = sliceLen;   // reste dans la phase « répétition »
            }
            break;
        }

        case 4: case 5:   // Chop : gate rythmique calé sur le tempo, lissé
        {
            const double period = chopBeats[juce::jlimit (0, 3, fx == 4 ? p.chopADiv : p.chopBDiv)];
            const float coef = (float) (1.0 - std::exp (-1.0 / (juce::jmax (0.5f, p.chopSmoothMs) * 0.001 * sr)));
            for (int i = 0; i < n; ++i)
            {
                const double ph = (beat0 + i * bps) / period;
                const float target = (ph - std::floor (ph)) < 0.5 ? 1.f : 1.f - p.chopDepth;
                chopGain += coef * (target - chopGain);
                oL[i] = iL[i] * chopGain;
                oR[i] = iR[i] * chopGain;
            }
            break;
        }

        case 6:   // Pitch Down : descente progressive, décaleur à deux têtes (continuité temporelle)
        {
            const double W = 0.07 * sr;
            for (int i = 0; i < n; ++i)
            {
                psL[(size_t) psWrite] = iL[i];
                psR[(size_t) psWrite] = iR[i];
                const double x = juce::jlimit (0.0, 1.0, psTime / juce::jmax (1.0, p.pitchTimeMs * 0.001 * sr));
                const double shaped = std::pow (x, 1.0 + 2.0 * p.pitchCurve);         // 0 = linéaire, 1 = s'accélère
                const double ratio = std::pow (2.0, -p.pitchRange * shaped / 12.0);
                psPhase += (1.0 - ratio) / W;
                psPhase -= std::floor (psPhase);
                float l = 0, r = 0;
                for (int k = 0; k < 2; ++k)
                {
                    double ph = psPhase + 0.5 * k; ph -= std::floor (ph);
                    const double d = 1.0 + ph * W;
                    const float win = (float) std::pow (std::sin (kPi * ph), 2.0);
                    l += readLinear (psL.data(), psSize, psWrite - d) * win;
                    r += readLinear (psR.data(), psSize, psWrite - d) * win;
                }
                // au tout début la tête n'a pas d'historique : on part du signal direct
                const float dryMix = (float) juce::jlimit (0.0, 1.0, 1.0 - psTime / (0.02 * sr));
                oL[i] = l * (1.f - dryMix) + iL[i] * dryMix;
                oR[i] = r * (1.f - dryMix) + iR[i] * dryMix;
                psWrite = (psWrite + 1) % psSize;
                psTime += 1.0;
            }
            break;
        }

        case 7:   // Auto Pan calé sur le tempo
        {
            const double period = panBeats[juce::jlimit (0, 4, p.panRate)];
            const double off = p.panPhaseDeg / 360.0;
            for (int i = 0; i < n; ++i)
            {
                const double ph = (beat0 + i * bps) / period + off;
                const float pan = p.panDepth * (float) std::sin (kTwoPi * ph);   // -1 … 1, courbe douce
                const float th = (pan + 1.f) * juce::MathConstants<float>::pi * 0.25f;
                const float gl = juce::jmin (1.f, std::cos (th) * juce::MathConstants<float>::sqrt2);
                const float gr = juce::jmin (1.f, std::sin (th) * juce::MathConstants<float>::sqrt2);
                oL[i] = iL[i] * gl;
                oR[i] = iR[i] * gr;
            }
            break;
        }
    }
}
} // namespace tg
