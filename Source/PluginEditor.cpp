#include "PluginEditor.h"

using namespace Theme;

namespace
{
    const juce::Colour wellCol (0xff121417);

    const juce::Colour onCol   (0xff3fbf5f);
    const juce::Colour soloCol (0xffe8d33a);
    const juce::Colour muteCol (0xffe0503c);

    void styleButton (juce::Component& parent, juce::TextButton& b, const juce::String& text, juce::Colour litColour)
    {
        b.setButtonText (text);
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, litColour);
        b.setColour (juce::TextButton::textColourOffId, textCol);
        b.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff15171a));
        parent.addAndMakeVisible (b);
    }

    std::unique_ptr<Apvts::ButtonAttachment> makeToggle (Apvts& apvts, const juce::String& paramID, juce::TextButton& b)
    {
        b.setClickingTogglesState (true);
        return std::make_unique<Apvts::ButtonAttachment> (apvts, paramID, b);
    }

    juce::String hz (float f)
    {
        return f < 1000.0f ? juce::String (juce::roundToInt (f)) + " Hz"
                           : juce::String (f / 1000.0f, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz";
    }

    double parseHz (const juce::String& t)
    {
        const auto s = t.toLowerCase().replaceCharacter (',', '.');
        const double v = s.getDoubleValue();
        return s.containsChar ('k') ? v * 1000.0 : v;
    }
}

void Fader::setup (juce::Component& parent, Apvts& apvts, const juce::String& paramID, const juce::String& title)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 22);
    parent.addAndMakeVisible (slider);

    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, textCol);
    parent.addAndMakeVisible (label);

    attachment = std::make_unique<Apvts::SliderAttachment> (apvts, paramID, slider);

    // double-clic = valeur par défaut
    if (auto* prm = apvts.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
}

// ===========================================================================
//  VU Peak général
// ===========================================================================
void MasterPeakMeter::update (float peakLinL, float peakLinR, float dt)
{
    const float in[2] = { peakLinL, peakLinR };
    overTime = juce::jmax (0.0f, overTime - dt);
    for (int c = 0; c < 2; ++c)
    {
        const float db = juce::Decibels::gainToDecibels (in[c], -100.0f);
        levelDb[c] = juce::jmax (db, levelDb[c] - 12.0f * dt);
        if (db >= holdDb[c])                    { holdDb[c] = db; holdTime[c] = 1.5f; }
        else if ((holdTime[c] -= dt) <= 0.0f)   holdDb[c] = juce::jmax (levelDb[c], holdDb[c] - 15.0f * dt);
        if (in[c] > 1.0f) overTime = 1.2f;
    }
    repaint();
}

void MasterPeakMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (wellCol);
    g.fillRoundedRectangle (b, 8.0f);

    auto inner = b.reduced (7.0f, 8.0f);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (title, inner.removeFromTop (16.0f), juce::Justification::centred);

    auto led = inner.removeFromTop (18.0f).reduced (4.0f, 2.0f);
    const bool over = overTime > 0.0f;
    g.setColour (over ? juce::Colour (0xffff3b2a) : juce::Colour (0xff2c1614));
    g.fillRoundedRectangle (led, 3.0f);
    g.setColour (over ? juce::Colours::white : dimText);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("OVER", led, juce::Justification::centred);

    const float top = juce::jmax (holdDb[0], holdDb[1]);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (top > -99.0f ? juce::String (top, 1) : juce::String ("-inf"),
                inner.removeFromBottom (16.0f), juce::Justification::centred);

    inner.removeFromTop (8.0f);
    inner.removeFromBottom (6.0f);
    auto scale = inner.removeFromLeft (22.0f);
    const float minDb = -60.0f, maxDb = 6.0f;
    auto yFor = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, inner.getBottom(), inner.getY());
    };

    g.setColour (dimText);
    g.setFont (juce::FontOptions (10.0f));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (scale.getX(), yFor (db) - 6.0f, 20.0f, 12.0f),
                    juce::Justification::centredRight);

    const float w = (inner.getWidth() - 4.0f) * 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        auto bar = juce::Rectangle<float> (inner.getX() + (float) c * (w + 4.0f), inner.getY(), w, inner.getHeight());
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillRect (bar);

        juce::ColourGradient grad (juce::Colour (0xff3fbf5f), 0.0f, yFor (minDb), vuRed, 0.0f, yFor (maxDb), false);
        grad.addColour ((yFor (-6.0f) - yFor (minDb)) / (yFor (maxDb) - yFor (minDb)), juce::Colour (0xffe8d33a));
        g.setGradientFill (grad);
        g.fillRect (bar.withTop (yFor (levelDb[c])));

        if (holdDb[c] > minDb)
        {
            g.setColour (holdDb[c] > 0.0f ? vuRed : textCol);
            g.fillRect (bar.getX(), yFor (holdDb[c]) - 1.0f, bar.getWidth(), 2.0f);
        }
    }
    g.setColour (vuRed.withAlpha (0.6f));
    g.drawHorizontalLine ((int) yFor (0.0f), inner.getX(), inner.getRight());
}

