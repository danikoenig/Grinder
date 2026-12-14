#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

using APVTS = juce::AudioProcessorValueTreeState;

GrinderProcessor::~GrinderProcessor()
{
    linkHub->leave (linkId);
}

GrinderProcessor::GrinderProcessor()
#if GRINDER_INSTRUMENT
    // Ableton-Variante: Instrument mit (stillem) Stereo-Ausgang und MIDI-Ausgang
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
#else
    : AudioProcessor (BusesProperties()),
#endif
      apvts (*this, nullptr, "Grinder", createLayout())
{
    using namespace ParamIDs;
    auto r = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    raw.on = r (on); raw.latch = r (latch); raw.quant = r (quant); raw.thru = r (thru); raw.rate = r (rate);
    raw.len = r (length); raw.gate = r (gate); raw.order = r (order); raw.rnd = r (rnd);
    raw.rndP = r (rndPitch); raw.rndO = r (rndOct); raw.rndA = r (rndAcc); raw.velRnd = r (velRnd);
    raw.swing = r (swing); raw.vel = r (vel); raw.acc = r (accVel); raw.outCh = r (outCh); raw.tempo = r (tempo);
    raw.crBars = r (crBars); raw.crMode = r (crMode); raw.crTension = r (crTension); raw.crLive = r (crLive); raw.crCh = r (crCh);
    raw.crLink = r (crLink); raw.accCC = r (accCC);
    for (int i = 0; i < gr::kSteps; ++i)
    {
        raw.pitch[(size_t) i] = r (pitch (i)); raw.oct[(size_t) i] = r (oct (i)); raw.slide[(size_t) i] = r (slide (i));
        raw.accent[(size_t) i] = r (acc (i));  raw.mode[(size_t) i] = r (mode (i));
    }
    core.reset();
    inEvents.reserve (512);
    outEvents.reserve (512);
    linkId = linkHub->join();
}

