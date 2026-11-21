#pragma once
#include <juce_graphics/juce_graphics.h>

namespace GrColours
{
    const juce::Colour bgTop         { 0xff17181c };
    const juce::Colour bgBottom      { 0xff0f1013 };
    const juce::Colour card          { 0xff1d1f24 };
    const juce::Colour cardBorder    { 0xff2b2e35 };
    const juce::Colour inset         { 0xff121317 };
    const juce::Colour accent        { 0xffff7a2f };   // Orange (Familienfarbe)
    const juce::Colour accent2       { 0xffffb347 };   // Amber
    const juce::Colour clip          { 0xffff4d5e };   // Clipper = Rot
    const juce::Colour delayCol      { 0xff4dd0e1 };   // Delay = Tuerkis
    const juce::Colour reverbCol     { 0xff9fa8da };   // Reverb = Lavendel
    const juce::Colour env           { 0xffffd54f };   // Amp Envelope = Gelb
    const juce::Colour text          { 0xffeceef2 };
    const juce::Colour textDim       { 0xff7d828c };
    const juce::Colour knobTrack     { 0xff2c2f36 };
    const juce::Colour knobBody      { 0xff26282e };

    // Schritt-Farben: Pitch (Orange), Oktave (Tuerkis), Slide (Lavendel), Accent (Gelb), Mute (Rot)
    const juce::Colour pitchCol      { 0xffff7a2f };
    const juce::Colour octCol        { 0xff4dd0e1 };
    const juce::Colour slideCol      { 0xffb388ff };
    const juce::Colour accCol        { 0xffffd54f };
    const juce::Colour muteCol       { 0xffff4d5e };
}