// ===========================================================================
//  Case MODULE
// ===========================================================================
ModuleTile::ModuleTile (Apvts& apvts, int bandIndex) : band (bandIndex)
{
    styleButton (*this, muteButton, "MUTE", muteCol);
    styleButton (*this, soloButton, "SOLO", soloCol);
    styleButton (*this, openButton, juce::String::fromUTF8 ("R\xc3\x89GLAGE"), accent);
    openButton.setColour (juce::TextButton::textColourOffId, accent);
    muteAttachment = makeToggle (apvts, MultibandVuFaderProcessor::modID (band, "mute"), muteButton);
    soloAttachment = makeToggle (apvts, MultibandVuFaderProcessor::modID (band, "solo"), soloButton);
    openButton.onClick = [this] { if (onOpen) onOpen(); };
}

void ModuleTile::resized()
{
    auto r = getLocalBounds().reduced (6, 10);
    openButton.setBounds (r.removeFromBottom (28)); r.removeFromBottom (12);
    soloButton.setBounds (r.removeFromBottom (26)); r.removeFromBottom (6);
    muteButton.setBounds (r.removeFromBottom (26));
}

void ModuleTile::update (float gainDb, float dt, bool isOn, bool isSilenced, const juce::String& z)
{
    shownDb = juce::jmin (gainDb, juce::jmin (0.0f, shownDb + 40.0f * dt));
    on = isOn; silenced = isSilenced; zone = z;
    repaint();
}

void ModuleTile::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (panel);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (b, 8.0f, 1.0f);

    // Une bande qu'on n'entend pas (MUTE, ou SOLO sur une autre) est grisée
    const float alpha = silenced ? 0.35f : 1.0f;
    auto in = b.reduced (7.0f, 10.0f).withBottom ((float) muteButton.getY() - 12.0f);

    g.setColour (dimText.withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("MODULE", in.removeFromTop (16.0f), juce::Justification::centred);
    g.setColour ((on ? accent : dimText).withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (50.0f, juce::Font::bold));
    g.drawText (juce::String (band + 1), in.removeFromTop (54.0f), juce::Justification::centred);
    g.setColour (textCol.withMultipliedAlpha (alpha));
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (zone, in.removeFromTop (36.0f).toNearestInt(), juce::Justification::centred, 2);

    in.removeFromTop (6.0f);
    g.drawText (on ? juce::String (shownDb < -0.05f ? shownDb : 0.0f, 1) + " dB" : juce::String ("OFF"),
                in.removeFromBottom (18.0f), juce::Justification::centred);

    // Atténuation en cours : la barre descend depuis 0 dB
    auto bar = in.withSizeKeepingCentre (22.0f, in.getHeight() - 6.0f);
    g.setColour (wellCol);
    g.fillRoundedRectangle (bar, 4.0f);
    const float h = bar.getHeight() * juce::jlimit (0.0f, 1.0f, -shownDb / 24.0f);
    g.setColour (accent.withMultipliedAlpha (alpha));
    if (h > 1.0f) g.fillRoundedRectangle (bar.withHeight (h), juce::jmin (4.0f, h * 0.5f));
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    for (int i = 0; i <= 4; ++i)
    {
        const float y = bar.getY() + bar.getHeight() * (float) i / 4.0f;
        g.drawLine (bar.getX() - 8.0f, y, bar.getX() - 3.0f, y, 1.0f);
        g.drawLine (bar.getRight() + 3.0f, y, bar.getRight() + 8.0f, y, 1.0f);
    }
}

