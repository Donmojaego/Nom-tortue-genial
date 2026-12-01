#pragma once
// Room Labs — module de licence Moonbase (PRÉPARÉ, DÉSACTIVÉ en v0.5.0).
//
// Règles (cahier des charges du 01/12/2026) :
//  - désactivé tant que le compte Moonbase de Room Labs n'est pas prêt : le plugin reste 100 % utilisable ;
//  - s'active à la compilation : -DTG_LICENCE_MOONBASE=ON -DTG_MOONBASE_PRODUCT_ID=<id>
//    (la clé publique vient d'un secret GitHub MOONBASE_PUBLIC_KEY, jamais écrite dans le code) ;
//  - une seule activation en ligne puis fonctionnement hors ligne ; activation par fichier pour les studios sans Internet ;
//  - jamais de réseau ni de disque dans le thread audio ; état gardé hors du projet DAW et des presets ;
//  - même interface que le module partagé de la suite Room Labs (RLCommon) pour pouvoir le brancher sans toucher au reste.
#include <juce_core/juce_core.h>

#ifndef TG_LICENCE_MOONBASE
 #define TG_LICENCE_MOONBASE 0
#endif

namespace rl
{
class Licence
{
public:
    enum class State { disabled, unlicensed, trial, activated };

    static constexpr bool enabled = TG_LICENCE_MOONBASE != 0;

    // thread message uniquement
    State state() const { return enabled ? current : State::disabled; }
    bool canPlay() const { return ! enabled || current == State::activated || current == State::trial; }

    // à brancher sur le SDK Moonbase (licensing.moonbase.sh) quand le compte sera prêt
    bool activateOnline (const juce::String& /*licenceKey*/)      { return ! enabled; }
    bool activateFromFile (const juce::File& /*activationFile*/)  { return ! enabled; }
    void deactivate()                                             {}

    // dossier de la licence : hors des projets et des presets
    static juce::File storageFolder()
    {
        return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory)
                   .getChildFile ("Room Labs").getChildFile ("Licences");
    }

    juce::var toUi() const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("enabled", enabled);
        o->setProperty ("state", state() == State::disabled ? "disabled" : state() == State::activated ? "activated" : state() == State::trial ? "trial" : "unlicensed");
        o->setProperty ("site", "https://www.7throomlabsaudio.com");
        o->setProperty ("store", "https://roomlabsaudio.com/plugins");
        return juce::var (o);
    }

private:
    State current = State::unlicensed;
};
} // namespace rl
