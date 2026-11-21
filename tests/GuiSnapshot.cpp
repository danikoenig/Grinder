// Lokaler Test: Prozessor + Editor erzeugen, MIDI durchrechnen, Oberflaeche als PNG speichern.
//   cmake -B build-snap -DGRINDER_TEST_SRC=tests/GuiSnapshot.cpp -DGRINDER_NO_CLAP=ON && cmake --build build-snap --target GrinderTest
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
using namespace juce;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL line %d: %s  ", __LINE__, #c); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const String outPng = argc > 1 ? argv[1] : "/tmp/grinder_gui.png";
    constexpr double sr = 48000.0;

    GrinderProcessor p;
    p.setPlayConfigDetails (0, GRINDER_INSTRUMENT ? 2 : 0, sr, 512);
    p.prepareToPlay (sr, 512);
    auto set = [&] (const String& id, float v)
    {
        if (auto* a = p.apvts.getParameter (id)) a->setValueNotifyingHost (a->convertTo0to1 (v));
        else { std::printf ("unknown parameter %s\n", id.toRawUTF8()); ++fails; }
    };

    // Beispiel-Pattern (Acid-Bassline)
    const int pitch[16] = { 0, 0, 12, 0, 3, 0, 7, 0, 0, 10, 0, 12, 5, 0, 7, -5 };
    for (int i = 0; i < 16; ++i)
    {
        set (ParamIDs::pitch (i), (float) pitch[i]);
        set (ParamIDs::acc (i), (i == 0 || i == 4 || i == 9 || i == 12) ? 1.0f : 0.0f);
        set (ParamIDs::slide (i), (i == 2 || i == 6 || i == 13) ? 1.0f : 0.0f);
    }
    set (ParamIDs::oct (3), 1); set (ParamIDs::oct (14), -1); set (ParamIDs::mode (7), 1); set (ParamIDs::mode (10), 2);
    set (ParamIDs::length, 14); set (ParamIDs::swing, 0.58f); set (ParamIDs::rndPitch, 1); set (ParamIDs::latch, 1);

    // MIDI: Taste C2 gedrueckt, Sequenz muss als Noten herauskommen
    AudioBuffer<float> buf (GRINDER_INSTRUMENT ? 2 : 0, 512);
    MidiBuffer midi;
    int ons = 0, offs = 0, firstNote = -1;
    for (int b = 0; b < 200; ++b)
    {
        midi.clear();
        if (b == 3) midi.addEvent (MidiMessage::noteOn (1, 36, (uint8) 100), 10);
        p.processBlock (buf, midi);
        for (const auto m : midi)
        {
            if (m.getMessage().isNoteOn()) { ++ons; if (firstNote < 0) firstNote = m.getMessage().getNoteNumber(); }
            if (m.getMessage().isNoteOff()) ++offs;
        }
    }
    std::printf ("notes on %d off %d, first note %d, stage %d, root %d\n", ons, offs, firstNote, p.viewStage.load(), p.viewRoot.load());
    CHECK (ons > 10, "expected a running sequence, got %d note-ons", ons);
    CHECK (std::abs (ons - offs) <= 1, "note-on/off mismatch %d / %d", ons, offs);
    CHECK (p.viewRoot.load() == 36, "root %d", p.viewRoot.load());

    // Panic stoppt alles
    p.panic();
    midi.clear(); p.processBlock (buf, midi);
    CHECK (p.viewStage.load() == -1, "still running after panic");

    // Sequencer aus: Noten laufen durch
    set (ParamIDs::on, 0);
    midi.clear(); midi.addEvent (MidiMessage::noteOn (1, 50, (uint8) 90), 5);
    p.processBlock (buf, midi);
    int passed = 0; for (const auto m : midi) if (m.getMessage().isNoteOn() && m.getMessage().getNoteNumber() == 50) ++passed;
    CHECK (passed == 1, "bypass lost the note");
    set (ParamIDs::on, 1);

    // Zustand speichern und laden
    MemoryBlock mb; p.getStateInformation (mb);
    GrinderProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK ((int) q.apvts.getRawParameterValue (ParamIDs::pitch (6))->load() == 7, "state not restored");

    // Oberflaeche: laufender Step leuchtet
    set (ParamIDs::latch, 1);
    midi.clear(); midi.addEvent (MidiMessage::noteOn (1, 36, (uint8) 100), 0);
    for (int b = 0; b < 30; ++b) { p.processBlock (buf, midi); midi.clear(); }
    {
        GrinderEditor ed (p);
        ed.setBounds (0, 0, 1200, 640);
        ed.timerCallback();
        auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
        File f (outPng);
        f.deleteFile();
        FileOutputStream os (f);
        PNGImageFormat png;
        png.writeImageToStream (img, os);
        std::printf ("snapshot %s (%dx%d)\n", outPng.toRawUTF8(), img.getWidth(), img.getHeight());
    }
    std::printf (fails ? "FAILED (%d)\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
