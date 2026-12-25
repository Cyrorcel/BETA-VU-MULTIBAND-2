#include "ModuleViews.h"

using namespace Theme;

namespace
{
    constexpr float kHalfSpan = juce::MathConstants<float>::pi * 0.27f; // ±48,6°

    float deflectionForVU (float vuValue)
    {
        return std::pow (10.0f, vuValue / 20.0f) / 1.4125375f;
    }
}

// ===========================================================================
//  VU à aiguille
// ===========================================================================
void VuMeterView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff121417));
    g.fillRoundedRectangle (b, 8.0f);

    auto face = b.reduced (8.0f);
    g.setColour (vuFace);
    g.fillRoundedRectangle (face, 5.0f);

    g.saveState();
    g.reduceClipRegion (face.toNearestInt());

    const float cx = face.getCentreX();
    const float pivotY = face.getBottom() + face.getHeight() * 0.18f;
    const float radius = face.getHeight() * 0.98f;
    const float scaleR = radius * 0.80f;

    auto angleFor = [] (float defl) { return -kHalfSpan + 2.0f * kHalfSpan * defl; };
    auto pointAt = [&] (float angle, float r)
    {
        return juce::Point<float> (cx + r * std::sin (angle), pivotY - r * std::cos (angle));
    };

    // Arc noir de -20 à 0 VU, arc rouge de 0 à +3 VU
    auto drawArc = [&] (float d0, float d1, juce::Colour c, float thick)
    {
        juce::Path p;
        p.addCentredArc (cx, pivotY, scaleR, scaleR, 0.0f, angleFor (d0), angleFor (d1), true);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (thick));
    };
    drawArc (deflectionForVU (-20.0f), deflectionForVU (0.0f), vuInk, 1.5f);
    drawArc (deflectionForVU (0.0f), 1.0f, vuRed, 4.0f);

    // Graduations
    const float marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    for (float m : marks)
    {
        const float a = angleFor (deflectionForVU (m));
        auto p0 = pointAt (a, scaleR);
        auto p1 = pointAt (a, scaleR + 10.0f);
        g.setColour (m > 0 ? vuRed : vuInk);
        g.drawLine ({ p0, p1 }, 1.4f);

        auto lp = pointAt (a, scaleR + 22.0f);
        juce::String txt = juce::String ((int) std::abs (m));
        if (m > 0) txt = "+" + txt;
        g.drawText (txt, juce::Rectangle<float> (30.0f, 16.0f).withCentre (lp),
                    juce::Justification::centred);
    }

    g.setColour (vuInk);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.52f).withHeight (26.0f),
                juce::Justification::centred);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (vuInk.withAlpha (0.6f));
    g.drawText ("LECTURE VU  -  0 VU = -18 dBFS", face.removeFromBottom (18.0f),
                juce::Justification::centred);

    // Aiguille
    {
        const float a = angleFor (deflection);
        auto tip = pointAt (a, radius * 0.93f);
        auto base = pointAt (a, radius * 0.20f);
        g.setColour (juce::Colours::black.withAlpha (0.15f));
        g.drawLine ({ base.translated (2.0f, 2.0f), tip.translated (2.0f, 2.0f) }, 2.0f);
        g.setColour (vuInk);
        g.drawLine ({ base, tip }, 1.6f);
    }

    g.restoreState();
}

