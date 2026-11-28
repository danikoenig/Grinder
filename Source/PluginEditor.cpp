#include "PluginEditor.h"
#include "Colours.h"

using namespace GrColours;

namespace
{
    constexpr int W = 1200;
    constexpr int H = 640;
    constexpr int margin = 14;
    constexpr int headerH = 50;
    constexpr int topH = 150;
    constexpr int gap = 10;

    const juce::Colour playCol   = accent;     // Orange
    const juce::Colour timingCol = octCol;     // Tuerkis
    const juce::Colour randomCol = slideCol;   // Lavendel
    const juce::Colour outCol    = accCol;     // Gelb

    void drawCard (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour c)
    {
        auto f = r.toFloat();
        g.setColour (card);
        g.fillRoundedRectangle (f, 10.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (f.reduced (0.5f), 10.0f, 1.0f);
        if (title.isNotEmpty())
        {
            g.setColour (c);
            g.fillRoundedRectangle ((float) r.getX() + 12.0f, (float) r.getY() + 13.0f, 3.0f, 11.0f, 1.5f);
            g.setColour (text);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText (title, r.getX() + 21, r.getY() + 8, 200, 20, juce::Justification::centredLeft);
        }
    }

    void smallLabel (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (textDim);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (t, r, j);
    }

    void setupPill (juce::ToggleButton& b, juce::Component& parent, const juce::String& tip, juce::Colour c)
    {
        b.getProperties().set ("style", "labelled");
        b.getProperties().set ("accent", c.toString());
        b.setTooltip (tip);
        parent.addAndMakeVisible (b);
    }

    void setupCombo (juce::ComboBox& b, juce::Component& parent, const juce::StringArray& items, juce::Colour c, const juce::String& tip)
    {
        b.addItemList (items, 1);
        b.getProperties().set ("accent", c.toString());
        b.setJustificationType (juce::Justification::centredLeft);
        b.setTooltip (tip);
        parent.addAndMakeVisible (b);
    }
}

//==============================================================================
GrinderEditor::GrinderEditor (GrinderProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);
    auto& a = p.apvts;
    using namespace ParamIDs;

    randomButton.setTooltip ("RANDOM: roll a new pattern (pitches, octaves, slides, accents, rests). Everything else stays.");
    randomButton.onClick = [this] { processor.randomizeSteps(); };
    initButton.setTooltip ("INIT: set every control and step back to its default");
    initButton.onClick = [this] { processor.initAll(); };
    stopButton.getProperties().set ("fill", muteCol.toString());
    stopButton.setTooltip ("STOP: silence the sequence, also when LATCH is on (play a key to start again)");
    stopButton.onClick = [this] { processor.panic(); };
    for (auto* b : { &randomButton, &initButton, &stopButton })
        addAndMakeVisible (b);

