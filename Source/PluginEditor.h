#pragma once

#include "PluginProcessor.h"
#include "FrameOverlay.h"
#include "Look.h"
#include "Knob.h"
#include "Widgets.h"
#include "CallResponse.h"

class GrinderEditor : public juce::AudioProcessorEditor, private juce::Timer
{
    FrameOverlay frameOverlay;

public:
    explicit GrinderEditor (GrinderProcessor&);
    ~GrinderEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void timerCallback() override;   // oeffentlich, damit tests/GuiSnapshot.cpp es aufrufen kann

private:
    void repaintArea (juce::Rectangle<int> r) { repaint (r.toFloat().transformedBy (juce::AffineTransform::scale (scale)).getSmallestIntegerContainer().expanded (2)); }

    friend struct ReelAccess;   // nur fuer tests/ReelRender.cpp
    GrinderProcessor& processor;
    GrLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };
    float scale = 1.0f;

    juce::TextButton randomButton { "RANDOM" }, initButton { "INIT" }, stopButton { "STOP" };

    // PLAY
    juce::ToggleButton onButton { "SEQ ON" }, latchButton { "LATCH" }, quantButton { "QUANTIZE" }, thruButton { "THRU" };
    // TIMING
    juce::ComboBox rateBox;
    std::unique_ptr<ChoiceSwitch> orderSwitch;
    Knob kLen, kGate, kSwing, kTempo;
    // RANDOM
    Knob kRnd, kVelRnd;
    juce::ToggleButton rndPButton { "PITCH" }, rndOButton { "OCT" }, rndAButton { "ACC" };
    // OUTPUT
    juce::ComboBox outBox;
    Knob kVel, kAcc;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, latchAtt, quantAtt, thruAtt, rndPAtt, rndOAtt, rndAAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt, outAtt;

    std::array<std::unique_ptr<StepColumn>, gr::kSteps> cols;

    // CALL & RESPONSE
    std::unique_ptr<ChoiceSwitch> barsSwitch, modeSwitch;
    Knob kTension;
    juce::TextButton newButton { "NEW" };
    juce::ToggleButton liveButton { "LIVE" };
    juce::ToggleButton linkButton { "LINK" };
    juce::ComboBox accCcBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> accCcAtt;
    juce::Rectangle<int> linkStatus, accCcLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAtt;
    juce::String linkText;
    bool followerView = false;
    void updateLinkView();
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> liveAtt;

    PhrasePreview preview { processor };
    DragTile seqTile  { processor, GrinderProcessor::exportSeq, "SEQ", GrColours::octCol };
    DragTile callTile { processor, GrinderProcessor::exportCall, "CALL", GrColours::pitchCol };
    DragTile respTile { processor, GrinderProcessor::exportResponse, "RESPONSE", GrColours::slideCol };
    juce::Rectangle<int> cardCR, barsLabel, modeLabel;

    juce::Rectangle<int> cardPlay, cardTiming, cardRandom, cardOutput, cardSteps;
    juce::Rectangle<int> rootBox, nowBox, rateLabel, orderLabel;
    int shownStage = -2, shownRoot = -2, shownNote = -2, shownExportRoot = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrinderEditor)
};
