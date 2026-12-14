// Reel-Renderer v1.3 (LINK, zwei 303): spielt einen festen Ablauf im echten Plugin ab (Tasten rein, Regler und Steps bedienen),
// spielt die MIDI-Ausgabe mit einem kleinen Pluck-Synth als WAV, rendert GUI-Frames (JPG, 30 fps)
// und schreibt Cursor/Layout-Daten (events.json) fuer tools/reel/compose.py.
// Build: cmake -B build-snap -DGRINDER_TEST_SRC=tests/ReelRender.cpp -DGRINDER_NO_CLAP=ON ; cmake --build build-snap --target GrinderTest
// Aufruf: GrinderTest <out-dir>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>
#include <functional>

static constexpr double FPS = 30.0, SR = 48000.0;
static constexpr double BPM = 120.0, BEAT = 60.0 / BPM, BAR = 4.0 * BEAT;
static constexpr double TOTAL = 34.0 * BAR, GUI_UNTIL = 31.5 * BAR;   // 68 s, danach Endkarte

//==============================================================================
// Kleine 303: monophon, Saw oder Square, 4-Pol-Tiefpass mit Resonanz, Filter-Huellkurve,
// Glide bei Slide (neue Note, waehrend die alte noch klingt), Accent = lauter + mehr Filter
struct Acid
{
    // Klang
    bool square = false;
    int transpose = 0;
    double cutoff = 320.0, reso = 0.8, envMod = 2400.0, decay = 0.25, accAmt = 0.6, gain = 0.5, pan = 0.0, drive = 1.6;
    // Zustand
    int note = -1;
    bool gate = false;
    double freq = 110.0, target = 110.0, ph = 0.0, envF = 0.0, envA = 0.0, accNow = 0.0, ampRel = 0.0;
    double z[4] {};
    juce::Random rnd { 3 };

    void noteOn (int n, int vel)
    {
        const bool legato = gate;   // Slide: Note kommt, bevor die alte aus ist
        note = n;
        target = 440.0 * std::pow (2.0, (n + transpose - 69) / 12.0);
        if (! legato)
        {
            freq = target;
            accNow = vel >= 100 ? 1.0 : 0.0;
            envF = 1.0;
            envA = 1.0;
        }
        gate = true;
    }
    void noteOff (int n) { if (n == note) gate = false; }

    void render (float& outL, float& outR)
    {
        const double dt = 1.0 / SR;
        // Glide ca. 60 ms
        freq += (target - freq) * (1.0 - std::exp (-dt / 0.022));
        // Oszillator mit PolyBLEP
        const double d = freq * dt;
        auto blep = [] (double t, double dd)
        {
            if (t < dd) { const double x = t / dd; return x + x - x * x - 1.0; }
            if (t > 1.0 - dd) { const double x = (t - 1.0) / dd; return x * x + x + x + 1.0; }
            return 0.0;
        };
        double osc = 2.0 * ph - 1.0 - blep (ph, d);
        if (square)
        {
            double ph2 = ph + 0.5; if (ph2 >= 1.0) ph2 -= 1.0;
            osc = (ph < 0.5 ? 1.0 : -1.0) + blep (ph, d) - blep (ph2, d);
        }
        ph += d; if (ph >= 1.0) ph -= 1.0;

        // Huellkurven
        const double dec = accNow > 0.5 ? decay * 0.55 : decay;
        envF *= std::exp (-dt / dec);
        if (gate) envA = juce::jmin (1.0, envA + dt / 0.003) * std::exp (-dt / 2.5);
        else      envA *= std::exp (-dt / 0.012);
        const double amp = envA * (1.0 + accNow * accAmt);

        // 4-Pol-Tiefpass (Kaskade, Rueckkopplung = Resonanz)
        const double fc = juce::jlimit (30.0, 12000.0, cutoff + envMod * envF * (1.0 + accNow * 1.2));
        const double g = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc * dt);
        double x = osc - reso * 3.6 * std::tanh (z[3]);
        for (int k = 0; k < 4; ++k) { z[k] += g * (std::tanh (x) - std::tanh (z[k])); x = z[k]; }
        double y = std::tanh (z[3] * drive) * amp * gain;

