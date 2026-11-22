#pragma once

#include "PluginProcessor.h"
#include "Colours.h"

// Segment-Schalter (z.B. FWD | REV | PING | RND), an einen Choice-Parameter gebunden
class ChoiceSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceSwitch (juce::RangedAudioParameter& prm, juce::StringArray labelsIn, juce::Colour c)
        : labels (std::move (labelsIn)), colour (c),
          att (prm, [this] (float v) { selected = juce::roundToInt (v); repaint(); })
    {
        att.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace GrColours;
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (inset);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        const int n = labels.size();
        const float w = r.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            auto seg = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f);
            const bool on = i == selected;
            if (on)
            {
                g.setColour (colour.withAlpha (0.9f));
                g.fillRoundedRectangle (seg, 4.0f);
            }
            else if (i == hover)
            {
                g.setColour (cardBorder);
                g.fillRoundedRectangle (seg, 4.0f);
            }
            g.setColour (on ? bgBottom : textDim);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawFittedText (labels[i], seg.toNearestInt(), juce::Justification::centred, 1, 0.6f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, labels.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) labels.size()));
        att.setValueAsCompleteGesture ((float) i);
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = (int) ((float) e.x / (float) getWidth() * (float) labels.size());
        if (h != hover) { hover = h; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    juce::StringArray labels;
    juce::Colour colour;
    int selected = 0, hover = -1;
    juce::ParameterAttachment att;
};

struct ReelAccess;   // nur fuer tests/ReelRender.cpp (Layout-Daten fuer das Reel)

// Eine Spalte des Sequencers: Lauf-LED, Pitch-Balken (+-24 Halbtoene), Oktave, Slide, Accent, Step-Modus
class StepColumn : public juce::Component, public juce::TooltipClient
{
    friend struct ReelAccess;
public:
    StepColumn (GrinderProcessor& p, int index)
        : proc (p), idx (index)
    {
        auto& a = p.apvts;
        pPitch = a.getParameter (ParamIDs::pitch (idx));
        pOct   = a.getParameter (ParamIDs::oct (idx));
        pSlide = a.getParameter (ParamIDs::slide (idx));
        pAcc   = a.getParameter (ParamIDs::acc (idx));
        pMode  = a.getParameter (ParamIDs::mode (idx));
        aPitch = a.getRawParameterValue (ParamIDs::pitch (idx));
        aOct   = a.getRawParameterValue (ParamIDs::oct (idx));
        aSlide = a.getRawParameterValue (ParamIDs::slide (idx));
        aAcc   = a.getRawParameterValue (ParamIDs::acc (idx));
        aMode  = a.getRawParameterValue (ParamIDs::mode (idx));
        aLen   = a.getRawParameterValue (ParamIDs::length);
        setRepaintsOnMouseActivity (false);
    }

    // Vom Timer: nur neu zeichnen, wenn sich etwas geaendert hat
    void refresh()
    {
        const int stage = proc.viewStage.load();
        const State s { (int) std::lround (aPitch->load()), (int) std::lround (aOct->load()), aSlide->load() > 0.5f,
                        aAcc->load() > 0.5f, (int) std::lround (aMode->load()), (int) std::lround (aLen->load()), stage == idx };
        if (! (s == shown)) { shown = s; repaint(); }
    }