// ===========================================================================
//  Courbe du gain
// ===========================================================================
void GainHistoryView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff121417));
    g.fillRoundedRectangle (b, 8.0f);

    auto area = b.reduced (12.0f).withTrimmedTop (18.0f);
    const float minDb = -40.0f;
    auto yFor = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb, 0.0f, db), 0.0f, minDb, area.getY(), area.getBottom());
    };

    g.setFont (juce::FontOptions (10.0f));
    for (float db : { 0.0f, -6.0f, -12.0f, -20.0f, -30.0f, -40.0f })
    {
        const float y = yFor (db);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine ((int) y, area.getX() + 26.0f, area.getRight());
        g.setColour (dimText);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (area.getX(), y - 7.0f, 24.0f, 14.0f),
                    juce::Justification::centredRight);
    }

    auto plot = area.withTrimmedLeft (28.0f);
    {
        const float gy = yFor (guard);
        g.setColour (juce::Colour (0xff1f6fb2));
        const float dashes[] = { 4.0f, 4.0f };
        g.drawDashedLine ({ plot.getX(), gy, plot.getRight(), gy }, dashes, 2, 1.2f);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText ("GUARD", juce::Rectangle<float> (plot.getRight() - 50.0f, gy - 14.0f, 48.0f, 12.0f),
                    juce::Justification::centredRight);
    }
    const int N = (int) history.size();
    juce::Path p;
    for (int i = 0; i < N; ++i)
    {
        const float v = history[(size_t) ((writeIndex + i) % N)];
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (N - 1);
        const float y = yFor (v);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    juce::Path fill (p);
    fill.lineTo (plot.getRight(), plot.getY());
    fill.lineTo (plot.getX(), plot.getY());
    fill.closeSubPath();
    g.setColour (accent.withAlpha (0.15f));
    g.fillPath (fill);
    g.setColour (accent);
    g.strokePath (p, juce::PathStrokeType (2.0f));

    g.setColour (textCol);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("ATTENUATION DES TRANSITOIRES", b.reduced (12.0f, 6.0f).removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText (juce::String (current, 1) + " dB", b.reduced (12.0f, 6.0f).removeFromTop (16.0f),
                juce::Justification::centredRight);
}

// ===========================================================================
//  VU peak de sortie
// ===========================================================================
void PeakMeterView::update (float peakLinL, float peakLinR, float dtSec)
{
    const float in[2] = { peakLinL, peakLinR };
    for (int c = 0; c < 2; ++c)
    {
        const float db = juce::Decibels::gainToDecibels (in[c], -100.0f);
        levelDb[c] = db > levelDb[c] ? db : juce::jmax (db, levelDb[c] - 24.0f * dtSec);
        if (db >= holdDb[c]) { holdDb[c] = db; holdTime[c] = 1.5f; }
        else if ((holdTime[c] -= dtSec) <= 0.0f) holdDb[c] = juce::jmax (levelDb[c], holdDb[c] - 30.0f * dtSec);
    }
    repaint();
}

void PeakMeterView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff121417));
    g.fillRoundedRectangle (b, 8.0f);

    auto inner = b.reduced (8.0f);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("PEAK OUT", inner.removeFromTop (16.0f), juce::Justification::centred);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (10.0f));
    auto readout = inner.removeFromBottom (14.0f);
    g.drawText (holdDb[0] > -99.0f || holdDb[1] > -99.0f
                    ? juce::String (juce::jmax (holdDb[0], holdDb[1]), 1)
                    : juce::String ("-inf"),
                readout, juce::Justification::centred);

    const float minDb = -60.0f, maxDb = 6.0f;
    auto scale = inner.removeFromLeft (24.0f);
    auto yFor = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, inner.getBottom(), inner.getY());
    };

    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (scale.getX(), yFor (db) - 6.0f, 22.0f, 12.0f),
                    juce::Justification::centredRight);

    const float w = (inner.getWidth() - 6.0f) * 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        auto bar = juce::Rectangle<float> (inner.getX() + c * (w + 6.0f), inner.getY(), w, inner.getHeight());
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillRect (bar);

        const float top = yFor (levelDb[c]);
        juce::ColourGradient grad (juce::Colour (0xff3fbf5f), 0.0f, yFor (-60.0f),
                                   vuRed, 0.0f, yFor (6.0f), false);
        grad.addColour ((yFor (-6.0f) - yFor (-60.0f)) / (yFor (6.0f) - yFor (-60.0f)), juce::Colour (0xffe8d33a));
        g.setGradientFill (grad);
        g.fillRect (bar.withTop (top));

        if (holdDb[c] > minDb)
        {
            g.setColour (holdDb[c] > 0.0f ? vuRed : textCol);
            g.fillRect (bar.getX(), yFor (holdDb[c]) - 1.0f, bar.getWidth(), 2.0f);
        }
    }
    g.setColour (vuRed.withAlpha (0.6f));
    g.drawHorizontalLine ((int) yFor (0.0f), inner.getX(), inner.getRight());
}