APVTS::ParameterLayout GrinderProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    using namespace ParamIDs;
    auto id = [] (const juce::String& s) { return juce::ParameterID { s, 1 }; };
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });

    l.add (std::make_unique<juce::AudioParameterBool> (id (on), "Sequencer On", true));
    l.add (std::make_unique<juce::AudioParameterBool> (id (latch), "Latch", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id (quant), "Quantize Start", true));
    l.add (std::make_unique<juce::AudioParameterBool> (id (thru), "Thru", false));

    juce::StringArray rates;
    for (int i = 0; i < gr::kRates; ++i) rates.add (gr::rateName (i));
    l.add (std::make_unique<juce::AudioParameterChoice> (id (rate), "Rate", rates, gr::kDefaultRate));
    l.add (std::make_unique<juce::AudioParameterInt> (id (length), "Length", 1, gr::kSteps, gr::kSteps));
    l.add (std::make_unique<juce::AudioParameterFloat> (id (gate), "Gate Length", juce::NormalisableRange<float> (0.05f, 1.0f, 0.01f), 0.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v >= 0.995f ? juce::String ("LEGATO") : juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    l.add (std::make_unique<juce::AudioParameterChoice> (id (order), "Order", juce::StringArray { "FWD", "REV", "PING", "RND" }, 0));
    l.add (std::make_unique<juce::AudioParameterFloat> (id (swing), "Swing", juce::NormalisableRange<float> (0.5f, 0.75f, 0.005f), 0.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.505f ? juce::String ("OFF") : juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));

    l.add (std::make_unique<juce::AudioParameterFloat> (id (rnd), "Random Amount", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f, pct));
    l.add (std::make_unique<juce::AudioParameterBool> (id (rndPitch), "Random Pitch", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id (rndOct), "Random Octave", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id (rndAcc), "Random Accent", false));
    l.add (std::make_unique<juce::AudioParameterFloat> (id (velRnd), "Random Velocity", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.005f ? juce::String ("OFF") : juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));

    l.add (std::make_unique<juce::AudioParameterInt> (id (vel), "Velocity", 1, 127, 70));
    l.add (std::make_unique<juce::AudioParameterInt> (id (accVel), "Accent Velocity", 1, 127, 127));
    juce::StringArray outChoices;
    for (int i = 1; i <= 16; ++i) outChoices.add ("CH " + juce::String (i));
    l.add (std::make_unique<juce::AudioParameterChoice> (id (outCh), "MIDI Out Channel", outChoices, 0));
    l.add (std::make_unique<juce::AudioParameterFloat> (id (tempo), "Tempo (no host)", juce::NormalisableRange<float> (40.0f, 240.0f, 1.0f), 120.0f,
        juce::AudioParameterFloatAttributes().withLabel ("BPM")));

    // Call & Response
    l.add (std::make_unique<juce::AudioParameterChoice> (id (crBars), "C&R Bars", juce::StringArray { "1", "2", "4", "8" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id (crMode), "C&R Mode", juce::StringArray { "MIRROR", "REVERSE", "ANSWER", "VARY" }, 2));
    l.add (std::make_unique<juce::AudioParameterFloat> (id (crTension), "C&R Tension", juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f, pct));
    l.add (std::make_unique<juce::AudioParameterBool> (id (crLive), "C&R Live", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id (crLink), "C&R Link", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (id (accCC), "Accent CC",
                juce::StringArray { "OFF", "CC 1", "CC 2", "CC 11", "CC 16", "CC 71", "CC 74" }, 0));
    juce::StringArray respCh { "SAME" };
    for (int i = 1; i <= 16; ++i) respCh.add ("CH " + juce::String (i));
    l.add (std::make_unique<juce::AudioParameterChoice> (id (crCh), "C&R Response Channel", respCh, 2));

    for (int i = 0; i < gr::kSteps; ++i)
    {
        const auto n = " " + juce::String (i + 1);
        l.add (std::make_unique<juce::AudioParameterInt> (id (pitch (i)), "Pitch" + n, -24, 24, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + juce::String (v); })));
        l.add (std::make_unique<juce::AudioParameterInt> (id (oct (i)), "Octave" + n, -2, 2, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + juce::String (v); })));
        l.add (std::make_unique<juce::AudioParameterBool> (id (slide (i)), "Slide" + n, false));
        l.add (std::make_unique<juce::AudioParameterBool> (id (acc (i)), "Accent" + n, false));
        l.add (std::make_unique<juce::AudioParameterChoice> (id (mode (i)), "Step" + n, juce::StringArray { "ON", "MUTE", "SKIP" }, 0));
    }
    return l;
}

void GrinderProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    panicFlag.store (true);   // haengende Noten beim naechsten Block loesen
}

//==============================================================================
static void setParam (APVTS& a, const juce::String& id, float plain)
{
    auto* prm = a.getParameter (id);
    prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    prm->endChangeGesture();
}

void GrinderProcessor::initAll()
{
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }
}

void GrinderProcessor::randomizeSteps()
{
    juce::Random r;
    using namespace ParamIDs;
    // Eher kleine Spruenge, viel Grundton und Quinte: klingt nach Bassline, nicht nach Zufall
    static const int pool[] = { 0, 0, 0, 0, 3, 5, 7, 7, 10, 12, -2, -5, 2, 8 };
    for (int i = 0; i < gr::kSteps; ++i)
    {
        setParam (apvts, pitch (i), (float) pool[r.nextInt ((int) (sizeof (pool) / sizeof (int)))]);
        {
            const float f = r.nextFloat();   // meist 0, manchmal +-1, selten +-2
            const float o = f < 0.10f ? 1.0f : (f < 0.16f ? 2.0f : 0.0f);
            setParam (apvts, oct (i), r.nextBool() ? o : -o);
        }
        setParam (apvts, slide (i), r.nextFloat() < 0.2f ? 1.0f : 0.0f);
        setParam (apvts, acc (i), r.nextFloat() < 0.25f ? 1.0f : 0.0f);
        setParam (apvts, mode (i), r.nextFloat() < 0.12f ? 1.0f : 0.0f);
    }
}

//==============================================================================
void GrinderProcessor::readSettings()
{
    readInto (settings);
    static const int ccs[] = { 0, 1, 2, 11, 16, 71, 74 };
    accCcNumber = ccs[juce::jlimit (0, 6, (int) std::lround (raw.accCC->load()))];
}

