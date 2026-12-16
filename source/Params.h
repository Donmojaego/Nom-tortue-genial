#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// =============================================================================
// Paramètres de Tortue Génial.
// Les identifiants sont FIGÉS : ils servent à l'automation, aux presets et à
// l'interface (ui/index.html). Ne jamais renommer un identifiant existant.
// =============================================================================
namespace tg::params
{
struct FloatDef { const char* id; const char* name; float min, max, def, skew; };
struct BoolDef  { const char* id; const char* name; bool def; };
struct ChoiceDef { const char* id; const char* name; std::vector<const char*> choices; int def; };

inline const std::vector<FloatDef>& floats()
{
    static const std::vector<FloatDef> f {
        { "volume", "Volume", -48.f, 6.f, 0.f, 1.f },
        { "pitch", "Pitch", -24.f, 24.f, 0.f, 1.f },
        { "pan", "Pan", -1.f, 1.f, 0.f, 1.f },
        { "filter", "Filter", 60.f, 20000.f, 20000.f, 0.25f },
        { "filter.hp", "Low cut", 20.f, 2000.f, 20.f, 0.3f },
        { "filter.res", "Resonance", 0.f, 1.f, 0.1f, 1.f },
        { "amp.attack", "Attack", 0.f, 2000.f, 4.f, 0.3f },
        { "amp.decay", "Decay", 5.f, 4000.f, 320.f, 0.35f },
        { "amp.sustain", "Sustain", 0.f, 1.f, 0.72f, 1.f },
        { "amp.release", "Release", 5.f, 5000.f, 380.f, 0.35f },
        { "lfo.rate", "LFO Rate", 0.05f, 20.f, 2.f, 0.4f },
        { "lfo.depth", "LFO Depth", 0.f, 1.f, 0.f, 1.f },
        { "lfo.phase", "LFO Phase", 0.f, 360.f, 0.f, 1.f },
        { "drive.gain", "Drive", 0.f, 1.f, 0.25f, 1.f },
        { "drive.tone", "Drive Tone", 0.f, 1.f, 0.6f, 1.f },
        { "drive.mix", "Drive Mix", 0.f, 1.f, 0.35f, 1.f },
        { "chorus.rate", "Chorus Rate", 0.05f, 5.f, 0.8f, 0.5f },
        { "chorus.depth", "Chorus Depth", 0.f, 1.f, 0.4f, 1.f },
        { "chorus.mix", "Chorus Mix", 0.f, 1.f, 0.3f, 1.f },
        { "flanger.rate", "Flanger Rate", 0.05f, 5.f, 0.25f, 0.5f },
        { "flanger.feedback", "Flanger Feedback", 0.f, 0.9f, 0.5f, 1.f },
        { "flanger.mix", "Flanger Mix", 0.f, 1.f, 0.3f, 1.f },
        { "stutter.depth", "Stutter Depth", 0.f, 1.f, 0.8f, 1.f },
        { "stutter.mix", "Stutter Mix", 0.f, 1.f, 0.5f, 1.f },
        { "delay.time", "Delay Time", 0.f, 1.f, 0.f, 1.f },
        { "delay.feedback", "Delay Feedback", 0.f, 0.9f, 0.35f, 1.f },
        { "delay.mix", "Delay Mix", 0.f, 1.f, 0.18f, 1.f },
        { "reverb.size", "Reverb Size", 0.f, 1.f, 0.45f, 1.f },
        { "reverb.decay", "Reverb Decay", 0.2f, 6.f, 1.6f, 1.f },
        { "reverb.mix", "Reverb Mix", 0.f, 1.f, 0.12f, 1.f },
        { "eq.low", "EQ Low", -12.f, 12.f, 0.f, 1.f },
        { "eq.mid", "EQ Mid", -12.f, 12.f, 0.f, 1.f },
        { "eq.high", "EQ High", -12.f, 12.f, 0.f, 1.f },
        { "width", "Width", 0.f, 2.f, 1.f, 1.f },
        { "fx.mix", "FX Mix", 0.f, 1.f, 1.f, 1.f },
        { "sample.start", "Sample Start", 0.f, 1.f, 0.f, 1.f },
        { "sample.end", "Sample End", 0.f, 1.f, 1.f, 1.f },
        { "sample.crossfade", "Crossfade", 0.f, 1.f, 0.5f, 1.f },
        { "transient.punch", "Punch", -12.f, 12.f, 0.f, 1.f },
        { "transient.attack", "Transient Attack", 0.1f, 50.f, 12.f, 0.5f },
        { "transient.hold", "Transient Hold", 0.f, 200.f, 80.f, 0.6f },
        { "transient.sustain", "Transient Sustain", -12.f, 12.f, 0.f, 1.f },
        { "transient.mix", "Transient Mix", 0.f, 1.f, 1.f, 1.f },
        { "glide", "Glide", 0.f, 1000.f, 120.f, 0.4f },
        { "808.decay", "808 Decay", 50.f, 4000.f, 1200.f, 0.4f },
        { "velocity", "Velocity", 0.f, 1.f, 1.f, 1.f },
        { "macro.reverb", "Reverb Boost", 0.f, 1.f, 0.f, 1.f },   // v0.6.0 : molette Reverb (avant Movement)
        { "macro.movement", "Movement", 0.f, 1.f, 0.f, 1.f },
        { "macro.space", "Space", 0.f, 1.f, 0.f, 1.f },
        { "macro.grit", "Grit", 0.f, 1.f, 0.f, 1.f },
        { "macro.rhythm", "Rhythm", 0.f, 1.f, 0.f, 1.f },
        // ---- Session / MODULATION (v0.3)
        { "sess.phaser.depth", "Session Phaser Depth", 0.f, 1.f, 0.7f, 1.f },
        { "sess.phaser.mix", "Session Phaser Mix", 0.f, 1.f, 0.5f, 1.f },
        { "sess.doubler.delay", "Session Doubler Delay", 5.f, 40.f, 18.f, 1.f },
        { "sess.doubler.detune", "Session Doubler Detune", 0.f, 30.f, 9.f, 1.f },
        { "sess.doubler.width", "Session Doubler Width", 0.f, 1.f, 0.8f, 1.f },
        { "sess.stutter.length", "Session Stutter Length", 0.1f, 1.f, 0.8f, 1.f },
        { "sess.stutter.mix", "Session Stutter Mix", 0.f, 1.f, 1.f, 1.f },
        { "sess.chop.depth", "Session Chop Depth", 0.f, 1.f, 1.f, 1.f },
        { "sess.chop.smooth", "Session Chop Smooth", 1.f, 30.f, 4.f, 0.6f },
        { "sess.pitch.range", "Session Pitch Range", 1.f, 24.f, 12.f, 1.f },
        { "sess.pitch.time", "Session Pitch Time", 50.f, 2000.f, 450.f, 0.5f },
        { "sess.pitch.curve", "Session Pitch Curve", 0.f, 1.f, 0.5f, 1.f },
        { "sess.pan.depth", "Session Auto Pan Depth", 0.f, 1.f, 0.9f, 1.f },
        { "sess.pan.phase", "Session Auto Pan Phase", 0.f, 360.f, 0.f, 1.f },
        // ---- V2
        { "rotary.mix", "Rotary Mix", 0.f, 1.f, 1.f, 1.f },
        { "strum", "Strum", 0.f, 120.f, 0.f, 0.6f },
    };
    return f;
}

inline const std::vector<BoolDef>& bools()
{
    static const std::vector<BoolDef> b {
        { "eq.on", "EQ On", true }, { "drive.on", "Drive On", false }, { "chorus.on", "Chorus On", false },
        { "flanger.on", "Flanger On", false }, { "stutter.on", "Stutter On", false }, { "delay.on", "Delay On", false },
        { "reverb.on", "Reverb On", true }, { "sample.loop", "Loop", false }, { "sample.reverse", "Reverse", false },
        { "tortue.power", "Tortue Power", false },
        { "rotary.on", "Rotary On", false },
    };
    return b;
}

inline const std::vector<ChoiceDef>& choices()
{
    static const std::vector<ChoiceDef> c {
        { "lfo.shape", "LFO Shape", { "sine", "square", "triangle", "ramp" }, 0 },
        { "voice.mode", "Voice Mode", { "poly", "mono", "legato" }, 0 },
        { "stutter.division", "Stutter Division", { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, 3 },
        { "output.mode", "Output", { "softclip", "limiter", "off" }, 0 },
        // ---- Session / MODULATION (v0.3)
        { "sess.effect", "Session Effect", { "original", "phaser", "doubler", "stutter", "chop4", "chop8", "pitchdown", "autopan" }, 0 },
        { "sess.behavior", "Session Behavior", { "hold", "latch" }, 0 },
        { "sess.phaser.rate", "Session Phaser Rate", { "4/1", "2/1", "1/1", "1/2", "1/4", "1/8" }, 2 },
        { "sess.stutter.division", "Session Stutter Division", { "1/4", "1/8", "1/16", "1/32" }, 2 },
        { "sess.chop4.division", "Session Chop A Division", { "1/2", "1/4", "1/8", "1/16" }, 1 },
        { "sess.chop8.division", "Session Chop B Division", { "1/2", "1/4", "1/8", "1/16" }, 2 },
        { "sess.pan.rate", "Session Auto Pan Rate", { "1/1", "1/2", "1/4", "1/8", "1/16" }, 2 },
        { "rotary.speed", "Rotary Speed", { "slow", "fast" }, 0 },
    };
    return c;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& f : floats())
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { f.id, 1 }, f.name,
                     juce::NormalisableRange<float> (f.min, f.max, 0.f, f.skew), f.def));
    for (auto& b : bools())
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { b.id, 1 }, b.name, b.def));
    for (auto& c : choices())
    {
        juce::StringArray names;
        for (auto* s : c.choices) names.add (s);
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { c.id, 1 }, c.name, names, c.def));
    }
    return layout;
}
} // namespace tg::params