    // PLAY
    setupPill (onButton, *this, "Sequencer on. Off = the plugin passes notes straight through", playCol);
    setupPill (latchButton, *this, "Latch: the sequence keeps running after you let go of the key. A new key changes the root", playCol);
    setupPill (quantButton, *this, "Quantize: the first step waits for the next grid line of the DAW. Off = starts the moment you press the key", playCol);
    setupPill (thruButton, *this, "Thru: also send the notes you play, next to the sequence", playCol);
    onAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::on, onButton);
    latchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::latch, latchButton);
    quantAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::quant, quantButton);
    thruAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::thru, thruButton);

    // TIMING
    juce::StringArray rates;
    for (int i = 0; i < gr::kRates; ++i) rates.add (gr::rateName (i));
    setupCombo (rateBox, *this, rates, timingCol, "Step length, synced to the DAW tempo");
    rateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, ParamIDs::rate, rateBox);
    orderSwitch = std::make_unique<ChoiceSwitch> (*a.getParameter (ParamIDs::order), juce::StringArray { "FWD", "REV", "PING", "RND" }, timingCol);
    orderSwitch->setTooltip ("Order: forward, reverse, ping-pong or random. Skipped steps are left out");
    addAndMakeVisible (*orderSwitch);
    kLen.setup (*this, a, ParamIDs::length, "Length", timingCol);
    kLen.slider.setTooltip ("Number of steps in the loop (1 to 16)");
    kGate.setup (*this, a, ParamIDs::gate, "Gate", timingCol);
    kGate.slider.setTooltip ("Note length in % of the step, up to legato");
    kSwing.setup (*this, a, ParamIDs::swing, "Swing", timingCol);
    kSwing.slider.setTooltip ("Delays every second step: 50 % = straight, 67 % = triplet feel");
    kTempo.setup (*this, a, ParamIDs::tempo, "Tempo", timingCol);
    kTempo.slider.setTooltip ("Only used when the DAW does not give a tempo (standalone tests)");

    // RANDOM
    kRnd.setup (*this, a, ParamIDs::rnd, "Chance", randomCol);
    kRnd.slider.setTooltip ("How often the random switches change a step while it plays");
    kVelRnd.setup (*this, a, ParamIDs::velRnd, "Vel Rnd", randomCol);
    kVelRnd.slider.setTooltip ("Random velocity variation per note, so it sounds less mechanical");
    setupPill (rndPButton, *this, "Pitch: sometimes plays the pitch of another step", randomCol);
    setupPill (rndOButton, *this, "Octave: sometimes jumps one or two octaves up or down", randomCol);
    setupPill (rndAButton, *this, "Accent: sometimes flips the accent of a step", randomCol);
    rndPAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::rndPitch, rndPButton);
    rndOAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::rndOct, rndOButton);
    rndAAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, ParamIDs::rndAcc, rndAButton);

    // OUTPUT
    juce::StringArray chans;
    for (int i = 1; i <= 16; ++i) chans.add ("CH " + juce::String (i));
    setupCombo (outBox, *this, chans, outCol, "MIDI channel of the notes that come out");
    outAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, ParamIDs::outCh, outBox);
    kVel.setup (*this, a, ParamIDs::vel, "Velocity", outCol);
    kVel.slider.setTooltip ("Velocity of normal steps");
    kAcc.setup (*this, a, ParamIDs::accVel, "Accent", outCol);
    kAcc.slider.setTooltip ("Velocity of steps with ACC");

    for (int i = 0; i < gr::kSteps; ++i)
    {
        cols[(size_t) i] = std::make_unique<StepColumn> (processor, i);
        addAndMakeVisible (*cols[(size_t) i]);
    }

    timerCallback();
    setResizable (true, true);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) W / (double) H);
    setSize (W, H);   // oeffnet immer in 100 % (wie One Shooter, Quad Shooter, Drift Station, Repetitor)
    startTimerHz (30);
}

GrinderEditor::~GrinderEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GrinderEditor::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale (scale));
    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, (float) H, false));
    g.fillAll();

    // Header wie bei One Shooter, Quad Shooter, Drift Station und Repetitor: Logo, Titel 19 pt, "by Dani Koenig · Version"
    {
        const auto header = juce::Rectangle<int> (margin, 6, 400, 40);
        const float x0 = (float) header.getX() + 1.0f, base = (float) header.getY() + 30.0f;
        const float hs[] { 0.55f, 1.0f, 0.4f, 0.75f };
        const juce::Colour cs[] { pitchCol, octCol, slideCol, accCol };
        for (int c = 0; c < 4; ++c)
        {
            g.setColour (cs[c]);
            const float h = 20.0f * hs[c];
            g.fillRoundedRectangle (x0 + (float) c * 6.5f, base - h, 4.5f, h, 1.5f);
        }
        g.setColour (text);
        g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
        g.drawText (GRINDER_INSTRUMENT ? "GRINDER INSTRUMENT" : "GRINDER", header.getX() + 34, header.getY() + 4, 300, 22, juce::Justification::centredLeft);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String::fromUTF8 ("by Dani Koenig  \xc2\xb7  v") + JucePlugin_VersionString,
                    header.getX() + 34, header.getY() + 24, 220, 14, juce::Justification::centredLeft);
    }

    drawCard (g, cardPlay, "PLAY", playCol);
    drawCard (g, cardTiming, "TIMING", timingCol);
    drawCard (g, cardRandom, "RANDOM", randomCol);
    drawCard (g, cardOutput, "OUTPUT", outCol);
    drawCard (g, cardSteps, "STEPS", pitchCol);

    smallLabel (g, "RATE", rateLabel);
    smallLabel (g, "ORDER", orderLabel);

    // Anzeige: gehaltene Taste (Grundton) und klingende Note
    auto readout = [&] (juce::Rectangle<int> r, const juce::String& title, int note, juce::Colour c)
    {
        auto f = r.toFloat();
        g.setColour (inset);
        g.fillRoundedRectangle (f, 7.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (f.reduced (0.5f), 7.0f, 1.0f);
        smallLabel (g, title, r.withTrimmedLeft (9).removeFromTop (16).translated (0, 2));
        g.setColour (note >= 0 ? c : textDim.withAlpha (0.6f));
        g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
        g.drawText (noteName (note), r.withTrimmedTop (14), juce::Justification::centred);
    };
    readout (rootBox, "ROOT", shownRoot, playCol);
    readout (nowBox, "NOW", shownNote, pitchCol.brighter (0.2f));

    // Hinweis in der Step-Karte
    g.setColour (textDim);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText ("Drag the bars to set the pitch (semitones from the key you play)  |  double-click = 0",
                cardSteps.getX() + 100, cardSteps.getY() + 8, cardSteps.getWidth() - 112, 20, juce::Justification::centredRight);
}

