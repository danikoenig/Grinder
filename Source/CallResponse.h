#pragma once
// Grinder - Bedienteile fuer Call & Response: Vorschau (Call / Response als Mini-Pianoroll)
// und Zieh-Felder, die ein MIDI-File ins Arrangement oder auf eine Spur ziehen.
#include "PluginProcessor.h"
#include "Colours.h"

// Mini-Pianoroll: oben der Call, unten die Antwort
class PhrasePreview : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PhrasePreview (GrinderProcessor& p) : processor (p) { setInterceptsMouseClicks (false, false); }

    void refresh()
    {
        // nur neu rechnen, wenn sich etwas geaendert hat
        juce::int64 h = processor.crSeed.load() * 1000003 + processor.exportRoot() * 131 + processor.callBars() * 7 + processor.beatsPerBar();
        for (auto* prm : processor.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                h = h * 31 + (juce::int64) std::lround (rp->getValue() * 1000.0f);
        const int ph = processor.apvts.getRawParameterValue (ParamIDs::crLive)->load() > 0.5f ? processor.livePhase.load() : -1;
        if (h != hash)
        {
            hash = h;
            processor.renderNotes (GrinderProcessor::exportCall, callNotes, total);
            processor.renderNotes (GrinderProcessor::exportResponse, respNotes, total);
            repaint();
        }
        if (ph != phase) { phase = ph; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace GrColours;
        auto r = getLocalBounds().toFloat();
        g.setColour (inset);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        if (total <= 0.0) return;

        // gemeinsamer Tonbereich, damit man die Lage vergleichen kann
        int lo = 127, hi = 0;
        for (auto* v : { &callNotes, &respNotes })
            for (auto& n : *v) { lo = juce::jmin (lo, n.note); hi = juce::jmax (hi, n.note); }
        if (lo > hi) { lo = 60; hi = 72; }
        if (hi - lo < 12) { const int c = (lo + hi) / 2; lo = c - 6; hi = c + 6; }

        auto inner = r.reduced (6.0f, 5.0f);
        const float half = inner.getWidth() * 0.5f;
        // Haelfte 1 = Call, Haelfte 2 = Response (wie im Arrangement)
        for (int side = 0; side < 2; ++side)
        {
            auto area = juce::Rectangle<float> (inner.getX() + half * (float) side, inner.getY(), half, inner.getHeight());
            const bool active = phase == side;
            const auto col = side == 0 ? pitchCol : slideCol;
            if (active)
            {
                g.setColour (col.withAlpha (0.12f));
                g.fillRoundedRectangle (area.reduced (1.0f, 0.0f), 4.0f);
            }
            g.setColour (col.withAlpha (0.85f));
            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            g.drawText (side == 0 ? "CALL" : "RESPONSE", area.removeFromTop (11.0f).withTrimmedLeft (3.0f), juce::Justification::centredLeft);
        }
        g.setColour (cardBorder);
        g.fillRect (inner.getX() + half - 0.5f, inner.getY(), 1.0f, inner.getHeight());

        auto roll = inner.withTrimmedTop (12.0f);
        const float rowH = roll.getHeight() / (float) (hi - lo + 1);
        auto drawNotes = [&] (const std::vector<gr::PNote>& v, juce::Colour c)
        {
            g.setColour (c);
            for (auto& n : v)
            {
                const float x = roll.getX() + (float) (n.start / total) * roll.getWidth();
                const float w = juce::jmax (1.5f, (float) (n.len / total) * roll.getWidth() - 0.5f);
                const float y = roll.getBottom() - (float) (n.note - lo + 1) * rowH;
                g.fillRoundedRectangle (x, y, w, juce::jmax (1.5f, rowH - 0.5f), 1.0f);
            }
        };
        drawNotes (callNotes, GrColours::pitchCol);
        drawNotes (respNotes, GrColours::slideCol);
    }

private:
    GrinderProcessor& processor;
    std::vector<gr::PNote> callNotes, respNotes;
    double total = 0.0;
    juce::int64 hash = -1;
    int phase = -2;
};

// Zieh-Feld: beim Ziehen wird ein MIDI-File geschrieben und als Datei uebergeben
class DragTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragTile (GrinderProcessor& p, GrinderProcessor::ExportKind k, juce::String title, juce::Colour c)
        : processor (p), kind (k), name (std::move (title)), colour (c)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace GrColours;
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (hover ? colour.withAlpha (0.22f) : inset);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (hover ? colour : cardBorder.brighter (0.2f));
        g.drawRoundedRectangle (r, 7.0f, hover ? 1.5f : 1.0f);

        // Symbol: kleine MIDI-Noten
        auto icon = r.withSizeKeepingCentre (26.0f, 16.0f).withY (r.getY() + 10.0f);
        g.setColour (colour);
        const float ys[] { 10.0f, 4.0f, 7.0f, 1.0f };
        for (int i = 0; i < 4; ++i)
            g.fillRoundedRectangle (icon.getX() + (float) i * 7.0f, icon.getY() + ys[i], 5.0f, 4.0f, 1.0f);

        g.setColour (text);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (name, r.withTrimmedTop (30.0f).withHeight (14.0f), juce::Justification::centred);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
        g.drawText ("DRAG .MID", r.withTrimmedTop (45.0f).withHeight (12.0f), juce::Justification::centred);
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { started = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (started || e.getDistanceFromDragStart() < 4)
            return;
        started = true;
        const auto f = processor.writeMidiFile (kind);
        if (f.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }

private:
    GrinderProcessor& processor;
    GrinderProcessor::ExportKind kind;
    juce::String name;
    juce::Colour colour;
    bool hover = false, started = false;
};
