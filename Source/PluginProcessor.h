#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>
#include "SeqCore.h"
#include "Phrase.h"
#include "LinkHub.h"

namespace ParamIDs
{
    inline const juce::String on      { "on" };
    inline const juce::String latch   { "latch" };
    inline const juce::String quant   { "quant" };
    inline const juce::String thru    { "thru" };
    inline const juce::String rate    { "rate" };
    inline const juce::String length  { "len" };
    inline const juce::String gate    { "gate" };
    inline const juce::String order   { "order" };
    inline const juce::String rnd     { "rnd" };
    inline const juce::String rndPitch{ "rndp" };
    inline const juce::String rndOct  { "rndo" };
    inline const juce::String rndAcc  { "rnda" };
    inline const juce::String velRnd  { "velrnd" };
    inline const juce::String swing   { "swing" };
    inline const juce::String vel     { "vel" };
    inline const juce::String accVel  { "accvel" };
    inline const juce::String outCh   { "outch" };
    inline const juce::String tempo   { "tempo" };
    // Call & Response
    inline const juce::String crBars    { "crbars" };
    inline const juce::String crMode    { "crmode" };
    inline const juce::String crTension { "crtension" };
    inline const juce::String crLive    { "crlive" };
    inline const juce::String crCh      { "crch" };   // nicht mehr in der Oberflaeche (Antwort = gleicher Kanal)
    inline const juce::String crLink    { "crlink" };
    inline const juce::String accCC     { "acccc" };

    inline juce::String pitch (int i) { return "p"  + juce::String (i + 1); }
    inline juce::String oct   (int i) { return "o"  + juce::String (i + 1); }
    inline juce::String slide (int i) { return "sl" + juce::String (i + 1); }
    inline juce::String acc   (int i) { return "ac" + juce::String (i + 1); }
    inline juce::String mode  (int i) { return "m"  + juce::String (i + 1); }
}

inline const juce::StringArray noteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline juce::String noteName (int midi) { return midi < 0 ? juce::String ("-") : noteNames[midi % 12] + juce::String (midi / 12 - 2); }   // C3 = 60 (Bitwig / Ableton)

class GrinderProcessor : public juce::AudioProcessor
{
public:
    GrinderProcessor();
    ~GrinderProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet().isDisabled() || l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

   #ifndef GRINDER_INSTRUMENT
    #define GRINDER_INSTRUMENT 0
   #endif
    const juce::String getName() const override { return GRINDER_INSTRUMENT ? "Grinder Instrument" : "Grinder"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return ! GRINDER_INSTRUMENT; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Bedienung aus dem GUI
    void panic()       { panicFlag.store (true); }   // alles stumm, Sequenz stoppen
    void initAll();                                  // INIT: alle Regler und Steps auf Grundstellung
    void randomizeSteps();                           // RANDOM: neue Pitches, Slides, Accents

    // Call & Response / MIDI-Export
    enum ExportKind { exportSeq = 0, exportCall = 1, exportResponse = 2 };
    void newVariation()      { crSeed.fetch_add (1); }   // NEW: andere Antwort wuerfeln
    gr::Settings currentSettings() const;                // Sequenz wie eingestellt
    gr::Settings responseSettings() const;               // Antwort darauf
    int callBars() const;                                // 1, 2, 4 oder 8 Takte
    int exportRoot() const   { return lastRoot.load(); }
    int beatsPerBar() const  { return juce::jmax (1, barBeats.load()); }
    // Noten fuer die Vorschau / das MIDI-File (Beats ab Takt 1)
    void renderNotes (ExportKind kind, std::vector<gr::PNote>& out, double& totalBeats) const;
    juce::File writeMidiFile (ExportKind kind) const;    // schreibt eine .mid-Datei (temporaer) und gibt sie zurueck
    std::atomic<int> crSeed { 1 };
    std::atomic<int> livePhase { 0 };                    // 0 = Call spielt, 1 = Response spielt (nur mit LIVE)

    // LINK
    int linkNumber() const        { return linkId; }      // GRINDER 1, 2, ...
    int linkedLeader() const      { return shownLeader.load(); }
    bool hasLinkedFollower() const { return followerConnected.load(); }
    int leaderChoices() const     { return linkHub->leaderCount (linkId); }
    void nextLeader()             { wantLeader.store (linkHub->nextLeader (linkId, shownLeader.load())); }

    std::atomic<float> uiScale { 1.0f };             // Fenstergroesse (im Projekt gespeichert)

    // Anzeige (vom GUI gelesen)
    std::atomic<int> viewStage { -1 };               // laufender Step, -1 = steht
    std::atomic<int> viewRoot { -1 };                // Grundton (gehaltene Taste)
    std::atomic<int> viewNote { -1 };                // klingende Note
    std::atomic<int> viewFlash { 0 };                // zaehlt bei jedem Step hoch

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void readSettings();
    void readInto (gr::Settings& s) const;
    std::atomic<int> lastRoot { 60 }, barBeats { 4 };
    std::atomic<double> lastBpm { 120.0 };
    gr::Settings respSettings;
    void runCore (const gr::Settings& s, const gr::Clock& clk, int from, int num, int channel);
    int curChannel = 1;
    juce::SharedResourcePointer<gr::LinkHub> linkHub;
    int linkId = -1;
    gr::LinkData linkData;
    std::atomic<int> wantLeader { 0 }, shownLeader { 0 }, linkedBars { 1 };
    std::atomic<bool> followerConnected { false };
    int accCcNumber = 0;
    void flushOffs (juce::MidiBuffer& out, int ch);
    static gr::Settings muted (const gr::Settings& s);
    void runAlternating (const gr::Settings& callS, const gr::Settings& respS, int callCh, int respCh,
                         double cycle, const gr::Clock& clk, double beat0, double spb, int n);
    juce::MidiBuffer* pendingOut = nullptr;
    int pendingStarts = 0;
    std::vector<gr::NoteIn> subIn;

    gr::Core core;
    gr::Settings settings;
    std::vector<gr::NoteIn> inEvents;
    std::vector<gr::NoteOut> outEvents;
    std::atomic<bool> panicFlag { false };
    double sr = 44100.0;
    std::array<int, 128> noteCh {};   // MIDI-Kanal je klingender Note (Kanalwechsel waehrend einer Note haengt nichts)

    struct Raw
    {
        std::atomic<float> *on, *latch, *quant, *thru, *rate, *len, *gate, *order, *rnd, *rndP, *rndO, *rndA, *velRnd, *swing, *vel, *acc, *outCh, *tempo;
        std::atomic<float> *crBars, *crMode, *crTension, *crLive, *crCh, *crLink, *accCC;
        std::array<std::atomic<float>*, gr::kSteps> pitch, oct, slide, accent, mode;
    } raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrinderProcessor)
};
