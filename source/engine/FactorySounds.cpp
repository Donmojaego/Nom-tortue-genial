#include "FactorySounds.h"
#include <cmath>
#include <random>

namespace tg::factory
{
namespace
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;
inline double mtof (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); }

struct Ctx
{
    double sr;
    std::mt19937 rng { 1234 };
    std::uniform_real_distribution<float> uni { -1.f, 1.f };
    float noise() { return uni (rng); }
};

std::shared_ptr<SoundData> make (const juce::String& name, double sr, double seconds, int root, bool loopable = false)
{
    auto s = std::make_shared<SoundData>();
    s->name = name;
    s->sampleRate = sr;
    s->rootNote = root;
    s->loopable = loopable;
    s->audio.setSize (1, juce::jmax (1, (int) (sr * seconds)));
    s->audio.clear();
    return s;
}

// filtre passe-bas à un pôle (simple et suffisant pour la synthèse hors temps réel)
struct OnePole { float z = 0; float process (float x, float a) { z += a * (x - z); return z; } };
inline float coef (double hz, double sr) { return (float) (1.0 - std::exp (-twoPi * hz / sr)); }

void normalise (SoundData& s, float peak = 0.89f)
{
    auto m = s.audio.getMagnitude (0, s.audio.getNumSamples());
    if (m > 0.f) s.audio.applyGain (peak / m);
    // micro fondu de fin pour éviter les clics
    auto n = s.audio.getNumSamples();
    auto f = juce::jmin (n, (int) (s.sampleRate * 0.004));
    s.audio.applyGainRamp (n - f, f, 1.f, 0.f);
}
} // namespace

juce::StringArray kinds()
{
    return { "kick", "snare", "clap", "hat", "808", "sub", "ep", "wurli", "clav", "felt",
             "fbass", "pad", "pluck", "bell", "lead", "riser", "impact" };
}

juce::StringArray kitPieces() { return { "kick", "snare", "clap", "hat", "808", "perc", "openhat", "impact" }; }

