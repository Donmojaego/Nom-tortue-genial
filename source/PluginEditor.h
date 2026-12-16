#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <optional>
#include <set>

// Préférences d'interface (apparence, taille…) : communes à tous les projets,
// séparées du son, des presets et de l'automation.
struct UiPrefs
{
    UiPrefs();
    juce::PropertiesFile& file() { return *props; }
    juce::var toVar() const;
private:
    std::unique_ptr<juce::PropertiesFile> props;
};

class TortueGenialEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TortueGenialEditor (TortueGenialProcessor&);
    ~TortueGenialEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0d0b0d)); }

    static constexpr int baseW = 1216, baseH = 766;

private:
    static constexpr int kMaxZoom = 185;   // ≈ 2250×1417 (règle Room Labs : max 2560×1440)
    int lastMidiBase = -1;
    void timerCallback() override;
    juce::var stateForUi (bool full) const;
    juce::var mergedPrefs() const;
    juce::var banksForUi() const;
    void setParamFromUi (const juce::String& id, float value);
    void applyZoom (int percent);
    std::optional<juce::WebBrowserComponent::Resource> serve (const juce::String& url);

    TortueGenialProcessor& proc;
    juce::SharedResourcePointer<UiPrefs> prefs;
    std::map<juce::String, float> sent;          // dernières valeurs envoyées à l'interface
    std::set<juce::String> inGesture;
    int liveCountdown = 0;
    int lastSession = -1;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::WebBrowserComponent> web;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TortueGenialEditor)
};
