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
             "fbass", "pad", "pluck", "bell", "lead", "riser", "impact",
             "strings", "violin", "cello", "pizz", "brass", "trumpet", "sax", "flute",
             "marimba", "vibes", "xylo", "glock", "kalimba", "ksbass" };
}

juce::StringArray kitPieces() { return { "kick", "snare", "clap", "hat", "808", "perc", "openhat", "impact" }; }


// ---------------------------------------------------------------------------
// Instruments acoustiques (approximations par synthèse, en attendant de vrais
// enregistrements) : cordes frottées, cuivres, saxophone, flûte, percussions
// à lames (modal) et basses à cordes pincées (Karplus-Strong).
// ---------------------------------------------------------------------------
namespace
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void bandpass (double f, double q, double sr)
    {
        const double w = twoPi * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    void lowpass (double f, double q, double sr)
    {
        const double w = twoPi * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    float process (float x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; }
};

// Instrument tenu : boucle de sustain posée entre loopFrom et loopTo (secondes)
void setLoop (SoundData& s, double from, double to)
{
    s.loopable = true;
    s.loopStart = (int) (from * s.sampleRate);
    s.loopEnd = juce::jmin (s.audio.getNumSamples() - 1, (int) (to * s.sampleRate));
}

SoundPtr bowedOrBlown (const juce::String& kind, double sr, int v)
{
    const bool strings = kind == "strings", violin = kind == "violin", cello = kind == "cello";
    const bool brass = kind == "brass", trumpet = kind == "trumpet", sax = kind == "sax", flute = kind == "flute";
    const int root = cello ? 48 : (violin || trumpet) ? 67 : flute ? 72 : 60;
    auto s = make (kind, sr, 4.0, root);
    auto* d = s->audio.getWritePointer (0);
    Ctx c { sr };
    c.rng.seed (4321u + (unsigned) v);
    const double f0 = mtof (root);
    const int nVoices = strings ? 7 : (brass ? 4 : 1);
    double ph[8] {}, vibPh[8] {}, det[8] {}, vibRate[8] {};
    for (int k = 0; k < nVoices; ++k)
    {
        ph[k] = c.noise() * 0.5 + 0.5;
        det[k] = nVoices > 1 ? (k - (nVoices - 1) * 0.5) * (strings ? 0.0032 : 0.0025) : 0.0;
        vibRate[k] = (strings ? 4.6 : 5.2) + 0.35 * c.noise();
        vibPh[k] = c.noise() * 3.0;
    }
    Biquad f1, f2, f3, body, breathBp;
    if (sax) { f1.bandpass (520, 2.5, sr); f2.bandpass (1480, 3.0, sr); f3.bandpass (2600, 4.0, sr); }
    if (trumpet || brass) { f1.bandpass (1200, 1.2, sr); f2.bandpass (2400, 2.5, sr); }
    if (violin || cello || strings) { f1.bandpass (cello ? 300 : 480, 1.5, sr); f2.bandpass (cello ? 1100 : 2900, 2.0, sr); body.lowpass (cello ? 3500 : 6500, 0.7, sr); }
    breathBp.bandpass (flute ? f0 * 2 : 2000, flute ? 3.0 : 1.0, sr);
    OnePole lp, brightLp;

    const double attack = strings ? 0.35 : cello ? 0.18 : violin ? 0.12 : flute ? 0.06 : sax ? 0.04 : 0.03;
    for (int i = 0; i < s->audio.getNumSamples(); ++i)
    {
        const double t = i / sr;
        const double env = juce::jmin (1.0, t / attack);
        const double vibDepth = (sax || flute || violin || cello) ? 0.006 * juce::jlimit (0.0, 1.0, (t - 0.35) / 0.6) : strings ? 0.0035 : 0.002;
        double x = 0;
        for (int k = 0; k < nVoices; ++k)
        {
            vibPh[k] += twoPi * vibRate[k] / sr;
            double scoop = (brass || trumpet) ? -0.02 * std::exp (-t * 30) : 0.0;  // attaque « lip » des cuivres
            double f = f0 * (1.0 + det[k] + scoop + vibDepth * std::sin (vibPh[k]));
            ph[k] += f / sr; ph[k] -= std::floor (ph[k]);
            const double saw = 2 * ph[k] - 1;
            const double sq = ph[k] < (sax ? 0.42 : 0.5) ? 1.0 : -1.0;
            x += flute ? std::sin (ph[k] * twoPi) + 0.18 * std::sin (2 * ph[k] * twoPi)
               : sax ? 0.6 * sq + 0.4 * saw
               : saw;
        }
        x /= nVoices;
        float y = (float) x;
        const float n = c.noise();
        if (flute)
        {
            y = y * 0.85f + breathBp.process (n) * 0.35f * (float) (0.5 + 0.5 * std::exp (-t * 6));
        }
        else if (sax)
        {
            float raw = (float) std::tanh (x * 1.6);
            y = f1.process (raw) * 1.0f + f2.process (raw) * 0.7f + f3.process (raw) * 0.35f + raw * 0.15f;
            y += breathBp.process (n) * 0.05f;
        }
        else if (brass || trumpet)
        {
            // le timbre s'éclaircit avec le souffle
            const double bright = (trumpet ? 2500 : 1500) + (v == 1 ? 3000 : 1800) * env;
            float raw = brightLp.process ((float) x, coef (bright, sr));
            y = raw * 0.7f + f1.process (raw) * 0.6f + f2.process (raw) * 0.3f;
            y = (float) std::tanh (y * 1.5);
        }
        else // cordes frottées
        {
            float raw = (float) x + n * 0.015f * (float) env;  // bruit d'archet
            y = body.process (f1.process (raw) * 0.9f + f2.process (raw) * 0.5f + raw * 0.35f);
            if (strings && v == 1) y = lp.process (y, coef (2200, sr));            // cordes sombres
        }
        d[i] = y * (float) env;
    }
    normalise (*s, 0.8f);
    setLoop (*s, 1.2, 3.6);
    return s;
}

SoundPtr pizzicato (double sr)
{
    auto s = make ("pizz", sr, 1.5, 60);
    auto* d = s->audio.getWritePointer (0);
    const double f0 = mtof (60);
    Biquad body; body.bandpass (450, 1.2, sr);
    for (int i = 0; i < s->audio.getNumSamples(); ++i)
    {
        const double t = i / sr;
        double x = 0;
        for (int h = 1; h <= 8; ++h) x += std::sin (twoPi * f0 * h * t * (1 + 0.0004 * h * h)) * std::exp (-t * (4.0 + 2.5 * h)) / h;
        d[i] = (float) x * 0.8f + body.process ((float) x) * 0.6f;
    }
    normalise (*s, 0.8f);
    return s;
}

SoundPtr modal (const juce::String& kind, double sr, int v)
{
    // ratios et amortissements des partiels (lames, tines)
    struct Partial { double ratio, amp, decay; };
    std::vector<Partial> parts;
    int root = 60; double len = 2.5, thump = 0.0;
    if (kind == "marimba") { parts = { { 1, 1, 2.2 }, { 3.93, 0.35, 9 }, { 9.24, 0.12, 25 } }; thump = 0.25; len = 2.2; }
    else if (kind == "xylo") { parts = { { 1, 1, 6 }, { 3.0, 0.5, 12 }, { 6.0, 0.25, 22 } }; root = 72; thump = 0.15; len = 1.2; }
    else if (kind == "vibes") { parts = { { 1, 1, 0.55 }, { 4.0, 0.25, 3.0 }, { 10.0, 0.08, 8 } }; len = 5.0; }
    else if (kind == "glock") { parts = { { 1, 1, 0.9 }, { 2.76, 0.5, 2.5 }, { 5.40, 0.3, 5 }, { 8.93, 0.12, 9 } }; root = 84; len = 3.5; }
    else /* kalimba */ { parts = { { 1, 1, 1.4 }, { 5.92, 0.22, 7 }, { 16.7, 0.06, 20 } }; root = 72; thump = 0.3; len = 2.5; }
    auto s = make (kind, sr, len, root);
    auto* d = s->audio.getWritePointer (0);
    const double f0 = mtof (root);
    Ctx c { sr }; OnePole lp;
    for (int i = 0; i < s->audio.getNumSamples(); ++i)
    {
        const double t = i / sr;
        double x = 0;
        for (auto& pt : parts) x += pt.amp * std::sin (twoPi * f0 * pt.ratio * t) * std::exp (-t * pt.decay);
        if (kind == "vibes" && v == 1) x *= 1.0 - 0.35 * (0.5 + 0.5 * std::sin (twoPi * 5.5 * t));   // moteur de vibraphone
        if (thump > 0 && t < 0.02) x += lp.process (c.noise(), coef (1500, sr)) * thump * (1 - t / 0.02) * 3;
        d[i] = (float) x * (t < 0.0008 ? (float) (t / 0.0008) : 1.f);
    }
    normalise (*s, 0.8f);
    return s;
}

// Basse à cordes pincées (Karplus-Strong) : 0 finger, 1 pick, 2 slap, 3 upright, 4 fretless
SoundPtr ksBass (double sr, int v)
{
    const int root = 36;
    const double len = v == 3 ? 2.0 : 3.0;
    auto s = make ("ksbass", sr, len, root);
    auto* d = s->audio.getWritePointer (0);
    const double f0 = mtof (root);
    const double loopCutHz = v == 2 ? 3200 : v == 1 ? 2000 : v == 3 ? 550 : v == 4 ? 1100 : 900;
    const double aLoop = 1.0 - std::exp (-twoPi * loopCutHz / sr);
    // le filtre de boucle retarde un peu la corde : on raccourcit la ligne pour rester juste
    const int N = juce::jmax (2, (int) std::round (sr / f0 - (1.0 - aLoop) / aLoop));
    std::vector<float> line ((size_t) N);
    Ctx c { sr };
    c.rng.seed (999u + (unsigned) v);
    // excitation : bruit filtré (plus clair au médiator / slap)
    const double exBright = v == 1 ? 0.75 : v == 2 ? 0.95 : v == 3 ? 0.25 : v == 4 ? 0.3 : 0.4;
    float z = 0;
    for (int k = 0; k < N; ++k) { float n = c.noise(); z += (float) exBright * (n - z); line[(size_t) k] = z; }
    // position de pincement (filtre en peigne)
    std::vector<float> ex (line);
    const int pick = juce::jmax (1, (int) (N * (v == 2 ? 0.08 : v == 1 ? 0.12 : 0.22)));
    for (int k = 0; k < N; ++k) line[(size_t) k] = ex[(size_t) k] - 0.8f * ex[(size_t) ((k + pick) % N)];
    const double gain = v == 3 ? 0.988 : v == 4 ? 0.9985 : v == 2 ? 0.997 : 0.9975;   // tenue de la corde
    // filtre passe-bas dans la boucle : plus il est fermé, plus la corde est ronde (doigt) ; ouvert = slap / médiator
    const float la = (float) aLoop;
    float loopZ = 0;
    Biquad body; body.lowpass (v == 3 ? 900 : v == 2 ? 4000 : 2200, 0.8, sr);
    int idx = 0;
    for (int i = 0; i < s->audio.getNumSamples(); ++i)
    {
        const float cur = line[(size_t) idx];
        loopZ += la * (cur - loopZ);
        float y = (float) gain * loopZ;
        line[(size_t) idx] = y;
        idx = (idx + 1) % N;
        float out = body.process (cur);
        const double t = i / sr;
        if (v == 2 && t < 0.012) out += c.noise() * 0.6f * (float) (1 - t / 0.012);      // claquement du slap
        if (v == 3 && t < 0.03) out += (float) std::sin (twoPi * 70 * t) * 0.5f * (float) (1 - t / 0.03); // « thump » de contrebasse
        d[i] = out;
    }
    // niveau perçu homogène : on règle sur l'énergie des premières 400 ms, puis on arrondit les crêtes
    const int n0 = juce::jmin (s->audio.getNumSamples(), (int) (sr * 0.4));
    const float rms = s->audio.getRMSLevel (0, 0, n0);
    if (rms > 0.f)
    {
        const float g = 0.5f / rms;
        for (int i = 0; i < s->audio.getNumSamples(); ++i) d[i] = 0.85f * std::tanh (d[i] * g * 1.1f) / 1.1f;
    }
    const int nn = s->audio.getNumSamples(), fade = juce::jmin (nn, (int) (sr * 0.004));
    s->audio.applyGainRamp (nn - fade, fade, 1.f, 0.f);
    return s;
}
} // namespace

SoundPtr renderAcoustic (const juce::String& kind, double sr, int v)
{
    if (kind == "pizz") return pizzicato (sr);
    if (kind == "marimba" || kind == "vibes" || kind == "xylo" || kind == "glock" || kind == "kalimba") return modal (kind, sr, v);
    if (kind == "ksbass") return ksBass (sr, v);
    return bowedOrBlown (kind, sr, v);
}

SoundPtr render (const juce::String& kind, double sr, int v)
{
    static const juce::StringArray acoustic { "strings", "violin", "cello", "pizz", "brass", "trumpet", "sax", "flute",
                                              "marimba", "vibes", "xylo", "glock", "kalimba", "ksbass" };
    if (acoustic.contains (kind)) return renderAcoustic (kind, sr, v);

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
