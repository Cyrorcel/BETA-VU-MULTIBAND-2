#pragma once
#include <JuceHeader.h>
#include "MultibandEngine.h"

class MultibandVuFaderProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kBands = 4;

    MultibandVuFaderProcessor();
    ~MultibandVuFaderProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Identifiant d'un réglage de module, par ex. "m1_inertia" (band : 0 à 3)
    static juce::String modID (int band, const char* name)
    {
        return "m" + juce::String (band + 1) + "_" + name;
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Valeurs lues par l'interface
    struct Meters
    {
        std::atomic<float> needlePos { 0.0f };
        std::atomic<float> gainDb { 0.0f };
        std::atomic<float> peakL { 0.0f }, peakR { 0.0f };
    };
    std::array<Meters, kBands> modMeters;
    std::atomic<float> inPeakL { 0.0f }, inPeakR { 0.0f }, outPeakL { 0.0f }, outPeakR { 0.0f };

private:
    using GainSmoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>;
    using LinSmoother  = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    struct Module
    {
        VuFaderEngine engine;            // le moteur de l'ARP VU Fader v0.2, inchangé
        AlignDelay rawDelay[2];          // la même bande sans traitement (MIX et OFF)
        GainSmoother inGain, outGain;
        LinSmoother on, audible;
        std::atomic<float> *pInput = nullptr, *pInertia = nullptr, *pReturn = nullptr,
                           *pWeight = nullptr, *pGuard = nullptr, *pOutput = nullptr,
                           *pOn = nullptr, *pSolo = nullptr, *pMute = nullptr;
    };

    void updateTargets (bool immediately);

    std::array<Module, kBands> modules;
    BandSplitter splitter;
    GainSmoother masterIn, masterOut, xover[3];
    LinSmoother mix;
    std::atomic<float> *pMasterIn = nullptr, *pMasterOut = nullptr, *pMix = nullptr, *pXover[3] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandVuFaderProcessor)
};