    void resized() override
    {
        auto r = getLocalBounds().toFloat().reduced (3.0f, 3.0f);
        rNum = r.removeFromTop (22.0f);
        r.removeFromTop (2.0f);
        rMode = r.removeFromBottom (24.0f);  r.removeFromBottom (4.0f);
        rAcc = r.removeFromBottom (22.0f);   r.removeFromBottom (4.0f);
        rSlide = r.removeFromBottom (22.0f); r.removeFromBottom (4.0f);
        rOct = r.removeFromBottom (22.0f);   r.removeFromBottom (6.0f);
        rVal = r.removeFromTop (18.0f);
        rTrack = r.reduced (0.0f, 4.0f);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace GrColours;
        refreshCache();
        const bool beyond = shown.idx >= shown.len;      // ausserhalb der Length
        const bool muted = shown.mode != 0;
        const bool cur = shown.current;
        auto full = getLocalBounds().toFloat().reduced (1.5f, 0.0f);

        // Hintergrund: Viergruppen leicht abgesetzt, laufender Step leuchtet
        const bool group = ((idx / 4) % 2) == 0;
        g.setColour (cur ? pitchCol.withAlpha (0.13f) : (group ? juce::Colour (0xff22252b) : juce::Colour (0xff1b1d22)));
        g.fillRoundedRectangle (full, 8.0f);
        g.setColour (cur ? pitchCol.withAlpha (0.9f) : cardBorder.withAlpha (0.6f));
        g.drawRoundedRectangle (full.reduced (0.5f), 8.0f, cur ? 1.5f : 1.0f);

        const float dim = beyond ? 0.30f : (muted ? 0.45f : 1.0f);
        g.beginTransparencyLayer (dim);

        // Nummer und Lauf-LED
        g.setColour (cur ? text : (idx % 4 == 0 ? text.withAlpha (0.85f) : textDim));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (idx + 1), rNum.withTrimmedLeft (5.0f), juce::Justification::centredLeft);
        const auto led = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ rNum.getRight() - 9.0f, rNum.getCentreY() });
        if (cur)
        {
            g.setColour (pitchCol.withAlpha (0.35f));
            g.fillEllipse (led.expanded (3.5f));
        }
        g.setColour (cur ? pitchCol : juce::Colour (0xff3a2e22));
        g.fillEllipse (led);

        // Pitch-Wert
        g.setColour (shown.pitch != 0 ? pitchCol : textDim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ((shown.pitch > 0 ? "+" : "") + juce::String (shown.pitch), rVal, juce::Justification::centred);

        // Pitch-Balken: Null in der Mitte, oben +24, unten -24
        const float slotW = 26.0f;
        auto slot = juce::Rectangle<float> (slotW, rTrack.getHeight()).withCentre (rTrack.getCentre());
        g.setColour (inset);
        g.fillRoundedRectangle (slot, 6.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (slot.reduced (0.5f), 6.0f, 1.0f);

        auto yOf = [&] (float v) { return slot.getY() + 6.0f + (24.0f - v) / 48.0f * (slot.getHeight() - 12.0f); };
        g.setFont (juce::FontOptions (8.5f));
        for (int t : { 24, 12, 0, -12, -24 })
        {
            const float y = yOf ((float) t);
            g.setColour (t == 0 ? text.withAlpha (0.55f) : cardBorder.brighter (0.2f));
            g.fillRect (slot.getX() - 5.0f, y - 0.5f, 5.0f, 1.0f);
            g.fillRect (slot.getRight(), y - 0.5f, 5.0f, 1.0f);
            if (t == 0 || t == 12 || t == -12)
            {
                g.setColour (textDim.withAlpha (0.8f));
                g.drawText (t == 0 ? "0" : (t > 0 ? "+12" : "-12"), juce::Rectangle<float> (slot.getX() - 24.0f, y - 6.0f, 18.0f, 12.0f), juce::Justification::centredRight);
            }
        }
        const float y0 = yOf (0.0f), yv = yOf ((float) shown.pitch);
        if (shown.pitch != 0)
        {
            auto bar = juce::Rectangle<float>::leftTopRightBottom (slot.getX() + 4.0f, juce::jmin (y0, yv), slot.getRight() - 4.0f, juce::jmax (y0, yv));
            g.setGradientFill (juce::ColourGradient (pitchCol.withAlpha (0.35f), 0.0f, y0, pitchCol, 0.0f, yv, false));
            g.fillRoundedRectangle (bar, 3.0f);
        }
        auto cap = juce::Rectangle<float> (slotW + 8.0f, 7.0f).withCentre ({ slot.getCentreX(), yv });
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (cap.translated (0.0f, 1.5f), 3.0f);
        g.setColour (cur || dragging == 1 ? pitchCol.brighter (0.3f) : text);
        g.fillRoundedRectangle (cap, 3.0f);

        // Buttons
        const juce::String octText = shown.oct == 0 ? "OCT" : ((shown.oct > 0 ? "+" : "-") + juce::String (std::abs (shown.oct)) + " OCT");
        drawButton (g, rOct, octText, octCol, shown.oct != 0);
        drawButton (g, rSlide, "SLIDE", slideCol, shown.slide);
        drawButton (g, rAcc, "ACC", accCol, shown.acc);
        if (shown.mode == 0)      drawButton (g, rMode, "ON", pitchCol, false, true);
        else if (shown.mode == 1) drawButton (g, rMode, "MUTE", muteCol, true);
        else                      drawButton (g, rMode, "SKIP", textDim, true);
        g.endTransparencyLayer();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (rFaderHit().contains (p))
        {
            dragging = 1;
            pPitch->beginChangeGesture();
            setFromY (p.y);
        }
        else if (rOct.contains (p))   { const int d = e.mods.isRightButtonDown() ? -1 : 1; setPlain (pOct, (float) (((shown.oct + 2 + d + 5) % 5) - 2)); }   // 0,+1,+2,-2,-1 (Rechtsklick rueckwaerts)
        else if (rSlide.contains (p)) setPlain (pSlide, shown.slide ? 0.0f : 1.0f);
        else if (rAcc.contains (p))   setPlain (pAcc, shown.acc ? 0.0f : 1.0f);
        else if (rMode.contains (p))  setPlain (pMode, (float) ((shown.mode + (e.mods.isRightButtonDown() ? 2 : 1)) % 3));
    }

    void mouseDrag (const juce::MouseEvent& e) override { if (dragging == 1) setFromY (e.position.y); }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging == 1) { pPitch->endChangeGesture(); dragging = 0; repaint(); }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (rFaderHit().contains (e.position)) setPlain (pPitch, 0.0f);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (rFaderHit().contains (e.position) && std::abs (w.deltaY) > 0.0001f)
            setPlain (pPitch, (float) juce::jlimit (-24, 24, shown.pitch + (w.deltaY > 0 ? 1 : -1)));
    }

    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative().toFloat();
        if (rFaderHit().contains (p)) return "Pitch in semitones from the key you play. Drag, mouse wheel = 1 semitone, double-click = 0";
        if (rOct.contains (p))   return "Octave shift for this step: click steps through 0, +1, +2, -2, -1 (right-click goes back)";
        if (rSlide.contains (p)) return "Slide: this note glides into the next one (overlapping notes, legato)";
        if (rAcc.contains (p))   return "Accent: plays with the accent velocity";
        if (rMode.contains (p))  return "ON plays, MUTE is a rest, SKIP leaves the step out of the sequence (right-click goes back)";
        return {};
    }