// ===========================================================================
//  Fenêtre de réglage d'un module
// ===========================================================================
ModulePanel::ModulePanel (MultibandVuFaderProcessor& p, int bandIndex) : proc (p), band (bandIndex)
{
    for (int i = 0; i < 4; ++i)
    {
        styleButton (*this, tabs[i], juce::String (i + 1), accent);
        tabs[i].setToggleState (i == band, juce::dontSendNotification);
        tabs[i].onClick = [this, i] { if (onSelect) onSelect (i); };
    }

    styleButton (*this, onButton,    "ON",     onCol);
    styleButton (*this, muteButton,  "MUTE",   muteCol);
    styleButton (*this, soloButton,  "SOLO",   soloCol);
    styleButton (*this, closeButton, "FERMER", accent);
    onAttachment   = makeToggle (proc.apvts, proc.modID (band, "on"),   onButton);
    muteAttachment = makeToggle (proc.apvts, proc.modID (band, "mute"), muteButton);
    soloAttachment = makeToggle (proc.apvts, proc.modID (band, "solo"), soloButton);
    closeButton.onClick = [this] { if (onSelect) onSelect (-1); };

    auto setupXover = [this] (Xover& x, int number, const juce::String& prefix)
    {
        x.slider.setSliderStyle (juce::Slider::LinearBar);
        x.slider.setColour (juce::Slider::trackColourId, accent.withAlpha (0.30f));
        addAndMakeVisible (x.slider);
        x.attachment = std::make_unique<Apvts::SliderAttachment> (proc.apvts, "xover" + juce::String (number), x.slider);
        x.slider.textFromValueFunction = [prefix] (double v) { return prefix + hz ((float) v); };
        x.slider.valueFromTextFunction = [] (const juce::String& t) { return parseHz (t.fromLastOccurrenceOf (":", false, false)); };
        x.slider.updateText();
    };
    if (band > 0) setupXover (lowEdge,  band,     "de : ");
    if (band < 3) setupXover (highEdge, band + 1, juce::String::fromUTF8 ("\xc3\xa0 : "));

    addAndMakeVisible (vu);
    addAndMakeVisible (gainView);
    addAndMakeVisible (peak);

    auto id = [this] (const char* n) { return proc.modID (band, n); };
    input  .setup (*this, proc.apvts, id ("input"),   "INPUT");
    inertia.setup (*this, proc.apvts, id ("inertia"), "INERTIE");
    ret    .setup (*this, proc.apvts, id ("return"),  "RETOUR");
    weight .setup (*this, proc.apvts, id ("weight"),  juce::String::fromUTF8 ("POND\xc3\x89RATION"));
    guard  .setup (*this, proc.apvts, id ("guard"),   "TRANSIENT GUARD");
    output .setup (*this, proc.apvts, id ("output"),  "OUTPUT");
}

void ModulePanel::update (float needle, float gainDb, float peakL, float peakR, float dt, const juce::String& z)
{
    vu.setDeflection (juce::jlimit (0.0f, 1.08f, needle / VuNeedle::kRefLin / 1.4125375f));
    gainView.setGuard (proc.apvts.getRawParameterValue (proc.modID (band, "guard"))->load());
    gainView.push (gainDb);
    peak.update (peakL, peakR, dt);

    onButton.setButtonText (onButton.getToggleState() ? "ON" : "OFF");
    if (z != zone) { zone = z; repaint(); }
}