        outL = (float) (y * (1.0 - pan));
        outR = (float) (y * (1.0 + pan));
    }
};

//==============================================================================
struct ReelAccess
{
    static void tick (GrinderEditor& e) { e.timerCallback(); }

    static juce::var rects (GrinderEditor& e)
    {
        auto* o = new juce::DynamicObject();
        auto put = [o] (const char* k, juce::Rectangle<int> r)
        {
            juce::Array<juce::var> a { r.getX(), r.getY(), r.getWidth(), r.getHeight() };
            o->setProperty (k, a);
        };
        put ("gui", e.getLocalBounds());
        put ("play", e.cardPlay);
        put ("timing", e.cardTiming);
        put ("random", e.cardRandom);
        put ("output", e.cardOutput);
        put ("steps", e.cardSteps);
        put ("rndbtn", e.randomButton.getBounds());
        put ("cr", e.cardCR);
        put ("preview", e.preview.getBounds());
        put ("seqTile", e.seqTile.getBounds());
        put ("callTile", e.callTile.getBounds());
        put ("respTile", e.respTile.getBounds());
        put ("link", e.linkButton.getBounds());
        put ("accCc", e.accCcBox.getBounds());
        return juce::var (o);
    }

    // Mitte eines Bedienelements einer Step-Spalte (Koordinaten im Editor)
    static juce::Point<float> stepPoint (GrinderEditor& e, int step, char what)
    {
        auto& c = *e.cols[(size_t) step];
        const auto o = c.getPosition().toFloat();
        switch (what)
        {
            case 'o': return o + c.rOct.getCentre();
            case 's': return o + c.rSlide.getCentre();
            case 'a': return o + c.rAcc.getCentre();
            default:  return o + c.rMode.getCentre();
        }
    }
    static juce::Point<float> faderPoint (GrinderEditor& e, int step, float semis)
    {
        auto& c = *e.cols[(size_t) step];
        const auto tr = c.rTrack;
        const float y = tr.getY() + 6.0f + (24.0f - semis) / 48.0f * (tr.getHeight() - 12.0f);
        return c.getPosition().toFloat() + juce::Point<float> (tr.getCentreX(), y);
    }
    static juce::Point<float> orderPoint (GrinderEditor& e, int seg)
    {
        auto b = e.orderSwitch->getBounds().toFloat();
        return { b.getX() + b.getWidth() * ((float) seg + 0.5f) / 4.0f, b.getCentreY() };
    }
    static juce::Point<float> centre (juce::Component& c) { return c.getBounds().toFloat().getCentre(); }
    static juce::Point<float> segPoint (ChoiceSwitch& sw, int seg, int n)
    {
        auto b = sw.getBounds().toFloat();
        return { b.getX() + b.getWidth() * ((float) seg + 0.5f) / (float) n, b.getCentreY() };
    }

    static int run (int argc, char** argv);
};

struct ReelPlayHead : juce::AudioPlayHead
{
    double timeSec = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (BPM);
        p.setTimeSignature (TimeSignature { 4, 4 });
        p.setIsPlaying (true);
        p.setPpqPosition (timeSec * BPM / 60.0);
        return p;
    }
};

static void setParam (GrinderProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static double ease (double x) { x = juce::jlimit (0.0, 1.0, x); return x * x * (3.0 - 2.0 * x); }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    return ReelAccess::run (argc, argv);
}

