// Tests hors DAW de Tortue Génial.
// 1) chaque preset : son présent, ni NaN ni dépassement, CPU
// 2) Session : les 8 modulations, calage tempo, absence de clic aux changements, MIDI, Maintenir/Verrouiller
// 3) changement de fréquence d'échantillonnage, état du projet (sauvegarde / réouverture / ancien projet)
// 4) banques importées (manifeste, catégories lead/pad, retrait logique)
// Usage : TortueGenialRenderTest <dossier de sortie> [rapport.md]
#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>
#include <cstdio>

namespace
{
juce::StringArray report;
int failures = 0;

void check (bool ok, const juce::String& what)
{
    if (! ok) ++failures;
    const auto line = juce::String (ok ? "- [OK] " : juce::String (juce::CharPointer_UTF8 ("- [ÉCHEC] "))) + what;
    report.add (line);
    std::printf ("%s\n", line.toRawUTF8());
}

struct TestPlayHead : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing);
        return p;
    }
};

void setParam (TortueGenialProcessor& proc, const char* id, float plain)
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id)))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

float getParam (TortueGenialProcessor& proc, const char* id)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.state.getParameter (id));
    return p ? p->convertFrom0to1 (p->getValue()) : -999.f;
}

// rend `seconds` secondes ; `events` (échantillon, message) ; `perBlock` appelé avant chaque bloc
juce::AudioBuffer<float> render (TortueGenialProcessor& proc, double sr, int block, double seconds,
                                 std::vector<std::pair<int, juce::MidiMessage>> events,
                                 std::function<void (int)> perBlock = {}, TestPlayHead* ph = nullptr)
{
    const int total = (int) (sr * seconds);
    juce::AudioBuffer<float> out (2, total), buf (2, block);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        if (perBlock) perBlock (pos);
        juce::MidiBuffer midi;
        for (auto& e : events) if (e.first >= pos && e.first < pos + block) midi.addEvent (e.second, e.first - pos);
        const int n = juce::jmin (block, total - pos);
        buf.setSize (2, n, false, false, true);
        proc.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, buf, ch, 0, n);
        if (ph != nullptr) ph->ppq += n * ph->bpm / 60.0 / sr;
    }
    return out;
}

bool finite (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (ch, i))) return false;
    return true;
}

float rms (const juce::AudioBuffer<float>& b, int start, int len)
{
    double s = 0; int n = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = start; i < juce::jmin (b.getNumSamples(), start + len); ++i) { s += b.getSample (ch, i) * b.getSample (ch, i); ++n; }
    return n ? (float) std::sqrt (s / n) : 0.f;
}

// plus grand saut entre deux échantillons sur une zone
float maxStep (const juce::AudioBuffer<float>& b, int start, int len)
{
    float m = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = juce::jmax (1, start); i < juce::jmin (b.getNumSamples(), start + len); ++i)
            m = juce::jmax (m, std::abs (b.getSample (ch, i) - b.getSample (ch, i - 1)));
    return m;
}

double pitchHz (const juce::AudioBuffer<float>& b, int start, int len, double sr)
{
    std::vector<double> x ((size_t) len);
    for (int i = 0; i < len; ++i) x[(size_t) i] = b.getSample (0, start + i);
    int bestLag = 0; double best = -1e9;
    for (int lag = (int) (sr / 1000); lag < (int) (sr / 40); ++lag)
    {
        double s = 0;
        for (int i = 0; i + lag < len; ++i) s += x[(size_t) i] * x[(size_t) (i + lag)];
        if (s > best) { best = s; bestLag = lag; }
    }
    return bestLag ? sr / bestLag : 0;
}