SoundPtr render (const juce::String& kind, double sr, int v)
{
    Ctx c { sr };
    c.rng.seed (1000u + (unsigned) v * 77u);

    if (kind == "kick")
    {
        auto s = make ("Kick", sr, 0.6, 36);
        auto* d = s->audio.getWritePointer (0);
        double ph = 0;
        const double f0 = 150.0 + v * 20.0, f1 = 42.0 - v * 2.0;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            double t = i / sr;
            double f = f1 + (f0 - f1) * std::exp (-t * 28.0);
            ph += twoPi * f / sr;
            float env = (float) std::exp (-t * (6.0 + v));
            float click = t < 0.004 ? c.noise() * (float) (1.0 - t / 0.004) * 0.4f : 0.f;
            d[i] = (float) std::tanh (1.6 * std::sin (ph)) * env + click;
        }
        normalise (*s);
        return s;
    }
    if (kind == "snare" || kind == "clap" || kind == "hat" || kind == "openhat" || kind == "perc")
    {
        double len = kind == "hat" ? 0.12 : kind == "openhat" ? 0.5 : kind == "perc" ? 0.3 : 0.35;
        auto s = make (kind, sr, len, 60);
        auto* d = s->audio.getWritePointer (0);
        OnePole lp, lp2; double ph = 0;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            double t = i / sr;
            float n = c.noise();
            float x = 0;
            if (kind == "snare")
            {
                ph += twoPi * (185.0 + 40.0 * std::exp (-t * 40)) / sr;
                float hp = n - lp.process (n, coef (1500, sr));
                x = hp * (float) std::exp (-t * 18) * 0.8f + (float) std::sin (ph) * (float) std::exp (-t * 30) * 0.7f;
            }
            else if (kind == "clap")
            {
                float bp = lp2.process (n - lp.process (n, coef (900, sr)), coef (3000, sr));
                double e = 0;
                for (double o : { 0.0, 0.011, 0.022 }) if (t >= o) e = juce::jmax (e, std::exp (-(t - o) * 180));
                if (t >= 0.033) e = juce::jmax (e, 0.8 * std::exp (-(t - 0.033) * 16));
                x = bp * (float) e * 2.5f;
            }
            else if (kind == "perc")
            {
                ph += twoPi * (420.0 + v * 60) * (1 + 0.3 * std::exp (-t * 60)) / sr;
                x = (float) std::sin (ph) * (float) std::exp (-t * 14);
            }
            else
            {
                float hp = n - lp.process (n, coef (7000, sr));
                x = hp * (float) std::exp (-t * (kind == "hat" ? 45 : 7));
            }
            d[i] = x;
        }
        normalise (*s, kind == "hat" ? 0.6f : 0.85f);
        return s;
    }
    if (kind == "808")
    {
        // variantes : 0 clean, 1 long, 2 saturé, 3 distordu, 4 court
        const double len = v == 4 ? 0.7 : v == 1 ? 3.5 : 2.4;
        auto s = make ("808", sr, len, 36);
        s->is808 = true;
        auto* d = s->audio.getWritePointer (0);
        const double f = mtof (36);
        const double drive = v == 2 ? 3.0 : v == 3 ? 9.0 : 1.2;
        const double decay = v == 4 ? 5.0 : v == 1 ? 0.9 : 1.6;
        double ph = 0;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            double t = i / sr;
            double fr = f * (1.0 + 1.6 * std::exp (-t * 45));
            ph += twoPi * fr / sr;
            double x = std::sin (ph) * std::exp (-t * decay);
            d[i] = (float) (std::tanh (drive * x) / std::tanh (drive));
        }
        normalise (*s);
        return s;
    }
    if (kind == "sub")
    {
        auto s = make ("Sub", sr, 2.0, 36, true);
        auto* d = s->audio.getWritePointer (0);
        double ph = 0; OnePole lp;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            ph += twoPi * mtof (36) / sr;
            double x = std::sin (ph) + (v == 3 ? 0.25 * std::sin (2 * ph) : 0.0) + (v == 1 ? 0.0 : 0.04 * std::sin (3 * ph));
            d[i] = (float) std::tanh (x * (v == 2 ? 1.6 : 1.1));
        }
        normalise (*s, 0.85f);
        return s;
    }
    if (kind == "ep" || kind == "wurli" || kind == "felt" || kind == "bell")
    {
        // Pianos électriques et cloches par synthèse FM (provisoire, en attendant les vrais samples)
        const bool w = kind == "wurli", f = kind == "felt", b = kind == "bell";
        auto s = make (kind, sr, b ? 3.0 : 3.2, 60);
        auto* d = s->audio.getWritePointer (0);
        const double fc = mtof (60);
        const double ratio = w ? 2.0 : b ? 3.5 : 1.0;
        const double index0 = w ? 3.2 : b ? 4.0 : f ? 0.8 : 1.8;
        double pc = 0, pm = 0;
        OnePole lp;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            double t = i / sr;
            double idx = index0 * std::exp (-t * (w ? 3.0 : 2.2)) + 0.15;
            pm += twoPi * fc * ratio / sr;
            pc += twoPi * fc / sr;
            double x = std::sin (pc + idx * std::sin (pm));
            if (! b) x += 0.25 * std::sin (2 * pc) * std::exp (-t * 3);          // corps
            double env = (t < 0.002 ? t / 0.002 : 1.0) * std::exp (-t * (b ? 1.6 : f ? 1.1 : 0.85));
            float y = (float) (x * env);
            if (w && v == 1) y = (float) std::tanh (y * 3.0);                     // Wurli dirty
            if (f) y = lp.process (y, coef (1800, sr));                           // feutre
            d[i] = y;
        }
        normalise (*s, 0.8f);
        return s;
    }
    if (kind == "clav" || kind == "pluck" || kind == "fbass" || kind == "lead" || kind == "pad")
    {
        const bool pad = kind == "pad", lead = kind == "lead", bass = kind == "fbass";
        const int root = bass ? 36 : 60;
        auto s = make (kind, sr, pad ? 4.0 : lead ? 2.5 : 1.6, root, pad || lead);
        auto* d = s->audio.getWritePointer (0);
        const double f = mtof (root);
        double ph[3] = { 0, 0.33, 0.66 };
        const double det[3] = { -0.006, 0.0, 0.0071 };
        OnePole lp1, lp2;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            double t = i / sr;
            double x = 0;
            int voices = pad ? 3 : lead ? 2 : 1;
            for (int k = 0; k < voices; ++k)
            {
                ph[k] += f * (1 + det[k]) / sr;
                ph[k] -= std::floor (ph[k]);
                double saw = 2 * ph[k] - 1;
                double sq = ph[k] < 0.5 ? 1.0 : -1.0;
                x += (kind == "clav" || lead) ? (k == 0 ? sq : saw) : saw;
            }
            x /= voices;
            double cutoff = pad ? 1400 + 500 * std::sin (t * 1.3)
                          : bass ? 380 + 2200 * std::exp (-t * 12)
                          : kind == "clav" ? 900 + 4000 * std::exp (-t * 30)
                          : lead ? 3200 : 300 + 6000 * std::exp (-t * 14);
            float y = lp2.process (lp1.process ((float) x, coef (cutoff, sr)), coef (cutoff, sr));
            double env = pad ? juce::jmin (1.0, t / 0.35) : (t < 0.003 ? t / 0.003 : 1.0);
            if (kind == "pluck") env *= std::exp (-t * 6);
            if (kind == "clav") env *= std::exp (-t * 4);
            if (bass) env *= std::exp (-t * 1.4);
            d[i] = (float) (y * env);
        }
        normalise (*s, 0.8f);
        return s;
    }
    if (kind == "riser" || kind == "impact")
    {
        const bool r = kind == "riser";
        auto s = make (kind, sr, r ? 2.2 : 2.0, 60);
        auto* d = s->audio.getWritePointer (0);
        OnePole a, b2; double ph = 0;
        for (int i = 0; i < s->audio.getNumSamples(); ++i)
        {
            double t = i / sr;
            float n = c.noise();
            if (r)
            {
                double fc = 300 * std::pow (8000.0 / 300.0, juce::jmin (1.0, t / 2.0));
                float bp = b2.process (n - a.process (n, coef (fc * 0.7, sr)), coef (fc * 1.3, sr));
                d[i] = bp * (float) juce::jmin (1.0, t / 2.0) * (t > 2.1 ? 0.f : 1.f) * 2.f;
            }
            else
            {
                ph += twoPi * (30 + 60 * std::exp (-t * 3)) / sr;
                d[i] = (float) (std::sin (ph) * std::exp (-t * 2.2)) + a.process (n, coef (900, sr)) * (float) std::exp (-t * 3) * 1.5f;
            }
        }
        normalise (*s);
        return s;
    }
    // inconnu : silence court
    return make ("vide", sr, 0.1, 60);
}
} // namespace tg::factory
