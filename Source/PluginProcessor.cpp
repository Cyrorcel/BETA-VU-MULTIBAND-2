#include "PluginProcessor.h"
#include "PluginEditor.h"

MultibandVuFaderProcessor::MultibandVuFaderProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pMasterIn  = apvts.getRawParameterValue ("master_input");
    pMasterOut = apvts.getRawParameterValue ("master_output");
    pMix       = apvts.getRawParameterValue ("mix");
    for (int i = 0; i < 3; ++i)
        pXover[i] = apvts.getRawParameterValue ("xover" + juce::String (i + 1));

    for (int b = 0; b < kBands; ++b)
    {
        auto& m = modules[(size_t) b];
        auto raw = [this, b] (const char* n) { return apvts.getRawParameterValue (modID (b, n)); };
        m.pInput = raw ("input");   m.pInertia = raw ("inertia"); m.pReturn = raw ("return");
        m.pWeight = raw ("weight"); m.pGuard = raw ("guard");     m.pOutput = raw ("output");
        m.pOn = raw ("on");         m.pSolo = raw ("solo");   m.pMute = raw ("mute");
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout MultibandVuFaderProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto attr = [] (const char* unit) { return AudioParameterFloatAttributes().withLabel (unit); };
    auto addFloat = [&] (const String& id, const String& name, NormalisableRange<float> r, float def, const char* unit)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attr (unit)));
    };
    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (centre);
        return r;
    };
    const NormalisableRange<float> gainRange (-24.0f, 24.0f, 0.1f);

    addFloat ("master_input",  "Input",  gainRange, 0.0f, "dB");
    addFloat ("mix",           "Mix",    { 0.0f, 100.0f, 0.1f }, 100.0f, "%");
    addFloat ("master_output", "Output", gainRange, 0.0f, "dB");

    // Plages sans recouvrement : les séparations ne peuvent pas se croiser
    addFloat ("xover1", "Separation 1-2", skewed (40.0f,   400.0f,   120.0f),  120.0f,  "Hz");
    addFloat ("xover2", "Separation 2-3", skewed (400.0f,  2500.0f,  1000.0f), 1000.0f, "Hz");
    addFloat ("xover3", "Separation 3-4", skewed (2500.0f, 12000.0f, 5000.0f), 5000.0f, "Hz");

    // Réglages des modules : mêmes plages et défauts que l'ARP VU Fader v0.2
    for (int b = 0; b < kBands; ++b)
    {
        const String n = "M" + String (b + 1) + " ";
        addFloat (modID (b, "input"),   n + "Input",           gainRange, 0.0f, "dB");
        addFloat (modID (b, "inertia"), n + "Inertie",         skewed (5.0f, 500.0f, 50.0f), 50.0f, "ms");
        addFloat (modID (b, "return"),  n + "Retour",          skewed (10.0f, 2000.0f, 300.0f), 300.0f, "ms");
        addFloat (modID (b, "weight"),  n + "Ponderation",     { 0.0f, 100.0f, 0.1f }, 50.0f, "%");
        addFloat (modID (b, "guard"),   n + "Transient Guard", { -40.0f, -1.0f, 0.1f }, -24.0f, "dB");
        addFloat (modID (b, "output"),  n + "Output",          gainRange, 0.0f, "dB");
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { modID (b, "on"), 1 },   n + "On",   true));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { modID (b, "solo"), 1 }, n + "Solo", false));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { modID (b, "mute"), 1 }, n + "Mute", false));
    }
    return layout;
}

bool MultibandVuFaderProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void MultibandVuFaderProcessor::updateTargets (bool immediately)
{
    auto set = [immediately] (auto& s, float v)
    {
        if (immediately) s.setCurrentAndTargetValue (v); else s.setTargetValue (v);
    };
    auto lin = [] (std::atomic<float>* p) { return juce::Decibels::decibelsToGain (p->load()); };

    set (masterIn,  lin (pMasterIn));
    set (masterOut, lin (pMasterOut));
    set (mix, pMix->load() * 0.01f);
    for (int i = 0; i < 3; ++i) set (xover[i], pXover[i]->load());

    bool anySolo = false;
    for (auto& m : modules) anySolo = anySolo || m.pSolo->load() > 0.5f;

    for (auto& m : modules)
    {
        m.engine.setParameters (m.pInertia->load(), m.pReturn->load(), m.pWeight->load() * 0.01f, m.pGuard->load());
        set (m.inGain,  lin (m.pInput));
        set (m.outGain, lin (m.pOutput));
        set (m.on, m.pOn->load() > 0.5f ? 1.0f : 0.0f);
        // MUTE l'emporte toujours, même sur une bande en SOLO
        const bool muted = m.pMute->load() > 0.5f;
        set (m.audible, ! muted && (! anySolo || m.pSolo->load() > 0.5f) ? 1.0f : 0.0f);
    }
}

