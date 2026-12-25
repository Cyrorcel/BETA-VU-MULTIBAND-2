#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ModuleViews.h"

using Apvts = juce::AudioProcessorValueTreeState;

struct Fader
{
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<Apvts::SliderAttachment> attachment;

    void setup (juce::Component& parent, Apvts&, const juce::String& paramID, const juce::String& title);
};

// ---------------------------------------------------------------------------
//  VU Peak général IN / OUT : retour 12 dB/s, repère tenu 1,5 s puis 15 dB/s,
//  voyant OVER 1,2 s
// ---------------------------------------------------------------------------
class MasterPeakMeter : public juce::Component
{
public:
    explicit MasterPeakMeter (juce::String t) : title (std::move (t)) {}
    void update (float peakLinL, float peakLinR, float dtSec);
    void paint (juce::Graphics&) override;

private:
    juce::String title;
    float levelDb[2] { -100.0f, -100.0f }, holdDb[2] { -100.0f, -100.0f }, holdTime[2] { 0.0f, 0.0f };
    float overTime = 0.0f;
};

// ---------------------------------------------------------------------------
//  Une case MODULE de la façade : MUTE, SOLO, et RÉGLAGE qui ouvre la fenêtre
// ---------------------------------------------------------------------------
class ModuleTile : public juce::Component
{
public:
    ModuleTile (Apvts&, int bandIndex);
    std::function<void()> onOpen;

    void update (float gainDb, float dtSec, bool isOn, bool isSilenced, const juce::String& zoneText);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    const int band;
    float shownDb = 0.0f;
    bool on = true, silenced = false;
    juce::String zone;
    juce::TextButton muteButton, soloButton, openButton;
    std::unique_ptr<Apvts::ButtonAttachment> muteAttachment, soloAttachment;
};

// ---------------------------------------------------------------------------
//  Fenêtre de réglage d'un module : celle de l'ARP VU Fader, avec une barre
//  en haut (modules 1-4, ON, SOLO, séparations, fermer)
// ---------------------------------------------------------------------------
class ModulePanel : public juce::Component
{
public:
    static constexpr int kBarHeight = 44;

    ModulePanel (MultibandVuFaderProcessor&, int bandIndex);
    std::function<void (int)> onSelect;   // -1 = fermer

    void update (float needle, float gainDb, float peakL, float peakR, float dtSec, const juce::String& zoneText);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    MultibandVuFaderProcessor& proc;
    const int band;
    juce::String zone;

    juce::TextButton tabs[4], onButton, muteButton, soloButton, closeButton;
    std::unique_ptr<Apvts::ButtonAttachment> onAttachment, muteAttachment, soloAttachment;

    struct Xover
    {
        juce::Slider slider;
        std::unique_ptr<Apvts::SliderAttachment> attachment;
    };
    Xover lowEdge, highEdge;

    VuMeterView vu;
    GainHistoryView gainView;
    PeakMeterView peak;
    Fader input, inertia, ret, weight, guard, output;
};

// ---------------------------------------------------------------------------
class MultibandVuFaderEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MultibandVuFaderEditor (MultibandVuFaderProcessor&);
    ~MultibandVuFaderEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showModule (int index);          // -1 = façade
    void timerCallback() override;

private:
    juce::String zoneText (int band) const;

    MultibandVuFaderProcessor& proc;
    juce::LookAndFeel_V4 lnf;
    double lastTick = 0.0;

    juce::Rectangle<int> inputArea, moduleArea, outputArea;
    Fader masterIn, mix, masterOut;
    MasterPeakMeter inMeter { "PEAK IN" }, outMeter { "PEAK OUT" };
    std::array<std::unique_ptr<ModuleTile>, 4> tiles;
    std::array<std::unique_ptr<ModulePanel>, 4> panels;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandVuFaderEditor)
};