private:
    struct State
    {
        int pitch = 0, oct = 0; bool slide = false, acc = false; int mode = 0, len = 16; bool current = false; int idx = 0;
        bool operator== (const State& o) const { return pitch == o.pitch && oct == o.oct && slide == o.slide && acc == o.acc && mode == o.mode && len == o.len && current == o.current; }
    };

    void refreshCache()
    {
        shown = { (int) std::lround (aPitch->load()), (int) std::lround (aOct->load()), aSlide->load() > 0.5f, aAcc->load() > 0.5f,
                  (int) std::lround (aMode->load()), (int) std::lround (aLen->load()), proc.viewStage.load() == idx, idx };
    }

    juce::Rectangle<float> rFaderHit() const { return rVal.getUnion (rTrack).expanded (6.0f, 0.0f); }

    void setFromY (float y)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (y - (rTrack.getY() + 6.0f)) / (rTrack.getHeight() - 12.0f));
        setPlainNoGesture (pPitch, (float) juce::roundToInt (24.0f - t * 48.0f));
    }

    static void setPlain (juce::RangedAudioParameter* p, float plain)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
    static void setPlainNoGesture (juce::RangedAudioParameter* p, float plain) { p->setValueNotifyingHost (p->convertTo0to1 (plain)); }

    static void drawButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, juce::Colour c, bool on, bool soft = false)
    {
        using namespace GrColours;
        g.setColour (on ? c : inset);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? c : (soft ? cardBorder.brighter (0.25f) : c.withAlpha (0.35f)));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (on ? bgBottom : (soft ? text.withAlpha (0.8f) : textDim));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawFittedText (t, r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    GrinderProcessor& proc;
    int idx;
    juce::RangedAudioParameter *pPitch, *pOct, *pSlide, *pAcc, *pMode;
    std::atomic<float> *aPitch, *aOct, *aSlide, *aAcc, *aMode, *aLen;
    juce::Rectangle<float> rNum, rVal, rTrack, rOct, rSlide, rAcc, rMode;
    State shown;
    int dragging = 0;
};
