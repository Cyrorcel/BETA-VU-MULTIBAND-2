#pragma once
#include <JuceHeader.h>

namespace Theme
{
    const juce::Colour bg        (0xff1d2024);
    const juce::Colour panel     (0xff272b31);
    const juce::Colour textCol   (0xffd8dde3);
    const juce::Colour dimText   (0xff8a929c);
    const juce::Colour accent    (0xffe8a33a);
    const juce::Colour vuFace    (0xfff3e6c4);
    const juce::Colour vuInk     (0xff2a2622);
    const juce::Colour vuRed     (0xffc0392b);
}

//  Les trois affichages ci-dessous sont ceux de l'ARP VU Fader v0.2, inchangés
//  (sauf les mentions « module 1 / 2 », retirées pour ne pas les confondre avec les modules 1 à 4).

// ---------------------------------------------------------------------------
//  VU à aiguille (module 1)
// ---------------------------------------------------------------------------
class VuMeterView : public juce::Component
{
public:
    void setDeflection (float needleDeflection)
    {
        deflection = needleDeflection;
        repaint();
    }
    void paint (juce::Graphics&) override;

private:
    float deflection = 0.0f;
};

// ---------------------------------------------------------------------------
//  Courbe de l'atténuation appliquée par le module 2 (4 dernières secondes)
// ---------------------------------------------------------------------------
class GainHistoryView : public juce::Component
{
public:
    void setGuard (float db) { guard = db; }
    void push (float db)
    {
        history[(size_t) writeIndex] = db;
        writeIndex = (writeIndex + 1) % (int) history.size();
        current = db;
        repaint();
    }
    void paint (juce::Graphics&) override;

private:
    std::array<float, 240> history {};
    int writeIndex = 0;
    float current = 0.0f, guard = -24.0f;
};

// ---------------------------------------------------------------------------
//  VU peak de sortie (L / R)
// ---------------------------------------------------------------------------
class PeakMeterView : public juce::Component
{
public:
    void update (float peakLinL, float peakLinR, float dtSec);
    void paint (juce::Graphics&) override;

private:
    float levelDb[2] { -100.0f, -100.0f };
    float holdDb[2]  { -100.0f, -100.0f };
    float holdTime[2] { 0.0f, 0.0f };
};