void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return;
    auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24);
    if (auto w = wav.createWriterFor (os, opts)) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory().getChildFile ("render");
    juce::File reportFile = argc > 2 ? juce::File (argv[2]) : outDir.getChildFile ("rapport-tests.md");
    outDir.createDirectory();
    const double sr = 44100.0; const int block = 256;

    // ------------------------------------------------------------------ presets
    report.add ("## Presets d'usine");
    {
        TortueGenialProcessor proc;
        proc.setRateAndBufferSizeDetails (sr, block);
        proc.prepareToPlay (sr, block);
        int bad = 0; double cpu = 0, audio = 0;
        juce::StringArray cats;
        for (int pi = 0; pi < (int) proc.presets.all().size(); ++pi)
        {
            proc.loadPreset (pi);
            const auto& pr = proc.presets.all()[(size_t) pi];
            cats.addIfNotAlreadyThere (pr.category);
            const bool kit = pr.category == "Drums";
            const bool held = pr.category == "Strings" || pr.category == "Brass" || pr.category == "Winds" || pr.category == "Pads";
            std::vector<std::pair<int, juce::MidiMessage>> ev;
            const int notes[4] = { kit ? 36 : 48, kit ? 37 : 51, kit ? 38 : 55, kit ? 39 : 53 };
            for (int k = 0; k < 4; ++k)
            {
                int on = (int) (k * sr * 0.6), off = on + (int) (sr * 0.5);
                if (held) { if (k > 0) continue; off = (int) (sr * 3.8); }
                ev.push_back ({ on, juce::MidiMessage::noteOn (1, notes[k], (juce::uint8) 100) });
                ev.push_back ({ off, juce::MidiMessage::noteOff (1, notes[k]) });
            }
            auto t0 = juce::Time::getHighResolutionTicks();
            auto out = render (proc, sr, block, 4.0, ev);
            cpu += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
            audio += 4.0;
            const float peak = out.getMagnitude (0, out.getNumSamples());
            const bool ok = finite (out) && peak > 0.01f && peak <= 1.0f;
            if (! ok) { ++bad; report.add (juce::String (juce::CharPointer_UTF8 ("  - problème : ")) + pr.name + juce::String (juce::CharPointer_UTF8 (" (crête ")) + juce::String (peak, 3) + ")"); }
            if (argc > 1 && pi % 8 == 0) writeWav (outDir.getChildFile (juce::File::createLegalFileName (pr.name) + ".wav"), out, sr);
        }
        check (bad == 0, juce::String (proc.presets.all().size()) + juce::String (juce::CharPointer_UTF8 (" presets joués : son présent, sans NaN ni dépassement (")) + juce::String (bad) + juce::String (juce::CharPointer_UTF8 (" problème)")));
        check (cats.contains ("Leads") && cats.contains ("Pads"), juce::String (juce::CharPointer_UTF8 ("Catégories Leads et Pads présentes (")) + cats.joinIntoString (", ") + ")");
        check (cpu / audio < 0.05, "CPU moyen : " + juce::String (100.0 * cpu / audio, 2) + juce::String (juce::CharPointer_UTF8 (" % d'un cœur (4 voix)")));
    }

    // ------------------------------------------------------------------ basses : écoute une octave plus bas
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## Session — modulations")));
    {
        TortueGenialProcessor proc;
        TestPlayHead ph; ph.bpm = 120;
        proc.setPlayHead (&ph);
        proc.setRateAndBufferSizeDetails (sr, block);
        proc.prepareToPlay (sr, block);
        proc.loadPreset (juce::jmax (0, proc.presets.indexOf ("Pads - Lagoon Warm Pad")));
        setParam (proc, "reverb.on", 0.f);
        static const char* names[8] { "Original", "Phaser", "Doubler", "Stutter", "Chop 1/4", "Chop 1/8", "Pitch Down", "Auto Pan" };
        const auto hold = [] (double secs) { return std::vector<std::pair<int, juce::MidiMessage>> {
            { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) }, { 0, juce::MidiMessage::noteOn (1, 55, (juce::uint8) 100) },
            { (int) (44100 * (secs - 0.1)), juce::MidiMessage::noteOff (1, 48) }, { (int) (44100 * (secs - 0.1)), juce::MidiMessage::noteOff (1, 55) } }; };

        // référence : Original
        setParam (proc, "sess.effect", 0.f);
        ph.ppq = 0;
        auto ref = render (proc, sr, block, 3.0, hold (3.0), {}, &ph);
        const float refRms = rms (ref, (int) (sr * 1.2), (int) (sr * 1.3));
        for (int fx = 1; fx < 8; ++fx)
        {
            proc.prepareToPlay (sr, block);
            setParam (proc, "sess.effect", 0.f);
            ph.ppq = 0;
            // l'effet est enclenché après 1 s, quand le pad sonne déjà (comme un geste de performance)
            auto out = render (proc, sr, block, 3.0, hold (3.0), [&] (int pos) { if (pos == 44032) setParam (proc, "sess.effect", (float) fx); }, &ph);
            const float r = rms (out, (int) (sr * 1.2), (int) (sr * 1.3));
            const float db = juce::Decibels::gainToDecibels (r / juce::jmax (1e-6f, refRms));
            const bool ok = finite (out) && out.getMagnitude (0, out.getNumSamples()) <= 1.0f && db > -14.f && db < 3.f;
            check (ok, juce::String (fx + 1) + " " + names[fx] + " : niveau " + juce::String (db, 1) + juce::String (juce::CharPointer_UTF8 (" dB par rapport à Original, sans NaN ni saturation")));
            writeWav (outDir.getChildFile ("session-" + juce::String (fx + 1) + "-" + juce::File::createLegalFileName (names[fx]) + ".wav"), out, sr);
        }

        // calage tempo : Chop 1/4 à 90 BPM -> coupure sur la 2e moitié de chaque noire
        {
            proc.prepareToPlay (sr, block);
            ph.bpm = 90; ph.ppq = 0;
            setParam (proc, "sess.effect", 4.f);
            auto out = render (proc, sr, block, 4.0, hold (4.0), {}, &ph);
            const double beat = 60.0 / 90.0 * sr;
            double on = 0, off = 0;
            for (int b = 1; b < 5; ++b)
            {
                on += rms (out, (int) (beat * (b + 0.1)), (int) (beat * 0.3));
                off += rms (out, (int) (beat * (b + 0.6)), (int) (beat * 0.3));
            }
            check (off < on * 0.1, juce::String (juce::CharPointer_UTF8 ("Chop 1/4 calé sur le tempo de l'hôte (90 BPM) : moitié ouverte ")) + juce::String (on / 4, 3) + juce::String (juce::CharPointer_UTF8 (", moitié coupée ")) + juce::String (off / 4, 4));
            ph.bpm = 120;
        }

        // pas de clic aux changements d'effet : on passe par les 8 effets toutes les 0,5 s
        {
            proc.prepareToPlay (sr, block);
            ph.ppq = 0;
            setParam (proc, "sess.effect", 0.f);
            const int switchEvery = (int) (sr * 0.5);
            std::vector<int> switches;
            const int order[] { 1, 2, 3, 0, 7, 6, 0, 2, 1, 7, 0 };
            auto out = render (proc, sr, block, 6.0, hold (6.0), [&] (int pos)
            {
                const int k = pos / switchEvery;
                if (k >= 1 && k <= 11 && pos % switchEvery < block && (pos - block) / switchEvery < k)
                {
                    setParam (proc, "sess.effect", (float) order[k - 1]);
                    switches.push_back (pos);
                }
            }, &ph);
            float worst = 0;
            for (auto s : switches)
            {
                const float around = maxStep (out, s - 64, (int) (sr * 0.04));
                const float before = juce::jmax (1e-4f, maxStep (out, s - (int) (sr * 0.15), (int) (sr * 0.1)));
                worst = juce::jmax (worst, around / before);
            }
            check (worst < 2.5f, "Changements d'effet sans clic : " + juce::String ((int) switches.size()) + " changements, saut maximal " + juce::String (worst, 2) + juce::String (juce::CharPointer_UTF8 (" × le niveau normal (seuil 2,5)")));
            writeWav (outDir.getChildFile ("session-changements.wav"), out, sr);
        }

        // MIDI : notes 0-7 (Maintenir puis Verrouiller), et ces notes ne jouent pas de son
        {
            proc.prepareToPlay (sr, block);
            setParam (proc, "sess.effect", 0.f);
            setParam (proc, "sess.behavior", 0.f);
            int during = -1, after = -1;
            render (proc, sr, block, 1.0, { { 1000, juce::MidiMessage::noteOn (1, 2, (juce::uint8) 100) }, { 20000, juce::MidiMessage::noteOff (1, 2) } },
                    [&] (int pos) { if (pos == 10240) during = proc.sessionActive(); if (pos == 30720) after = proc.sessionActive(); }, &ph);
            check (during == 2 && after == 0, "MIDI Maintenir : note 2 -> Doubler pendant l'appui (" + juce::String (during) + juce::String (juce::CharPointer_UTF8 ("), Original après (")) + juce::String (after) + ")");
            auto silent = render (proc, sr, block, 0.5, { { 100, juce::MidiMessage::noteOn (1, 5, (juce::uint8) 100) }, { 15000, juce::MidiMessage::noteOff (1, 5) } }, {}, &ph);
            check (silent.getMagnitude (0, silent.getNumSamples()) < 1e-4f, juce::String (juce::CharPointer_UTF8 ("Les notes MIDI de Session ne déclenchent pas de son")));
            setParam (proc, "sess.behavior", 1.f);
            render (proc, sr, block, 0.3, { { 100, juce::MidiMessage::noteOn (1, 6, (juce::uint8) 100) }, { 2000, juce::MidiMessage::noteOff (1, 6) } }, {}, &ph);
            proc.flushPendingUpdates();   // ce que fait le minuteur du plugin
            render (proc, sr, block, 0.1, {}, {}, &ph);
            check (proc.sessionActive() == 6 && (int) getParam (proc, "sess.effect") == 6, juce::String (juce::CharPointer_UTF8 ("MIDI Verrouiller : note 6 -> Pitch Down reste actif après relâchement")));
            proc.sessionPress (0);
            render (proc, sr, block, 0.1, {}, {}, &ph);
            check (proc.sessionActive() == 0, juce::String (juce::CharPointer_UTF8 ("Touche 1 : retour immédiat au signal original")));
            // interface : Maintenir
            setParam (proc, "sess.behavior", 0.f);
            proc.sessionPress (7); render (proc, sr, block, 0.05, {}, {}, &ph);
            const int a = proc.sessionActive();
            proc.sessionRelease (7); render (proc, sr, block, 0.05, {}, {}, &ph);
            check (a == 7 && proc.sessionActive() == 0, "Souris / clavier en mode Maintenir : Auto Pan pendant l'appui puis Original");
        }
        proc.setPlayHead (nullptr);
    }

    // ------------------------------------------------------------------ fréquence d'échantillonnage
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## Fréquences d'échantillonnage")));
    {
        TortueGenialProcessor proc;
        proc.loadPreset (juce::jmax (0, proc.presets.indexOf ("808 - Kame Clean")));
        for (double rate : { 44100.0, 96000.0, 48000.0, 22050.0 })
        {
            proc.setRateAndBufferSizeDetails (rate, 512);
            proc.prepareToPlay (rate, 512);
            setParam (proc, "sess.effect", 3.f);
            auto out = render (proc, rate, 512, 1.0, { { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) } });
            setParam (proc, "sess.effect", 0.f);
            auto clean = render (proc, rate, 512, 1.0, { { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) } });
            const double f0 = pitchHz (clean, (int) (rate * 0.15), (int) (rate * 0.1), rate);
            check (finite (out) && clean.getMagnitude (0, clean.getNumSamples()) > 0.01f && std::abs (f0 - 130.8) < 4.0,
                   juce::String (juce::CharPointer_UTF8 ("Lecture à ")) + juce::String ((int) rate) + juce::String (juce::CharPointer_UTF8 (" Hz : son présent, hauteur ")) + juce::String (f0, 1) + " Hz (do3 attendu 130,8 Hz), Session OK");
        }
    }

    // ------------------------------------------------------------------ état du projet
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## Sauvegarde et réouverture")));
    {
        TortueGenialProcessor a;
        a.loadPreset (juce::jmax (0, a.presets.indexOf ("Leads - Saw Kame Classic")));
        setParam (a, "sess.effect", 5.f); setParam (a, "sess.behavior", 1.f); setParam (a, "sess.chop.depth", 0.6f);
        setParam (a, "filter", 3000.f);
        a.setProjectUi ("theme", "brun"); a.setProjectUi ("zoom", 125); a.setProjectUi ("category", "Leads");
        a.setProjectUi ("sessionMidiBase", 24);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        TortueGenialProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        auto ui = b.getProjectUi();
        const bool ok = b.presets.all()[(size_t) b.getCurrentProgram()].name.isNotEmpty()
                     && b.presets.all()[(size_t) b.currentPreset.load()].name == "Leads - Saw Kame Classic"
                     && (int) getParam (b, "sess.effect") == 5 && (int) getParam (b, "sess.behavior") == 1
                     && std::abs (getParam (b, "sess.chop.depth") - 0.6f) < 0.01f && std::abs (getParam (b, "filter") - 3000.f) < 5.f
                     && ui["theme"].toString() == "brun" && (int) ui["zoom"] == 125 && ui["category"].toString() == "Leads" && (int) ui["sessionMidiBase"] == 24;
        check (ok, juce::String (juce::CharPointer_UTF8 ("Projet sauvegardé puis rouvert : preset, effet Session, Verrouiller, réglages, apparence, taille, catégorie et notes MIDI retrouvés")));

        // ancien projet (sans aucune donnée Session) : Original
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        for (auto* child = xml->getFirstChildElement(); child != nullptr;)
        {
            auto* next = child->getNextElement();
            if (child->getStringAttribute ("id").startsWith ("sess.") || child->hasTagName ("UI")) xml->removeChildElement (child, true);
            child = next;
        }
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        TortueGenialProcessor c;
        setParam (c, "sess.effect", 3.f);
        c.setStateInformation (old.getData(), (int) old.getSize());
        check ((int) getParam (c, "sess.effect") == 0 && std::abs (getParam (c, "filter") - 3000.f) < 5.f,
               juce::String (juce::CharPointer_UTF8 ("Ancien projet sans Session : effet Original, autres réglages conservés")));
    }

    // ------------------------------------------------------------------ banques
    report.add ("\n## Banques");
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tg-bank-test");
        tmp.deleteRecursively(); tmp.createDirectory();
        // une petite banque : deux sons générés, un manifeste avec les catégories lead et pad, un ancien manifeste
        juce::AudioBuffer<float> tone (1, 44100);
        for (int i = 0; i < 44100; ++i) tone.setSample (0, i, 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 44100.0));
        juce::WavAudioFormat wav;
        for (auto nm : { "LeadTone_A3.wav", "PadTone_C4.wav" })
        {
            std::unique_ptr<juce::OutputStream> os (tmp.getChildFile (nm).createOutputStream().release());
            auto opts = juce::AudioFormatWriterOptions{}.withSampleRate (44100).withNumChannels (1).withBitsPerSample (24);
            if (auto w = wav.createWriterFor (os, opts)) w->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
        }
        tmp.getChildFile ("bank.json").replaceWithText (R"({"name":"Banque Test","sounds":[
            {"file":"LeadTone_A3.wav","name":"Lead Test","category":"lead"},
            {"file":"PadTone_C4.wav","name":"Pad Test","category":"pad"}]})");
        auto oldBank = tmp.getChildFile ("ancienne"); oldBank.createDirectory();
        tmp.getChildFile ("LeadTone_A3.wav").copyFileTo (oldBank.getChildFile ("Mystere_C3.wav"));
        oldBank.getChildFile ("bank.json").replaceWithText (R"({"name":"Ancienne Banque","category":"choeurs"})");

        TortueGenialProcessor proc;
        const auto before = proc.presets.all().size();
        proc.presets.importBank (tmp);
        proc.presets.importBank (oldBank);
        int lead = proc.presets.indexOf ("Banque Test - Lead Test"), pad = proc.presets.indexOf ("Banque Test - Pad Test");
        int myst = proc.presets.indexOf ("Ancienne Banque - Mystere_C3");
        check (lead >= 0 && pad >= 0 && proc.presets.all()[(size_t) lead].category == "Leads" && proc.presets.all()[(size_t) pad].category == "Pads",
               juce::String (juce::CharPointer_UTF8 ("Import d'une banque avec manifeste : catégories lead -> Leads, pad -> Pads")));
        check (myst >= 0 && proc.presets.all()[(size_t) myst].category == "Divers" && proc.presets.all()[(size_t) myst].rootNote == 48,
               juce::String (juce::CharPointer_UTF8 ("Ancienne banque (catégorie inconnue) toujours lisible, classée Divers, note C3 lue dans le nom")));
        proc.prepareToPlay (sr, block);
        proc.loadPreset (lead);
        auto out = render (proc, sr, block, 0.5, { { 0, juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100) } });
        const double f0 = pitchHz (out, (int) (sr * 0.1), (int) (sr * 0.1), sr);
        check (out.getMagnitude (0, out.getNumSamples()) > 0.01f && std::abs (f0 - 220.0) < 5.0, juce::String (juce::CharPointer_UTF8 ("Son d'une banque importée joué à la bonne hauteur (")) + juce::String (f0, 1) + " Hz)");
        proc.presets.removeBank (tmp);
        proc.presets.removeBank (oldBank);
        check (proc.presets.all().size() == before && tmp.getChildFile ("LeadTone_A3.wav").existsAsFile(),
               juce::String (juce::CharPointer_UTF8 ("Retrait logique : banques retirées de la liste, fichiers toujours sur le disque")));
        tmp.deleteRecursively();
    }

    // ------------------------------------------------------------------ V2 : bibliothèque étendue
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## Bibliothèque V2 (nouveaux timbres)")));
    {
        TortueGenialProcessor proc;
        proc.setRateAndBufferSizeDetails (sr, block);
        proc.prepareToPlay (sr, block);
        const char* v2[] { "Leads - Soft Lead", "Leads - Hard Lead", "Pads - Soft Pad", "Pads - Hard Pad", "Pads - Atmospheric Pad",
            "Chords - Harpe Concert", "Chords - Banjo Bluegrass", "Chords - Clavecin Baroque", "Chords - Ukulélé Soprano", "Chords - Ukulélé Ténor",
            "Winds - Flûte à bec", "Winds - Flûte traversière", "Winds - Flûte de Pan", "Winds - Basson", "Winds - Clarinette",
            "Winds - Saxophone Alto", "Winds - Saxophone Ténor", "Winds - Saxophone Baryton", "Winds - Accordéon Musette", "Winds - Harmonica Blues",
            "Brass - Trompette ouverte", "Brass - Trompette sourdine", "Brass - Trombone", "Brass - Tuba", "Brass - Cor", "Brass - Bugle",
            "Brass - Cornet", "Brass - Euphonium", "Organ - Hammond Rock", "Organ - Hammond Gospel", "Organ - Hammond Jazz Perc",
            "Organ - Orgue à tuyaux Plein-jeu", "Organ - Orgue à tuyaux Bourdons", "Organ - Orgue transistor Sixties",
            "Organ - Orgue transistor Vibrato", "Mallets - Xylophone Concert", "Mallets - Vibraphone Classique" };
        int okCount = 0, total = 0;
        juce::StringArray bad;
        for (auto* nm : v2)
        {
            ++total;
            const int idx = proc.presets.indexOf (juce::String (juce::CharPointer_UTF8 (nm)));
            if (idx < 0) { bad.add (juce::String (juce::CharPointer_UTF8 (nm)) + " (absent)"); continue; }
            proc.prepareToPlay (sr, block);
            proc.loadPreset (idx);
            setParam (proc, "reverb.on", 0.f); setParam (proc, "delay.on", 0.f); setParam (proc, "chorus.on", 0.f);
            setParam (proc, "rotary.on", 0.f); setParam (proc, "lfo.depth", 0.f);
            const int note = 60;
            auto out = render (proc, sr, block, 1.6, { { 0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) }, { (int) (sr * 1.4), juce::MidiMessage::noteOff (1, note) } });
            const double expect = 440.0 * std::pow (2.0, (note + getParam (proc, "pitch") - 69) / 12.0);
            const int at = (int) (sr * (proc.presets.all()[(size_t) idx].category == "Mallets" ? 0.03 : 0.6));
            const double f0 = pitchHz (out, at, (int) (sr * 0.08), sr);
            const double cents = f0 > 0 ? 1200.0 * std::log2 (f0 / expect) : 9999;
            // tolérance : juste à 35 cents près (une erreur d'octave de l'estimateur est acceptée si le son est harmonique)
            const double oct = std::round (cents / 1200.0);
            const bool pitchOk = std::abs (cents - 1200.0 * oct) < 35.0 && std::abs (oct) <= 1;
            const bool sound = finite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.02f && out.getMagnitude (0, out.getNumSamples()) <= 1.f;
            if (pitchOk && sound) ++okCount;
            else bad.add (juce::String (juce::CharPointer_UTF8 (nm)) + " (" + juce::String (f0, 1) + " Hz, attendu " + juce::String (expect, 1) + ")");
            writeWav (outDir.getChildFile ("v2-" + juce::File::createLegalFileName (juce::String (juce::CharPointer_UTF8 (nm))) + ".wav"), out, sr);
        }
        check (okCount == total, juce::String (okCount) + "/" + juce::String (total) + juce::String (juce::CharPointer_UTF8 (" nouveaux presets jouables et justes (hauteur à ±35 cents)"))
                                + (bad.isEmpty() ? juce::String() : " — " + bad.joinIntoString (", ")));

        // Rhombus : son présent, non tonal
        {
            proc.prepareToPlay (sr, block);
            proc.loadPreset (proc.presets.indexOf ("Winds - Rhombus"));
            auto out = render (proc, sr, block, 3.0, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) } });
            check (finite (out) && rms (out, (int) (sr * 1.5), (int) sr) > 0.01f, juce::String (juce::CharPointer_UTF8 ("Rhombus : souffle tournoyant présent et tenu")));
        }
        // Xylophone court / vibraphone long
        {
            auto decayRatio = [&] (const char* nm)
            {
                proc.prepareToPlay (sr, block);
                proc.loadPreset (proc.presets.indexOf (juce::String (juce::CharPointer_UTF8 (nm))));
                setParam (proc, "reverb.on", 0.f);
                auto out = render (proc, sr, block, 2.0, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) } });
                return rms (out, (int) (sr * 0.6), (int) (sr * 0.1)) / juce::jmax (1e-6f, rms (out, 0, (int) (sr * 0.05)));
            };
            const float xy = decayRatio ("Mallets - Xylophone Concert"), vb = decayRatio ("Mallets - Vibraphone Classique");
            check (xy < 0.05f && vb > 0.3f, juce::String (juce::CharPointer_UTF8 ("Xylophone : décroissance courte (niveau à 0,6 s : ")) + juce::String (xy * 100, 1)
                   + juce::String (juce::CharPointer_UTF8 (" %) ; vibraphone : résonance longue (")) + juce::String (juce::roundToInt (vb * 100)) + " %)");
        }
        // Cabine rotative : le Hammond Rock bouge dans l'espace stéréo
        {
            proc.prepareToPlay (sr, block);
            proc.loadPreset (proc.presets.indexOf ("Organ - Hammond Rock"));
            auto out = render (proc, sr, block, 2.0, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) } });
            double diff = 0, sum = 0;
            for (int i = (int) sr; i < (int) (sr * 2); ++i) { diff += std::abs (out.getSample (0, i) - out.getSample (1, i)); sum += std::abs (out.getSample (0, i)); }
            check (sum > 0 && diff / sum > 0.1, juce::String (juce::CharPointer_UTF8 ("Cabine rotative du Hammond : mouvement stéréo mesuré (écart G/D ")) + juce::String (juce::roundToInt (100.0 * diff / sum)) + " %)");
        }
        // Strum : les notes d'un accord de banjo arrivent l'une après l'autre
        {
            proc.prepareToPlay (sr, block);
            proc.loadPreset (proc.presets.indexOf ("Chords - Banjo Strum"));
            setParam (proc, "reverb.on", 0.f);
            const float strum = getParam (proc, "strum");
            const std::vector<std::pair<int, juce::MidiMessage>> chord { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) },
                { 0, juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100) }, { 0, juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100) } };
            auto strummed = render (proc, sr, block, 0.3, chord);
            proc.prepareToPlay (sr, block);
            setParam (proc, "strum", 0.f);
            auto together = render (proc, sr, block, 0.3, chord);
            const int win = (int) (strum * 0.001 * sr * 0.9);
            const float early = rms (strummed, 0, win) / juce::jmax (1e-6f, rms (together, 0, win));
            const float late = rms (strummed, (int) (sr * 0.12), (int) (sr * 0.05)) / juce::jmax (1e-6f, rms (together, (int) (sr * 0.12), (int) (sr * 0.05)));
            check (early < 0.75f && late > 0.6f, "Strum " + juce::String ((int) strum) + juce::String (juce::CharPointer_UTF8 (" ms : au début une seule corde sonne (")) + juce::String (juce::roundToInt (early * 100))
                   + juce::String (juce::CharPointer_UTF8 (" % du niveau de l'accord plaqué), puis l'accord complet (")) + juce::String (juce::roundToInt (late * 100)) + " %)");
        }
    }

    // ------------------------------------------------------------------ parcours dans le plugin
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## Parcours : famille, preset, jeu MIDI, changement, sauvegarde, rappel")));
    {
        TortueGenialProcessor a;
        a.setRateAndBufferSizeDetails (sr, block); a.prepareToPlay (sr, block);
        juce::StringArray fams;
        for (auto& p : a.presets.all()) fams.addIfNotAlreadyThere (p.category);
        // ouvrir la famille Organ, choisir le 1er preset, jouer, changer pour un preset Chords, jouer
        int org = -1, chd = -1;
        for (int i = 0; i < (int) a.presets.all().size(); ++i)
        {
            if (org < 0 && a.presets.all()[(size_t) i].category == "Organ") org = i;
            if (chd < 0 && a.presets.all()[(size_t) i].category == "Chords") chd = i;
        }
        a.loadPreset (org);
        auto o1 = render (a, sr, block, 0.5, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) }, { 15000, juce::MidiMessage::noteOff (1, 60) } });
        a.loadPreset (chd);
        auto o2 = render (a, sr, block, 0.5, { { 0, juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100) } });
        check (fams.contains ("Organ") && fams.contains ("Chords") && o1.getMagnitude (0, o1.getNumSamples()) > 0.02f && o2.getMagnitude (0, o2.getNumSamples()) > 0.02f,
               juce::String (juce::CharPointer_UTF8 ("Famille Organ puis Chords : preset choisi, joué au MIDI, changement de son OK (")) + juce::String (fams.size()) + " familles)");
        juce::MemoryBlock mb; a.getStateInformation (mb);
        TortueGenialProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (b.presets.all()[(size_t) b.currentPreset.load()].name == a.presets.all()[(size_t) chd].name,
               juce::String (juce::CharPointer_UTF8 ("Projet rouvert : même preset (")) + a.presets.all()[(size_t) chd].name + ")");
        // rappel d'un ancien preset (nom de la v0.1)
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        xml->setAttribute ("preset", "Suitcase - Roshi Warm Rhodes");
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        TortueGenialProcessor c; c.setStateInformation (old.getData(), (int) old.getSize());
        c.setRateAndBufferSizeDetails (sr, block); c.prepareToPlay (sr, block);
        auto o3 = render (c, sr, block, 0.5, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) } });
        check (c.presets.all()[(size_t) c.currentPreset.load()].name == "Suitcase - Roshi Warm Rhodes" && o3.getMagnitude (0, o3.getNumSamples()) > 0.02f,
               juce::String (juce::CharPointer_UTF8 ("Ancien preset de la v0.1 rappelé et joué (Suitcase - Roshi Warm Rhodes)")));
    }

    // ---------- v0.5.0 : bibliothèque d'échantillons (one-shots + soundfonts en Ogg), niveau −2 dB, RAM ----------
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## v0.5.0 — échantillons, niveau de sortie, mémoire")));
    {
        TortueGenialProcessor proc;
        proc.setRateAndBufferSizeDetails (sr, block);
        proc.prepareToPlay (sr, block);
        int samplePresets = 0, loaded = 0, base = 0, inTune = 0;
        size_t maxBytes = 0, sumBytes = 0; juce::String biggest;
        juce::StringArray missing, offPitch;
        const auto& all = proc.presets.all();
        for (size_t i = 0; i < all.size(); ++i)
        {
            const auto& pr = all[i];
            const bool multi = pr.source == "multi";
            if (! multi && ! pr.source.startsWith ("file:")) continue;
            ++samplePresets;
            auto inst = proc.presets.buildInstrument (pr);
            size_t bytes = 0;
            bool ok = false;
            if (multi)
            {
                const int expected = pr.zones.getArray() != nullptr ? pr.zones.getArray()->size() : 0;
                ok = expected > 0 && (int) inst->zones.size() == expected;
                for (auto& z : inst->zones) bytes += (size_t) z.sound->audio.getNumChannels() * (size_t) z.sound->audio.getNumSamples() * sizeof (float);
            }
            else
            {
                ok = inst->main != nullptr && pr.source.contains (inst->main->name);
                if (inst->main != nullptr) bytes = (size_t) inst->main->audio.getNumChannels() * (size_t) inst->main->audio.getNumSamples() * sizeof (float);
            }
            if (ok) ++loaded; else missing.add (pr.name);
            sumBytes += bytes;
            if (bytes > maxBytes) { maxBytes = bytes; biggest = pr.name; }

            // justesse : presets de base seulement (les variantes utilisent les mêmes fichiers)
            if (pr.tags.joinIntoString (",").contains (juce::CharPointer_UTF8 ("synthé à base"))) continue;
            ++base;
            proc.loadPreset ((int) i);
            setParam (proc, "reverb.on", 0.f); setParam (proc, "delay.on", 0.f); setParam (proc, "chorus.on", 0.f); setParam (proc, "lfo.depth", 0.f);
            const int note = (pr.category == "Bass" || pr.category == "808" || pr.category == "Sub") ? 48 : 60;
            auto out = render (proc, sr, block, 0.9, { { 0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) }, { (int) (sr * 0.8), juce::MidiMessage::noteOff (1, note) } });
            const double expect = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const double f0 = pitchHz (out, (int) (sr * 0.12), (int) (sr * 0.1), sr);
            const double cents = f0 > 0 ? 1200.0 * std::log2 (f0 / expect) : 9999;
            const double oct = std::round (cents / 1200.0);
            if (finite (out) && std::abs (cents - 1200.0 * oct) < 35.0 && std::abs (oct) <= 2) ++inTune;
            else offPitch.add (pr.name + " (" + (f0 > 0 ? juce::String (juce::roundToInt (cents)) + " c" : juce::String ("?")) + ")");
        }
        check (samplePresets >= 300 && loaded == samplePresets, juce::String (loaded) + "/" + juce::String (samplePresets)
               + juce::String (juce::CharPointer_UTF8 (" presets à base d'échantillons chargés (tous les fichiers Ogg trouvés)"))
               + (missing.isEmpty() ? juce::String() : " — manquants : " + missing.joinIntoString (", ")));
        // percussions, guimbardes, sons de cloche… n'ont pas toujours une hauteur mesurable : 85 % minimum
        check (inTune >= base * 85 / 100, juce::String (inTune) + "/" + juce::String (base)
               + juce::String (juce::CharPointer_UTF8 (" instruments échantillonnés justes à ±35 cents (note jouée = note entendue)"))
               + (offPitch.isEmpty() ? juce::String() : juce::String (juce::CharPointer_UTF8 (" — hauteur non mesurable ou hors tolérance : ")) + offPitch.joinIntoString (", ")));
        report.add (juce::String (juce::CharPointer_UTF8 ("- Mémoire vive : instrument le plus lourd « ")) + biggest + juce::String (juce::CharPointer_UTF8 (" » = "))
                    + juce::String ((double) maxBytes / 1048576.0, 1) + juce::String (juce::CharPointer_UTF8 (" Mo ; moyenne ")) + juce::String ((double) sumBytes / juce::jmax (1, samplePresets) / 1048576.0, 1)
                    + juce::String (juce::CharPointer_UTF8 (" Mo. Seul le preset chargé est en mémoire.")));

        // niveau de sortie (−2 dB) : crête et RMS d'un panel, puis Volume +6 dB toujours possible
        const char* panel[] { "Suitcase - Roshi Warm Rhodes", "Piano - Felt Kame Night", "Piano - Grand Italien", "Brass - Section Studio",
                              "Leads - Soft Lead", "Pads - Soft Pad", "Organ - Hammond Rock", "Mallets - Marimba Multi" };
        float worstPeak = 0.f; juce::StringArray lv;
        for (auto* nm : panel)
        {
            const int idx = proc.presets.indexOf (juce::String (juce::CharPointer_UTF8 (nm)));
            if (idx < 0) continue;
            proc.loadPreset (idx);
            std::vector<std::pair<int, juce::MidiMessage>> ev;
            for (int n : { 48, 55, 60, 64 }) ev.push_back ({ 0, juce::MidiMessage::noteOn (1, n, (juce::uint8) 110) });
            for (int n : { 48, 55, 60, 64 }) ev.push_back ({ (int) (sr * 1.5), juce::MidiMessage::noteOff (1, n) });
            auto out = render (proc, sr, block, 2.0, ev);
            const float pk = out.getMagnitude (0, out.getNumSamples());
            worstPeak = juce::jmax (worstPeak, pk);
            lv.add (juce::String (juce::CharPointer_UTF8 (nm)) + " : crête " + juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dBFS, RMS "
                    + juce::String (juce::Decibels::gainToDecibels (rms (out, 0, (int) (sr * 1.5))), 1) + " dBFS");
        }
        std::printf ("%s\n", lv.joinIntoString (" | ").toRawUTF8());
        report.add (juce::String (juce::CharPointer_UTF8 ("- Niveaux (accord de 4 notes, vélocité 110, master −2 dB) :\n  - ")) + lv.joinIntoString ("\n  - "));
        const int idx = proc.presets.indexOf ("Suitcase - Roshi Warm Rhodes");
        proc.loadPreset (idx);
        auto a = render (proc, sr, block, 1.0, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80) } });
        proc.loadPreset (idx);
        setParam (proc, "volume", 6.f);
        auto b = render (proc, sr, block, 1.0, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 80) } });
        const float gainDb = juce::Decibels::gainToDecibels (rms (b, (int) (sr * 0.2), (int) (sr * 0.5)) / juce::jmax (1e-9f, rms (a, (int) (sr * 0.2), (int) (sr * 0.5))));
        check (worstPeak <= 1.f && gainDb > 5.f, juce::String (juce::CharPointer_UTF8 ("Sortie baissée de 2 dB (crête max du panel ")) + juce::String (juce::Decibels::gainToDecibels (worstPeak), 1)
               + juce::String (juce::CharPointer_UTF8 (" dBFS) et le compositeur peut remonter : Volume +6 dB = ")) + juce::String (gainDb, 1) + " dB de plus");
    }

    // ---------- v0.6.0 : molette Reverb, apprentissage MIDI des pads de Session ----------
    report.add (juce::String (juce::CharPointer_UTF8 ("\n## v0.6.0 — molette Reverb, touches MIDI de Session")));
    {
        TortueGenialProcessor proc;
        proc.setRateAndBufferSizeDetails (sr, block);
        proc.prepareToPlay (sr, block);
        auto tail = [&] (float boost)
        {
            proc.loadPreset (proc.presets.indexOf ("Suitcase - Roshi Warm Rhodes"));
            setParam (proc, "macro.reverb", boost);
            auto out = render (proc, sr, block, 3.0, { { 0, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100) }, { (int) (sr * 0.25), juce::MidiMessage::noteOff (1, 60) } });
            return std::make_pair (rms (out, (int) (sr * 1.6), (int) (sr * 1.2)), finite (out));
        };
        const auto a = tail (0.f), b = tail (1.f);
        check (b.second && b.first > a.first * 2.f, juce::String (juce::CharPointer_UTF8 ("Molette Reverb à fond : queue de réverbe ")) + juce::String (juce::Decibels::gainToDecibels (b.first / juce::jmax (1e-9f, a.first)), 1)
               + juce::String (juce::CharPointer_UTF8 (" dB plus forte qu'à zéro, sans NaN")));

        proc.loadPreset (proc.presets.indexOf ("Suitcase - Roshi Warm Rhodes"));
        proc.sessionMidiLearn = true;
        auto learnOut = render (proc, sr, block, 0.5, { { 0, juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100) } });
        const bool learned = proc.sessionMidiBase.load() == 48 && ! proc.sessionMidiLearn.load();
        const bool silent = proc.activeVoices() == 0;   // la note d'apprentissage ne déclenche aucune voix
        juce::ignoreUnused (learnOut);
        render (proc, sr, block, 0.3, { { 0, juce::MidiMessage::noteOn (1, 51, (juce::uint8) 100) } });   // touche 4 → pad 4 (Stutter)
        const int active = proc.sessionActive();
        render (proc, sr, block, 0.2, { { 0, juce::MidiMessage::noteOff (1, 51) } });
        check (learned && silent && active == 3, juce::String (juce::CharPointer_UTF8 ("Apprendre : la note jouée (48) devient la touche du pad 1, elle ne fait pas de son ; la 4e touche déclenche le pad 4 (actif = "))
               + juce::String (active + 1) + ")");
        proc.sessionMidiBase = 0;
    }

    report.insert (0, juce::String (juce::CharPointer_UTF8 ("# Rapport de tests automatiques — Tortue Génial " TG_VERSION_STRING "\n\nSystème : "))
                      + juce::SystemStats::getOperatingSystemName() + juce::String (juce::CharPointer_UTF8 (" · ")) + juce::Time::getCurrentTime().toString (true, true) + "\n");
    report.add (juce::String (juce::CharPointer_UTF8 ("\nRésultat : ")) + juce::String (failures == 0 ? "tous les tests passent" : juce::String (failures) + juce::String (juce::CharPointer_UTF8 (" échec(s)"))));
    reportFile.replaceWithText (report.joinIntoString ("\n") + "\n");
    std::printf ("\n%d echec(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