gr::Settings GrinderProcessor::currentSettings() const
{
    gr::Settings s;
    readInto (s);
    return s;
}

gr::Settings GrinderProcessor::responseSettings() const
{
    return gr::makeResponse (currentSettings(), (int) std::lround (raw.crMode->load()), raw.crTension->load(),
                             (std::uint32_t) crSeed.load());
}

int GrinderProcessor::callBars() const
{
    static const int bars[] = { 1, 2, 4, 8 };
    return bars[juce::jlimit (0, 3, (int) std::lround (raw.crBars->load()))];
}

void GrinderProcessor::readInto (gr::Settings& s) const
{
    s.on = raw.on->load() > 0.5f;
    s.latch = raw.latch->load() > 0.5f;
    s.quant = raw.quant->load() > 0.5f;
    s.rate = (int) std::lround (raw.rate->load());
    s.len = (int) std::lround (raw.len->load());
    s.gate = raw.gate->load();
    s.order = (int) std::lround (raw.order->load());
    s.rnd = raw.rnd->load();
    s.rndPitch = raw.rndP->load() > 0.5f;
    s.rndOct = raw.rndO->load() > 0.5f;
    s.rndAcc = raw.rndA->load() > 0.5f;
    s.velRnd = raw.velRnd->load();
    s.swing = raw.swing->load();
    s.vel = (int) std::lround (raw.vel->load());
    s.accVel = (int) std::lround (raw.acc->load());
    for (size_t i = 0; i < (size_t) gr::kSteps; ++i)
    {
        auto& st = s.steps[i];
        st.pitch = (int) std::lround (raw.pitch[i]->load());
        st.oct = (int) std::lround (raw.oct[i]->load());
        st.slide = raw.slide[i]->load() > 0.5f;
        st.accent = raw.accent[i]->load() > 0.5f;
        st.mode = (int) std::lround (raw.mode[i]->load());
    }
}

void GrinderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    const int n = buffer.getNumSamples();
    if (n <= 0)
        return;

    readSettings();
    const int ch = juce::jlimit (1, 16, (int) std::lround (raw.outCh->load()) + 1);
    const bool thru = raw.thru->load() > 0.5f;

    juce::MidiBuffer out;
    inEvents.clear();
    outEvents.clear();

    if (panicFlag.exchange (false))
        core.stopAll (outEvents, 0);

    // Eingang: Noten gehen in den Sequencer, alles andere (CC, Pitchbend ...) laeuft durch
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, n - 1, meta.samplePosition);
        if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            core.stopAll (outEvents, pos);
            out.addEvent (m, pos);
        }
        else if (m.isNoteOnOrOff())
        {
            if (settings.on)
            {
                inEvents.push_back ({ pos, m.isNoteOn(), m.getNoteNumber() });
                if (thru) out.addEvent (m, pos);
            }
            else
                out.addEvent (m, pos);   // Sequencer aus: Plugin ist durchsichtig
        }
        else
            out.addEvent (m, pos);
    }

    // Tempo und Position der DAW; ohne laufende DAW laeuft der Sequencer frei mit dem Tempo-Regler
    gr::Clock clk;
    clk.sampleRate = sr;
    clk.bpm = raw.tempo->load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) clk.bpm = *b;
            clk.hostPlaying = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) { clk.hasPpq = true; clk.ppq = *q; }
        }

    if (clk.bpm > 0.0) lastBpm.store (clk.bpm);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barBeats.store (juce::jlimit (1, 32, ts->numerator * 4 / ts->denominator));

    pendingOut = &out;
    pendingStarts = 0;
    const bool hostRun = clk.hostPlaying && clk.hasPpq;
    const double beat0 = hostRun ? clk.ppq : core.nextFreeBeat();
    const double spb = 60.0 / juce::jlimit (20.0, 999.0, clk.bpm) * sr;
    const bool linkOn = raw.crLink->load() > 0.5f && linkId > 0;
    linkHub->setFollower (linkId, linkOn);

    if (linkOn)
    {
        // LINK: dieses Grinder spielt nur die Antwort des verbundenen Grinder (Leader)
        inEvents.clear();
        const int leader = linkHub->pickLeader (linkId, wantLeader.load());
        linkHub->setLinkedTo (linkId, leader);
        shownLeader.store (leader);
        gr::LinkData ld;
        if (leader > 0 && linkHub->read (leader, ld))
        {
            // Zaehlerstand des Leaders uebernehmen, dessen Beat zu diesem Blockanfang passt
            const double tol = 2.0 / spb;
            const gr::SyncState* snap = nullptr;
            if (std::abs (ld.beatStart - beat0) < tol)    snap = &ld.atStart;   // Leader hat diesen Block schon gerechnet
            else if (std::abs (ld.beatEnd - beat0) < tol) snap = &ld.atEnd;     // Leader rechnet diesen Block nach uns
            else if (! hostRun)                           snap = &ld.atEnd;     // ohne DAW: Stand des Leaders uebernehmen
            if (snap != nullptr)
                core.setSync (*snap, outEvents);
            if (! ld.atEnd.running && ! ld.atStart.running)
                core.stopAll (outEvents, 0);
            respSettings = gr::makeResponse (ld.call, ld.mode, ld.tension, ld.seed);
            respSettings.latch = true;   // laeuft ohne eigene Taste, solange der Leader laeuft
            respSettings.vel = settings.vel;          // Dynamik pro Synth: Velocity und Accent dieses Grinder
            respSettings.accVel = settings.accVel;
            linkedBars.store (ld.bars);
            flushOffs (out, ch);
            const gr::Settings rest = muted (respSettings);
            runAlternating (rest, respSettings, ch, ch, (double) (ld.bars * ld.bpb), clk, beat0, spb, n);
        }
        else
        {
            if (core.isRunning()) core.stopAll (outEvents, 0);
            flushOffs (out, ch);
            livePhase.store (0);
        }
    }
    else
    {
        shownLeader.store (0);
        const gr::SyncState s0 = core.getSync();
        flushOffs (out, ch);
        const bool linked = linkHub->hasFollower (linkId);
        followerConnected.store (linked);
        if (linked)
        {
            // verbundenes Grinder spielt die Antwort: hier nur der Call, in der Antwort-Phase Pause
            runAlternating (settings, muted (settings), ch, ch, (double) (callBars() * beatsPerBar()), clk, beat0, spb, n);
        }
        else if (raw.crLive->load() > 0.5f)
        {
            // LIVE: Call und Response abwechselnd aus diesem Grinder
            respSettings = gr::makeResponse (settings, (int) std::lround (raw.crMode->load()), raw.crTension->load(),
                                             (std::uint32_t) crSeed.load());
            runAlternating (settings, respSettings, ch, ch, (double) (callBars() * beatsPerBar()), clk, beat0, spb, n);
        }
        else
        {
            livePhase.store (0);
            runCore (settings, clk, 0, n, ch);
        }
        // fuer verbundene Grinder veroeffentlichen
        if (linkId > 0)
        {
            linkData.call = settings;
            linkData.mode = (int) std::lround (raw.crMode->load());
            linkData.tension = raw.crTension->load();
            linkData.seed = (std::uint32_t) crSeed.load();
            linkData.bars = callBars();
            linkData.bpb = beatsPerBar();
            linkData.hostRun = hostRun;
            linkData.atStart = s0;
            linkData.beatStart = beat0;
            linkData.atEnd = core.getSync();
            linkData.beatEnd = linkData.atEnd.expectedEnd;
            linkHub->publish (linkId, linkData);
        }
    }
    const int starts = pendingStarts;
    if (core.lastRoot() >= 0) lastRoot.store (core.lastRoot());
    if (starts > 0) viewFlash.fetch_add (starts);
    viewStage.store (core.stage());
    viewRoot.store (core.rootNote());
    viewNote.store (core.soundingNote());

    midi.swapWith (out);
}