void ModulePanel::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (juce::Colour (0xff15171a));
    g.fillRect (0, 0, getWidth(), kBarHeight);

    // À partir d'ici : la fenêtre de l'ARP VU Fader, décalée sous la barre
    g.setOrigin (0, kBarHeight);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("VU FADER  -  MODULE " + juce::String (band + 1), 20, 10, 400, 28, juce::Justification::centredLeft);
    g.setColour (accent);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (zone, getWidth() - 420, 10, 400, 28, juce::Justification::centredRight);

    auto faderArea = getLocalBounds().withTrimmedBottom (kBarHeight).withTrimmedTop (300).reduced (16, 8).toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (faderArea, 8.0f);

    const float colW = faderArea.getWidth() / 6.0f;
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    for (int c : { 1, 3, 5 })
        g.drawVerticalLine ((int) (faderArea.getX() + colW * (float) c), faderArea.getY() + 10.0f, faderArea.getBottom() - 10.0f);

    g.setColour (dimText);
    g.setFont (juce::FontOptions (10.0f));
    const float capY = faderArea.getY() + 4.0f;
    g.drawText ("AIGUILLE", juce::Rectangle<float> (faderArea.getX() + colW,        capY, colW * 2.0f, 14.0f), juce::Justification::centred);
    g.drawText ("VCA",      juce::Rectangle<float> (faderArea.getX() + colW * 3.0f, capY, colW * 2.0f, 14.0f), juce::Justification::centred);
}

void ModulePanel::resized()
{
    auto full = getLocalBounds();
    auto bar = full.removeFromTop (kBarHeight).reduced (16, 8);
    for (auto& t : tabs) { t.setBounds (bar.removeFromLeft (38)); bar.removeFromLeft (4); }
    bar.removeFromLeft (16);
    onButton.setBounds (bar.removeFromLeft (52));   bar.removeFromLeft (6);
    muteButton.setBounds (bar.removeFromLeft (60)); bar.removeFromLeft (6);
    soloButton.setBounds (bar.removeFromLeft (60)); bar.removeFromLeft (20);
    closeButton.setBounds (bar.removeFromRight (90)); bar.removeFromRight (20);
    const int half = (bar.getWidth() - 10) / 2;
    if (band > 0) lowEdge.slider.setBounds (bar.withWidth (half));
    if (band < 3) highEdge.slider.setBounds (bar.withLeft (bar.getRight() - half));

    // Disposition d'origine
    auto area = full.reduced (16, 0);
    area.removeFromTop (46);
    auto top = area.removeFromTop (246);
    peak.setBounds (top.removeFromRight (104));
    top.removeFromRight (12);
    vu.setBounds (top.removeFromLeft (top.getWidth() / 2 - 6));
    top.removeFromLeft (12);
    gainView.setBounds (top);

    auto faderArea = full.withTrimmedTop (300).reduced (16, 8).reduced (0, 6);
    faderArea.removeFromTop (12);
    const int colW = faderArea.getWidth() / 6;
    for (auto* f : { &input, &inertia, &ret, &weight, &guard, &output })
    {
        auto col = faderArea.removeFromLeft (colW).reduced (8, 0);
        f->label.setBounds (col.removeFromTop (20));
        f->slider.setBounds (col);
    }
}

// ===========================================================================
//  Façade
// ===========================================================================
MultibandVuFaderEditor::MultibandVuFaderEditor (MultibandVuFaderProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColour (juce::Slider::thumbColourId, accent);
    lnf.setColour (juce::Slider::trackColourId, accent.withAlpha (0.55f));
    lnf.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff0e1012));
    lnf.setColour (juce::Slider::textBoxTextColourId, textCol);
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff15171a));
    setLookAndFeel (&lnf);

    masterIn .setup (*this, proc.apvts, "master_input",  "GAIN");
    mix      .setup (*this, proc.apvts, "mix",           "MIX");
    masterOut.setup (*this, proc.apvts, "master_output", "GAIN");
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    for (int b = 0; b < 4; ++b)
    {
        auto& t = tiles[(size_t) b];
        t = std::make_unique<ModuleTile> (proc.apvts, b);
        t->onOpen = [this, b] { showModule (b); };
        addAndMakeVisible (*t);
    }
    for (int b = 0; b < 4; ++b)
    {
        auto& m = panels[(size_t) b];
        m = std::make_unique<ModulePanel> (proc, b);
        m->onSelect = [this] (int i) { showModule (i); };
        addChildComponent (*m);
    }

    setSize (860, 560 + ModulePanel::kBarHeight);
    lastTick = juce::Time::getMillisecondCounterHiRes();
    timerCallback();
    startTimerHz (60);
}