void MultibandVuFaderProcessor::prepareToPlay (double sampleRate, int)
{
    splitter.prepare (sampleRate);
    for (auto* s : { &masterIn, &masterOut, &xover[0], &xover[1], &xover[2] }) s->reset (sampleRate, 0.05);
    mix.reset (sampleRate, 0.05);

    for (auto& m : modules)
    {
        m.engine.prepare (sampleRate, 2);
        for (auto& d : m.rawDelay) d.prepare (m.engine.getLatencySamples());
        m.inGain.reset (sampleRate, 0.05);
        m.outGain.reset (sampleRate, 0.05);
        m.on.reset (sampleRate, 0.02);
        m.audible.reset (sampleRate, 0.02);
    }
    setLatencySamples (modules[0].engine.getLatencySamples());
    updateTargets (true);
    splitter.setFrequencies (xover[0].getCurrentValue(), xover[1].getCurrentValue(), xover[2].getCurrentValue());
}

void MultibandVuFaderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int c = numIn; c < numOut; ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (numOut, 2);
    if (numCh == 0 || n == 0) return;

    updateTargets (false);

    float* ch[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };

    float inPk[2] {}, outPk[2] {}, modPk[kBands][2] {}, minGain[kBands] {};
    float bands[2][kBands];

    for (int i = 0; i < n; ++i)
    {
        // Séparations : recalculées seulement pendant qu'elles bougent
        if (xover[0].isSmoothing() || xover[1].isSmoothing() || xover[2].isSmoothing())
        {
            const float f1 = xover[0].getNextValue(), f2 = xover[1].getNextValue(), f3 = xover[2].getNextValue();
            splitter.setFrequencies (f1, f2, f3);
        }

        const float gi = masterIn.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            float x = ch[c][i] * gi;
            if (! std::isfinite (x)) x = 0.0f;
            inPk[c] = juce::jmax (inPk[c], std::abs (x));
            splitter.process (c, x, bands[c]);
        }

        const float wetAmount = mix.getNextValue();
        float sum[2] { 0.0f, 0.0f };

        for (int b = 0; b < kBands; ++b)
        {
            auto& m = modules[(size_t) b];
            const float mi = m.inGain.getNextValue(), mo = m.outGain.getNextValue();
            const float on = m.on.getNextValue(), audible = m.audible.getNextValue();

            float frame[2] { 0.0f, 0.0f };
            for (int c = 0; c < numCh; ++c) frame[c] = bands[c][b] * mi;

            const float gDb = m.engine.processFrame (frame, numCh);
            minGain[b] = juce::jmin (minGain[b], gDb * on);

            for (int c = 0; c < numCh; ++c)
            {
                // Sec et traité viennent des mêmes filtres et du même retard :
                // ils se superposent sans décalage de phase.
                const float raw = m.rawDelay[c].process (bands[c][b]);
                const float wet = raw + on * (frame[c] * mo - raw);
                modPk[b][c] = juce::jmax (modPk[b][c], std::abs (wet));
                sum[c] += audible * (raw + wetAmount * (wet - raw));
            }
        }

        const float go = masterOut.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            const float y = sum[c] * go;
            ch[c][i] = y;
            outPk[c] = juce::jmax (outPk[c], std::abs (y));
        }
    }

    auto storeMax = [] (std::atomic<float>& a, float v) { a.store (juce::jmax (a.load(), v)); };
    const int r = numCh > 1 ? 1 : 0;
    storeMax (inPeakL, inPk[0]);   storeMax (inPeakR, inPk[r]);
    storeMax (outPeakL, outPk[0]); storeMax (outPeakR, outPk[r]);
    for (int b = 0; b < kBands; ++b)
    {
        auto& mm = modMeters[(size_t) b];
        mm.needlePos.store (modules[(size_t) b].engine.getNeedle());
        mm.gainDb.store (juce::jmin (mm.gainDb.load(), minGain[b]));
        storeMax (mm.peakL, modPk[b][0]);
        storeMax (mm.peakR, modPk[b][r]);
    }
}

juce::AudioProcessorEditor* MultibandVuFaderProcessor::createEditor()
{
    return new MultibandVuFaderEditor (*this);
}

void MultibandVuFaderProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MultibandVuFaderProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MultibandVuFaderProcessor();
}