// Note-Offs, die vor dem Sequencer entstanden sind (Panic, All Notes Off, LINK-Abgleich), zuerst ausgeben
void GrinderProcessor::flushOffs (juce::MidiBuffer& out, int ch)
{
    for (const auto& e : outEvents)
        if (! e.on)
        {
            const auto k = (size_t) juce::jlimit (0, 127, e.note);
            out.addEvent (juce::MidiMessage::noteOff (juce::jlimit (1, 16, noteCh[k] > 0 ? noteCh[k] : ch), e.note), e.offset);
        }
    outEvents.clear();
}

// Gleiche Sequenz, aber alle Noten stumm (der Zaehler laeuft weiter)
gr::Settings GrinderProcessor::muted (const gr::Settings& s)
{
    gr::Settings m = s;
    for (auto& st : m.steps)
        if (st.mode == gr::kOn) st.mode = gr::kMute;
    return m;
}

// Call (Phase 0) und Response (Phase 1) im Wechsel, je "cycle" Beats, genau auf der Taktgrenze
void GrinderProcessor::runAlternating (const gr::Settings& callS, const gr::Settings& respS, int callCh, int respCh,
                                       double cycle, const gr::Clock& clk, double beat0, double spb, int n)
{
    cycle = juce::jmax (0.25, cycle);
    const double idx = std::floor (beat0 / cycle + 1.0e-12);
    int phase0 = ((long long) idx % 2 + 2) % 2;
    // Grenze in Samples; der Step auf der Grenze darf erst im zweiten Teil feuern (der Kern rundet auf +-0.5 Samples)
    const int split = (int) std::floor (((idx + 1.0) * cycle - beat0) * spb);
    auto sOf = [&] (int ph) -> const gr::Settings& { return ph == 0 ? callS : respS; };
    auto cOf = [&] (int ph) { return ph == 0 ? callCh : respCh; };
    if (split <= 0)
    {
        phase0 = 1 - phase0;   // Grenze liegt im ersten Sample: ganzer Block gehoert schon zur naechsten Phase
        runCore (sOf (phase0), clk, 0, n, cOf (phase0));
        livePhase.store (phase0);
    }
    else if (split < n)
    {
        runCore (sOf (phase0), clk, 0, split, cOf (phase0));
        gr::Clock c2 = clk;
        c2.ppq = clk.ppq + (double) split / spb;
        runCore (sOf (1 - phase0), c2, split, n - split, cOf (1 - phase0));
        livePhase.store (1 - phase0);
    }
    else
    {
        runCore (sOf (phase0), clk, 0, n, cOf (phase0));
        livePhase.store (phase0);
    }
}

// Ein Stueck des Blocks durch den Sequencer (from..from+num), Ausgabe auf "channel"
void GrinderProcessor::runCore (const gr::Settings& s, const gr::Clock& clk, int from, int num, int channel)
{
    subIn.clear();
    for (const auto& e : inEvents)
        if (e.offset >= from && e.offset < from + num)
            subIn.push_back ({ e.offset - from, e.on, e.note });
    outEvents.clear();
    core.process (s, clk, subIn.data(), (int) subIn.size(), num, outEvents);
    for (const auto& e : outEvents)
    {
        const auto k = (size_t) juce::jlimit (0, 127, e.note);
        const int pos = from + e.offset;
        if (e.on)
        {
            noteCh[k] = channel;
            if (accCcNumber > 0)   // ACC CC: vor jeder Note 127 (Accent) oder 0
                pendingOut->addEvent (juce::MidiMessage::controllerEvent (channel, accCcNumber, e.acc ? 127 : 0), pos);
            pendingOut->addEvent (juce::MidiMessage::noteOn (channel, e.note, (juce::uint8) e.vel), pos);
            ++pendingStarts;
        }
        else      pendingOut->addEvent (juce::MidiMessage::noteOff (juce::jlimit (1, 16, noteCh[k] > 0 ? noteCh[k] : channel), e.note), pos);
    }
}