MultibandVuFaderEditor::~MultibandVuFaderEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandVuFaderEditor::showModule (int index)
{
    for (int b = 0; b < 4; ++b)
        panels[(size_t) b]->setVisible (b == index);
}

juce::String MultibandVuFaderEditor::zoneText (int band) const
{
    auto f = [this] (int i) { return hz (proc.apvts.getRawParameterValue ("xover" + juce::String (i))->load()); };
    if (band == 0) return "< " + f (1);
    if (band == 3) return "> " + f (3);
    return f (band) + " - " + f (band + 1);
}

void MultibandVuFaderEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (textCol);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("BETA MULTIBAND VU FADER", 20, 10, 420, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("ARP  -  v0.2", getWidth() - 220, 10, 200, 28, juce::Justification::centredRight);

    for (auto& [area, title] : { std::pair { inputArea, "INPUT" }, std::pair { outputArea, "OUTPUT" } })
    {
        g.setColour (panel);
        g.fillRoundedRectangle (area.toFloat(), 8.0f);
        g.setColour (accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (title, area.withHeight (32), juce::Justification::centred);
    }
}

void MultibandVuFaderEditor::resized()
{
    auto area = getLocalBounds().reduced (16, 0).withTrimmedTop (46).withTrimmedBottom (16);
    inputArea  = area.removeFromLeft (182);
    outputArea = area.removeFromRight (262);
    moduleArea = area.reduced (12, 0);

    auto place = [] (Fader& f, juce::Rectangle<int> r)
    {
        f.label.setBounds (r.removeFromTop (20));
        f.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 22);
        f.slider.setBounds (r);
    };
    auto in = inputArea.withTrimmedTop (34).reduced (8, 0).withTrimmedBottom (10);
    inMeter.setBounds (in.removeFromRight (80));
    place (masterIn, in);

    auto out = outputArea.withTrimmedTop (34).reduced (8, 0).withTrimmedBottom (10);
    outMeter.setBounds (out.removeFromRight (80));
    place (mix, out.removeFromLeft (out.getWidth() / 2));
    place (masterOut, out);

    const int gap = 6, w = (moduleArea.getWidth() - 3 * gap) / 4;
    for (int b = 0; b < 4; ++b)
        tiles[(size_t) b]->setBounds (moduleArea.getX() + b * (w + gap), moduleArea.getY(), w, moduleArea.getHeight());

    for (auto& m : panels) m->setBounds (getLocalBounds());
}

void MultibandVuFaderEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.0, 0.25, (now - lastTick) * 0.001);
    lastTick = now;

    auto isSet = [this] (int b, const char* n) { return proc.apvts.getRawParameterValue (proc.modID (b, n))->load() > 0.5f; };
    bool anySolo = false;
    for (int b = 0; b < 4; ++b) anySolo = anySolo || isSet (b, "solo");

    inMeter .update (proc.inPeakL.exchange (0.0f),  proc.inPeakR.exchange (0.0f),  dt);
    outMeter.update (proc.outPeakL.exchange (0.0f), proc.outPeakR.exchange (0.0f), dt);

    for (int b = 0; b < 4; ++b)
    {
        auto& mm = proc.modMeters[(size_t) b];
        const float gDb = mm.gainDb.exchange (0.0f);
        const auto zone = zoneText (b);
        const bool silenced = isSet (b, "mute") || (anySolo && ! isSet (b, "solo"));
        tiles[(size_t) b]->update (gDb, dt, isSet (b, "on"), silenced, zone);
        panels[(size_t) b]->update (mm.needlePos.load(), gDb, mm.peakL.exchange (0.0f), mm.peakR.exchange (0.0f), dt, zone);
    }
}
