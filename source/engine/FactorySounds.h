#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>

namespace tg
{
// Un son prêt à jouer (en RAM). Les samples longs de la future banque
// passeront par le streaming disque ; les sons d'usine synthétisés sont courts.
struct SoundData
{
    juce::AudioBuffer<float> audio;   // mono ou stéréo
    double sampleRate = 48000.0;
    int rootNote = 60;                // note MIDI d'origine
    bool loopable = false;            // son tenu (pad, sub…) : boucle possible
    bool is808 = false;
    int loopStart = -1, loopEnd = -1; // boucle de sustain (instruments tenus : cordes, cuivres…)
    float tuneCents = 0.f;            // hauteur réelle = rootNote + tuneCents/100 (échantillons)
    juce::String name;
};

using SoundPtr = std::shared_ptr<const SoundData>;

// Sons de démonstration fabriqués par synthèse au moment du chargement.
// kind : "kick", "snare", "clap", "hat", "808", "sub", "ep", "wurli", "clav",
//        "felt", "fbass", "pad", "pluck", "bell", "lead", "riser", "impact",
//        "strings", "violin", "cello", "pizz", "brass", "trumpet", "sax", "flute",
//        "marimba", "vibes", "xylo", "glock", "kalimba", "ksbass" (variantes 0 finger, 1 pick, 2 slap, 3 upright, 4 fretless)
namespace factory
{
    SoundPtr render (const juce::String& kind, double sampleRate = 48000.0, int variant = 0);
    juce::StringArray kinds();
    // Les 8 pièces d'un kit (notes 36 à 43)
    juce::StringArray kitPieces();
}
} // namespace tg
