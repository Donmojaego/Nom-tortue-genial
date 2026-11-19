// Test hors DAW : charge chaque preset, joue quelques notes, vérifie qu'il n'y a
// ni silence total, ni NaN, ni dépassement, et mesure le temps de calcul.
#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 44100.0; const int block = 256;
    TortueGenialProcessor proc;
    proc.setRateAndBufferSizeDetails (sr, block);
    proc.prepareToPlay (sr, block);
    juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory().getChildFile ("render");
    outDir.createDirectory();
    juce::WavAudioFormat wav;
    int failures = 0;
    double totalCpu = 0, totalAudio = 0;

    for (int pi = 0; pi < (int) proc.presets.all().size(); ++pi)
    {
        proc.loadPreset (pi);
        const auto name = proc.presets.all()[(size_t) pi].name;
        const auto cat = proc.presets.all()[(size_t) pi].category;
        const bool kit = cat == "Drums";
        const bool held = cat == "Strings" || cat == "Brass" || cat == "Winds";   // note tenue : teste la boucle de sustain
        const int total = (int) (sr * 4.0);
        juce::AudioBuffer<float> out (2, total), buf (2, block);
        out.clear();
        // motif : 4 notes (glide en legato pour 808/sub)
        const int notes[4] = { kit ? 36 : 48, kit ? 37 : 51, kit ? 38 : 55, kit ? 39 : 53 };
        auto t0 = juce::Time::getHighResolutionTicks();
        for (int pos = 0; pos < total; pos += block)
        {
            juce::MidiBuffer midi;
            for (int k = 0; k < 4; ++k)
            {
                int on = (int) (k * sr * 0.6), off = on + (int) (sr * 0.5);
                if (held) { if (k > 0) continue; off = (int) (sr * 3.8); }
                if (on >= pos && on < pos + block) midi.addEvent (juce::MidiMessage::noteOn (1, notes[k], (juce::uint8) 100), on - pos);
                if (off >= pos && off < pos + block) midi.addEvent (juce::MidiMessage::noteOff (1, notes[k]), off - pos);
            }
            const int n = juce::jmin (block, total - pos);
            buf.setSize (2, n, false, false, true);
            proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, buf, ch, 0, n);
        }
        const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        totalCpu += secs; totalAudio += 4.0;
        float peak = out.getMagnitude (0, total);
        bool nan = false;
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < total; ++i) if (! std::isfinite (out.getSample (ch, i))) nan = true;
        const bool ok = ! nan && peak > 0.01f && peak <= 1.0f;
        if (! ok) ++failures;
        std::printf ("%-36s peak=%.3f %s  cpu=%.1f%%\n", name.toRawUTF8(), peak, ok ? "OK" : "ECHEC", 100.0 * secs / 4.0);
        auto file = outDir.getChildFile (juce::File::createLegalFileName (name) + ".wav");
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream().release());
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
        {
            os.release();
            w->writeFromAudioSampleBuffer (out, 0, total);
        }
    }
    std::printf ("\nCPU moyen (1 coeur, 4 voix) : %.2f %% du temps réel — %d échec(s)\n", 100.0 * totalCpu / totalAudio, failures);
    return failures == 0 ? 0 : 1;
}