void GrinderEditor::resized()
{
    frameOverlay.attach (*this, 1200.0f);
    // Alles wird im Grundraster 1200 x 640 angeordnet und dann proportional skaliert
    scale = juce::jmax (0.3f, (float) getWidth() / (float) W);
    processor.uiScale.store (scale);
    auto r = juce::Rectangle<int> (0, 0, W, H).reduced (margin, 0);
    auto header = r.removeFromTop (headerH);
    randomButton.setBounds (header.removeFromRight (92).withSizeKeepingCentre (92, 30));
    header.removeFromRight (8);
    initButton.setBounds (header.removeFromRight (84).withSizeKeepingCentre (84, 30));
    header.removeFromRight (8);
    stopButton.setBounds (header.removeFromRight (84).withSizeKeepingCentre (84, 30));

    auto top = r.removeFromTop (topH);
    cardPlay   = top.removeFromLeft (232);  top.removeFromLeft (gap);
    cardTiming = top.removeFromLeft (470);  top.removeFromLeft (gap);
    cardRandom = top.removeFromLeft (250);  top.removeFromLeft (gap);
    cardOutput = top;

    // PLAY
    {
        auto c = cardPlay.reduced (12, 0).withTrimmedTop (34);
        auto row1 = c.removeFromTop (26);
        onButton.setBounds (row1.removeFromLeft (100));  row1.removeFromLeft (8);
        latchButton.setBounds (row1.removeFromLeft (100));
        c.removeFromTop (6);
        auto row2 = c.removeFromTop (26);
        quantButton.setBounds (row2.removeFromLeft (100));  row2.removeFromLeft (8);
        thruButton.setBounds (row2.removeFromLeft (100));
        c.removeFromTop (8);
        auto row3 = c.removeFromTop (42);
        rootBox = row3.removeFromLeft (100);  row3.removeFromLeft (8);
        nowBox = row3.removeFromLeft (100);
    }
    // TIMING
    {
        auto c = cardTiming.reduced (12, 0).withTrimmedTop (30);
        auto left = c.removeFromLeft (140);
        rateLabel = left.removeFromTop (14).withTrimmedTop (2);
        rateBox.setBounds (left.removeFromTop (28).reduced (0, 1));
        left.removeFromTop (8);
        orderLabel = left.removeFromTop (14).withTrimmedTop (2);
        orderSwitch->setBounds (left.removeFromTop (28).reduced (0, 1));
        c.removeFromLeft (12);
        Knob::layoutRow (c.withTrimmedBottom (6), { &kLen, &kGate, &kSwing, &kTempo });
    }
    // RANDOM
    {
        auto c = cardRandom.reduced (12, 0).withTrimmedTop (30);
        auto pills = c.removeFromRight (76);
        pills.removeFromTop (6);
        rndPButton.setBounds (pills.removeFromTop (26));  pills.removeFromTop (6);
        rndOButton.setBounds (pills.removeFromTop (26));  pills.removeFromTop (6);
        rndAButton.setBounds (pills.removeFromTop (26));
        c.removeFromRight (6);
        Knob::layoutRow (c.withTrimmedBottom (6), { &kRnd, &kVelRnd });
    }
    // OUTPUT
    {
        outBox.setBounds (juce::Rectangle<int> (cardOutput.getRight() - 12 - 78, cardOutput.getY() + 6, 78, 24));
        auto c = cardOutput.reduced (12, 0).withTrimmedTop (30);
        Knob::layoutRow (c.withTrimmedBottom (6), { &kVel, &kAcc });
    }
    // STEPS
    {
        cardSteps = r.withTrimmedTop (gap).withTrimmedBottom (margin);
        auto c = cardSteps.reduced (10, 0).withTrimmedTop (32).withTrimmedBottom (10);
        const int cw = c.getWidth() / gr::kSteps;
        for (auto& col : cols)
            col->setBounds (c.removeFromLeft (cw));
    }

    for (auto* c : getChildren())
        if (c != &tooltips)
            c->setTransform (juce::AffineTransform::scale (scale));
}

void GrinderEditor::timerCallback()
{
    for (auto& c : cols)
        c->refresh();
    const int root = processor.viewRoot.load(), note = processor.viewNote.load(), stage = processor.viewStage.load();
    if (root != shownRoot || note != shownNote)
    {
        shownRoot = root; shownNote = note;
        repaintArea (cardPlay);
    }
    shownStage = stage;
}