//==============================================================================
// MIDI-Export: SEQ = Sequenz ueber "Bars" Takte; CALL = Call + gleich lange Pause; RESPONSE = Pause + Antwort
void GrinderProcessor::renderNotes (ExportKind kind, std::vector<gr::PNote>& out, double& totalBeats) const
{
    out.clear();
    const double cycle = (double) (callBars() * beatsPerBar());
    const int root = exportRoot();
    if (kind == exportSeq)
    {
        totalBeats = cycle;
        gr::render (currentSettings(), root, cycle, 0.0, out);
    }
    else if (kind == exportCall)
    {
        totalBeats = 2.0 * cycle;
        gr::render (currentSettings(), root, cycle, 0.0, out);
    }
    else
    {
        totalBeats = 2.0 * cycle;
        gr::render (responseSettings(), root, cycle, cycle, out);
    }
}

juce::File GrinderProcessor::writeMidiFile (ExportKind kind) const
{
    std::vector<gr::PNote> notes;
    double total = 0.0;
    renderNotes (kind, notes, total);

    constexpr int tpq = 960;
    const int ch = juce::jlimit (1, 16, (int) std::lround (raw.outCh->load()) + 1);
    const int fileCh = ch;
    static const int ccs[] = { 0, 1, 2, 11, 16, 71, 74 };
    const int accCc = ccs[juce::jlimit (0, 6, (int) std::lround (raw.accCC->load()))];
    static const char* kinds[] = { "Sequence", "Call", "Response" };
    static const char* modes[] = { "Mirror", "Reverse", "Answer", "Vary" };
    juce::String name = juce::String ("Grinder ") + kinds[kind];
    if (kind == exportResponse)
        name << " " << modes[juce::jlimit (0, 3, (int) std::lround (raw.crMode->load()))];

    juce::MidiMessageSequence seq;
    auto tn = juce::MidiMessage::textMetaEvent (3, name);
    tn.setTimeStamp (0.0);
    seq.addEvent (tn);
    auto tempoEv = juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jlimit (20.0, 999.0, lastBpm.load())));
    tempoEv.setTimeStamp (0.0);
    seq.addEvent (tempoEv);
    auto ts = juce::MidiMessage::timeSignatureMetaEvent (beatsPerBar(), 4);
    ts.setTimeStamp (0.0);
    seq.addEvent (ts);
    for (const auto& p : notes)
    {
        const double t0 = std::round (p.start * tpq), t1 = std::round ((p.start + p.len) * tpq);
        if (accCc > 0)
        {
            auto cc = juce::MidiMessage::controllerEvent (fileCh, accCc, p.acc ? 127 : 0);
            cc.setTimeStamp (t0);
            seq.addEvent (cc);
        }
        auto on = juce::MidiMessage::noteOn (fileCh, p.note, (juce::uint8) p.vel);
        on.setTimeStamp (t0);
        auto off = juce::MidiMessage::noteOff (fileCh, p.note);
        off.setTimeStamp (juce::jmax (t0 + 1.0, t1));
        seq.addEvent (on);
        seq.addEvent (off);
    }
    seq.updateMatchedPairs();
    auto eot = juce::MidiMessage::endOfTrack();
    eot.setTimeStamp (std::round (total * tpq));   // Clip-Laenge inkl. Pause
    seq.addEvent (eot);
    seq.sort();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Grinder MIDI");
    dir.createDirectory();
    const auto file = dir.getChildFile (name + " " + noteName (exportRoot()).replace ("#", "s") + " "
                                        + juce::String (callBars()) + (callBars() == 1 ? " bar" : " bars") + ".mid");
    file.deleteFile();
    if (auto os = file.createOutputStream())
        mf.writeTo (*os, 1);
    return file;
}

//==============================================================================
void GrinderProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("uiScale", uiScale.load(), nullptr);
    state.setProperty ("crSeed", crSeed.load(), nullptr);
    state.setProperty ("lastRoot", lastRoot.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void GrinderProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr)
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType()))
        return;
    uiScale.store (juce::jlimit (0.6f, 2.0f, (float) state.getProperty ("uiScale", 1.0f)));
    crSeed.store ((int) state.getProperty ("crSeed", 1));
    lastRoot.store (juce::jlimit (0, 127, (int) state.getProperty ("lastRoot", 60)));
    apvts.replaceState (state);
}

juce::AudioProcessorEditor* GrinderProcessor::createEditor() { return new GrinderEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GrinderProcessor(); }