int ReelAccess::run (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: GrinderTest <out-dir>\n"); return 1; }
    const juce::File outDir { juce::String (argv[1]) };
    outDir.getChildFile ("framesA").createDirectory();
    outDir.getChildFile ("framesB").createDirectory();

    // Grinder 1 (Call, Synth 1) und Grinder 2 (LINK, Synth 2)
    GrinderProcessor pa, pb;
    ReelPlayHead ph;
    for (auto* p : { &pa, &pb })
    {
        p->setPlayHead (&ph);
        p->setPlayConfigDetails (0, 0, SR, 512);
        p->prepareToPlay (SR, 512);
        p->initAll();
    }
    // Acid-Linie in A (Grundton A1), 1/16, 16 Steps = 1 Takt
    {
        const int pit[16] { 0, 0, 12, 0, 3, 0, 7, 0, 0, 12, 10, 0, 7, 3, 5, 7 };
        for (int i = 0; i < 16; ++i) setParam (pa, ParamIDs::pitch (i), (float) pit[i]);
        setParam (pa, ParamIDs::mode (5), 1.0f);  setParam (pa, ParamIDs::mode (11), 1.0f);
        setParam (pa, ParamIDs::slide (2), 1.0f); setParam (pa, ParamIDs::slide (9), 1.0f); setParam (pa, ParamIDs::slide (14), 1.0f);
        setParam (pa, ParamIDs::acc (0), 1.0f);   setParam (pa, ParamIDs::acc (8), 1.0f);
        setParam (pa, ParamIDs::gate, 0.55f);
        setParam (pa, ParamIDs::latch, 1.0f);
        setParam (pa, ParamIDs::crBars, 0.0f);    // 1 Takt Call, 1 Takt Antwort
        setParam (pa, ParamIDs::crMode, 2.0f);    // ANSWER
        setParam (pa, ParamIDs::crTension, 0.25f);
    }

    std::unique_ptr<juce::AudioProcessorEditor> eap (pa.createEditor()), ebp (pb.createEditor());
    auto& ea = *dynamic_cast<GrinderEditor*> (eap.get());
    auto& eb = *dynamic_cast<GrinderEditor*> (ebp.get());
    for (auto* e : { &ea, &eb }) { e->setBounds (0, 0, 1200, 750); e->resized(); tick (*e); }

    // ---------------------------------------------------------------- Ablauf
    struct Event { double t; std::function<void()> fn; };
    std::vector<Event> ev;
    auto at = [&] (double t, std::function<void()> fn) { ev.push_back ({ t, std::move (fn) }); };
    auto bar = [] (double b) { return b * BAR; };

    juce::MidiBuffer pending;
    auto key = [&] (double t, bool on, int note)
    {
        at (t, [&, on, note] { pending.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), 0); });
    };
    juce::Array<juce::var> cursor;
    auto kf = [&] (double t, int edIdx, juce::Point<float> pt, bool pressed = false)
    {
        juce::Array<juce::var> a;
        a.add (t); a.add (pt.x); a.add (pt.y); a.add (pressed); a.add (edIdx);
        cursor.add (a);
    };
    auto click = [&] (double t, int edIdx, juce::Point<float> pt, std::function<void()> fn)
    {
        kf (t - 0.55, edIdx, pt); kf (t, edIdx, pt, true); kf (t + 0.18, edIdx, pt);
        at (t, std::move (fn));
    };

    key (0.0, true, 45);
    key (0.3, false, 45);
    // Accent: zwei Steps mehr, ACC CC 74
    click (bar (5.4), 0, stepPoint (ea, 3, 'a'), [&] { setParam (pa, ParamIDs::acc (3), 1.0f); });
    click (bar (6.1), 0, stepPoint (ea, 6, 'a'), [&] { setParam (pa, ParamIDs::acc (6), 1.0f); });
    click (bar (7.3), 0, centre (ea.accCcBox), [&] { setParam (pa, ParamIDs::accCC, 6.0f); });
    // Zweites Grinder: LINK an (Antwort ab Takt 11)
    click (bar (9.9), 1, centre (eb.linkButton), [&] { setParam (pb, ParamIDs::crLink, 1.0f); });
    // MIRROR, dann Tension hoch
    click (bar (18.7), 0, segPoint (*ea.modeSwitch, 0, 4), [&] { setParam (pa, ParamIDs::crMode, 0.0f); });
    {
        const auto kr = ea.kTension.slider.getBounds().toFloat();
        const juce::Point<float> kc (kr.getCentreX(), kr.getCentreY() - 4.0f);
        const double t0 = bar (22.6), t1 = bar (23.4);
        kf (t0 - 0.5, 0, kc); kf (t0, 0, kc, true);
        const int steps = 24;
        for (int k = 1; k <= steps; ++k)
        {
            const double u = (double) k / steps, t = t0 + (t1 - t0) * u;
            const float v = 0.25f + (0.75f - 0.25f) * (float) ease (u);
            kf (t, 0, kc + juce::Point<float> (0.0f, -40.0f * (float) ease (u)), true);
            at (t, [&, v] { setParam (pa, ParamIDs::crTension, v); });
        }
        kf (t1 + 0.25, 0, kc + juce::Point<float> (0.0f, -40.0f));
    }
    std::sort (ev.begin(), ev.end(), [] (auto& x, auto& y) { return x.t < y.t; });

    // ---------------------------------------------------------------- Rendern
    const int totalSamples = (int) std::round (TOTAL * SR);
    juce::AudioBuffer<float> audio (2, totalSamples);
    audio.clear();
    Acid sa, sb;
    // Synth 1: Saw, tief und resonant;  Synth 2: Square, heller, weicher, mehr Abklingen
    sa.square = false; sa.cutoff = 260.0; sa.reso = 0.86; sa.envMod = 2600.0; sa.decay = 0.22; sa.gain = 0.42; sa.pan = -0.28; sa.drive = 1.8;
    sb.square = true;  sb.cutoff = 1100.0; sb.reso = 0.6; sb.envMod = 2200.0; sb.decay = 0.38; sb.gain = 0.22; sb.transpose = 12; sb.pan = 0.30; sb.drive = 1.3;
    size_t evIdx = 0;
    int pos = 0, notesA = 0, notesB = 0;
    const int numFrames = (int) std::round (TOTAL * FPS);
    const juce::var layout = rects (ea);
    juce::AudioBuffer<float> none (0, 512);

    auto renderTo = [&] (int endSample)
    {
        while (pos < endSample)
        {
            while (evIdx < ev.size() && (int) std::round (ev[evIdx].t * SR) <= pos)
                ev[evIdx++].fn();
            int segEnd = endSample;
            if (evIdx < ev.size())
                segEnd = juce::jmin (segEnd, juce::jmax (pos + 1, (int) std::round (ev[evIdx].t * SR)));
            const int n = juce::jmin (512, segEnd - pos);
            ph.timeSec = pos / SR;
            juce::MidiBuffer ma, mb;
            ma.addEvents (pending, 0, -1, 0);
            pending.clear();
            none.setSize (0, n, false, false, true);
            if (pos < (int) (32.0 * BAR * SR))
            {
                // Reihenfolge wechselt wie in einer DAW
                if ((pos / 512) % 2 == 0) { pa.processBlock (none, ma); pb.processBlock (none, mb); }
                else                      { pb.processBlock (none, mb); pa.processBlock (none, ma); }
            }
            else
            {
                ma.clear(); mb.clear();
                if (pos < (int) (32.0 * BAR * SR) + 1024) { ma.addEvent (juce::MidiMessage::allNotesOff (1), 0); }
                sa.gate = false; sb.gate = false;
            }
            std::vector<std::tuple<int, int, juce::MidiMessage>> msgs;
            for (const auto meta : ma) msgs.push_back ({ meta.samplePosition, 0, meta.getMessage() });
            for (const auto meta : mb) msgs.push_back ({ meta.samplePosition, 1, meta.getMessage() });
            std::stable_sort (msgs.begin(), msgs.end(), [] (auto& x, auto& y) { return std::get<0> (x) < std::get<0> (y); });
            size_t mi = 0;
            for (int i = 0; i < n; ++i)
            {
                while (mi < msgs.size() && std::get<0> (msgs[mi]) <= i)
                {
                    const auto& m = std::get<2> (msgs[mi]);
                    auto& sy = std::get<1> (msgs[mi]) == 0 ? sa : sb;
                    if (m.isNoteOn())
                    {
                        sy.noteOn (m.getNoteNumber(), m.getVelocity());
                        (std::get<1> (msgs[mi]) == 0 ? notesA : notesB)++;
                    }
                    else if (m.isNoteOff()) sy.noteOff (m.getNoteNumber());
                    ++mi;
                }
                float l, r, l2, r2;
                sa.render (l, r);
                sb.render (l2, r2);
                audio.setSample (0, pos + i, l + l2);
                audio.setSample (1, pos + i, r + r2);
            }
            pos += n;
        }
    };

    for (int f = 0; f < numFrames; ++f)
    {
        const double t = f / FPS;
        renderTo (juce::jmin (totalSamples, (int) std::round ((f + 1) / FPS * SR)));
        if (t < GUI_UNTIL)
        {
            int k = 0;
            for (auto* e : { &ea, &eb })
            {
                tick (*e);
                auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
                auto file = outDir.getChildFile (k == 0 ? "framesA" : "framesB").getChildFile (juce::String (f).paddedLeft ('0', 4) + ".jpg");
                file.deleteFile();
                juce::FileOutputStream os (file);
                juce::JPEGImageFormat jpg;
                jpg.setQuality (0.93f);
                jpg.writeImageToStream (img, os);
                ++k;
            }
        }
        if (f % 150 == 0)
            std::printf ("frame %d / %d\n", f, numFrames);
    }

    // ---------------------------------------------------------------- FX: Ping-Pong-Delay (1/8 punktiert), Reverb, Hochpass
    {
        const int dly = (int) std::round (0.75 * BEAT * SR);
        std::vector<float> bl ((size_t) dly, 0.0f), br ((size_t) dly, 0.0f);
        int w = 0;
        double lpL = 0, lpR = 0;
        for (int i = 0; i < totalSamples; ++i)
        {
            const float inL = audio.getSample (0, i), inR = audio.getSample (1, i);
            const float dl = bl[(size_t) w], dr = br[(size_t) w];
            lpL += 0.25 * (dl - lpL); lpR += 0.25 * (dr - lpR);   // dunkleres Echo
            bl[(size_t) w] = (inL + inR) * 0.5f * 0.6f + (float) lpR * 0.45f;
            br[(size_t) w] = (float) lpL * 0.45f;
            w = (w + 1) % dly;
            audio.setSample (0, i, inL + (float) lpL * 0.32f);
            audio.setSample (1, i, inR + (float) lpR * 0.32f);
        }
        juce::Reverb rev;
        rev.setSampleRate (SR);
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.78f; rp.damping = 0.6f; rp.wetLevel = 0.16f; rp.dryLevel = 0.5f; rp.width = 1.0f;   // JUCE: dry x2, wet x3
        rev.setParameters (rp);
        rev.processStereo (audio.getWritePointer (0), audio.getWritePointer (1), totalSamples);

        double hpL = 0, hpR = 0, xl = 0, xr = 0;
        const double a = std::exp (-juce::MathConstants<double>::twoPi * 45.0 / SR);
        for (int i = 0; i < totalSamples; ++i)
        {
            const double inL = audio.getSample (0, i), inR = audio.getSample (1, i);
            hpL = a * (hpL + inL - xl); xl = inL;
            hpR = a * (hpR + inR - xr); xr = inR;
            audio.setSample (0, i, (float) hpL);
            audio.setSample (1, i, (float) hpR);
        }
        const int fadeIn = (int) (0.05 * SR), fadeOut = (int) (2.5 * SR);
        for (int ch = 0; ch < 2; ++ch)
        {
            audio.applyGainRamp (ch, 0, fadeIn, 0.0f, 1.0f);
            audio.applyGainRamp (ch, totalSamples - fadeOut, fadeOut, 1.0f, 0.0f);
        }
        const float peak = audio.getMagnitude (0, totalSamples);
        if (peak > 0.0f)
            audio.applyGain (0.8f / peak);
    }

    {
        auto wav = outDir.getChildFile ("audio.wav");
        wav.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> wr (fmt.createWriterFor (new juce::FileOutputStream (wav), SR, 2, 24, {}, 0));
        wr->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }

    auto* root = new juce::DynamicObject();
    root->setProperty ("fps", FPS);
    root->setProperty ("bar", BAR);
    root->setProperty ("guiUntil", GUI_UNTIL);
    root->setProperty ("total", TOTAL);
    root->setProperty ("cursor", cursor);
    root->setProperty ("rects", layout);
    root->setProperty ("linkAt", 9.9 * BAR);
    outDir.getChildFile ("events.json").replaceWithText (juce::JSON::toString (juce::var (root)));
    std::printf ("done, synth 1: %d notes, synth 2: %d notes\n", notesA, notesB);
    return 0;
}
