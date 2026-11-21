// Reel-Renderer: spielt einen festen Ablauf im echten Plugin ab (Tasten rein, Regler und Steps bedienen),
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
static constexpr double BPM = 124.0, BEAT = 60.0 / BPM, BAR = 4.0 * BEAT;
static constexpr double TOTAL = 32.0 * BAR, GUI_UNTIL = 28.5 * BAR;   // ca. 62 s, danach Endkarte

//==============================================================================
// Moderner Pluck: 3 verstimmte PolyBLEP-Saws, resonanter Tiefpass mit Filter-Huellkurve (kein Bass, kein Beat)
struct Pluck
{
    struct Voice
    {
        bool active = false, released = false;
        int note = 0;
        double freq = 0, ph1 = 0, ph2 = 0, ph3 = 0, t = 0, relT = 0, relLevel = 0, vel = 0;
        double sv[4] {};
    };
    std::array<Voice, 48> voices;
    juce::Random rnd { 7 };

    void noteOn (int note, int vel)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr) v = &voices[0];
        *v = {};
        v->active = true; v->note = note; v->vel = vel / 127.0;
        v->freq = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        v->ph1 = rnd.nextDouble(); v->ph2 = rnd.nextDouble(); v->ph3 = rnd.nextDouble();
    }
    void noteOff (int note)
    {
        for (auto& v : voices)
            if (v.active && ! v.released && v.note == note) { v.released = true; v.relT = 0; }
    }

    void render (float& outL, float& outR)
    {
        constexpr double A = 0.002, D = 0.26, Rel = 0.10, gain = 0.30;
        const double dt = 1.0 / SR;
        double L = 0, R = 0;
        auto blep = [] (double t, double d)
        {
            if (t < d) { const double x = t / d; return x + x - x * x - 1.0; }
            if (t > 1.0 - d) { const double x = (t - 1.0) / d; return x * x + x + x + 1.0; }
            return 0.0;
        };
        for (auto& v : voices)
        {
            if (! v.active) continue;
            auto saw = [&] (double& ph, double f)
            {
                const double d = f * dt;
                const double y = 2.0 * ph - 1.0 - blep (ph, d);
                ph += d; if (ph >= 1.0) ph -= 1.0;
                return y;
            };
            const double c = saw (v.ph1, v.freq), l = saw (v.ph2, v.freq * 0.9931), r = saw (v.ph3, v.freq * 1.0069);
            const double amp = v.released ? std::exp (-v.relT / Rel) * v.relLevel : juce::jmin (1.0, v.t / A) * std::exp (-v.t / D);
            if (! v.released) v.relLevel = amp;
            if (amp < 0.0005 && v.t > 0.05) { v.active = false; continue; }
            const double fenv = std::exp (-v.t / 0.14);
            const double fc = juce::jmin (16000.0, 420.0 + v.freq * 2.2 + 9000.0 * (0.45 + 0.55 * v.vel) * fenv);
            const double g = std::tan (juce::MathConstants<double>::pi * fc / SR), k = 0.85;
            const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
            auto svf = [&] (double x, double& ic1, double& ic2)
            {
                const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
                return v2;
            };
            const double yl = svf (c * 0.7 + l, v.sv[0], v.sv[1]);
            const double yr = svf (c * 0.7 + r, v.sv[2], v.sv[3]);
            const double gg = amp * gain * (0.5 + 0.5 * v.vel);
            L += yl * gg; R += yr * gg;
            v.t += dt;
            if (v.released) v.relT += dt;
        }
        outL = (float) L; outR = (float) R;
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
    outDir.getChildFile ("frames").createDirectory();

    GrinderProcessor p;
    ReelPlayHead ph;
    p.setPlayHead (&ph);
    p.setPlayConfigDetails (0, 0, SR, 512);
    p.prepareToPlay (SR, 512);

    // Start: Grundstellung (alle Steps 0), plucky Gate, Raster 1/16
    p.initAll();
    setParam (p, ParamIDs::gate, 0.55f);

    std::unique_ptr<juce::AudioProcessorEditor> edp (p.createEditor());
    auto& ed = *dynamic_cast<GrinderEditor*> (edp.get());
    ed.setBounds (0, 0, 1200, 640);
    ed.resized();
    tick (ed);

    // ---------------------------------------------------------------- Ablauf
    struct Event { double t; std::function<void()> fn; };
    std::vector<Event> ev;
    auto at = [&] (double t, std::function<void()> fn) { ev.push_back ({ t, std::move (fn) }); };
    auto bar = [] (double b) { return b * BAR; };

    juce::MidiBuffer pending;   // Tasten, die beim naechsten Block ins Plugin gehen
    auto key = [&] (double t, bool on, int note)
    {
        at (t, [&, on, note] { pending.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note), 0); });
    };

    juce::Array<juce::var> cursor;
    auto kf = [&] (double t, juce::Point<float> pt, bool pressed = false)
    {
        juce::Array<juce::var> a;
        a.add (t); a.add (pt.x); a.add (pt.y); a.add (pressed);
        cursor.add (a);
    };
    auto click = [&] (double t, juce::Point<float> pt, std::function<void()> fn)
    {
        kf (t - 0.55, pt); kf (t, pt, true); kf (t + 0.18, pt);
        at (t, std::move (fn));
    };
    auto knobDrag = [&] (Knob& knob, const juce::String& id, double t0, double t1, float from, float to, float dy)
    {
        const auto kr = knob.slider.getBounds().toFloat();
        const juce::Point<float> kc (kr.getCentreX(), kr.getCentreY() - 4.0f);
        kf (t0 - 0.5, kc); kf (t0, kc, true);
        kf (t1, kc.translated (0.0f, dy), true); kf (t1 + 0.25, kc.translated (0.0f, dy));
        auto* prm = p.apvts.getParameter (id);
        const float n0 = prm->convertTo0to1 (from), n1 = prm->convertTo0to1 (to);
        for (double t = t0; t <= t1 + 1e-6; t += 1.0 / FPS)
        {
            const float v = prm->convertFrom0to1 (n0 + (float) ease ((t - t0) / (t1 - t0)) * (n1 - n0));
            at (t, [&, id, v] { setParam (p, id, v); });
        }
    };
    auto pitchDrag = [&] (int step, double t0, double t1, float to)
    {
        const auto a = faderPoint (ed, step, 0.0f), b = faderPoint (ed, step, to);
        kf (t0 - 0.45, a); kf (t0, a, true); kf (t1, b, true); kf (t1 + 0.2, b);
        for (double t = t0; t <= t1 + 1e-6; t += 1.0 / FPS)
        {
            const float v = (float) std::round (to * ease ((t - t0) / (t1 - t0)));
            at (t, [&, step, v] { setParam (p, ParamIDs::pitch (step), v); });
        }
    };

    // 1  Taste spielen: jede Taste ist der Grundton (A, D, E, A)
    key (bar (0.6), true, 57);
    key (bar (2.2), true, 62);  key (bar (2.2) + 0.05, false, 57);
    key (bar (3.2), true, 64);  key (bar (3.2) + 0.05, false, 62);
    key (bar (4.2), true, 57);  key (bar (4.2) + 0.05, false, 64);

    // 2  Pattern zeichnen (Balken ziehen)
    {
        const int idx[] { 2, 4, 6, 9, 11, 12, 14, 15 };
        const float val[] { 12, 3, 7, 10, 12, 5, 7, -5 };
        for (int k = 0; k < 8; ++k)
            pitchDrag (idx[k], bar (5.8 + 0.72 * k), bar (5.8 + 0.72 * k + 0.42), val[k]);
    }
    // 3  Accent und Slide
    {
        const int acc[] { 0, 4, 9, 12 };
        for (int k = 0; k < 4; ++k)
        {
            const int s = acc[k];
            click (bar (11.8 + 0.5 * k), stepPoint (ed, s, 'a'), [&, s] { setParam (p, ParamIDs::acc (s), 1.0f); });
        }
        const int sl[] { 2, 6, 14 };
        for (int k = 0; k < 3; ++k)
        {
            const int s = sl[k];
            click (bar (13.9 + 0.5 * k), stepPoint (ed, s, 's'), [&, s] { setParam (p, ParamIDs::slide (s), 1.0f); });
        }
    }
    // 4  Oktave, Pause (MUTE), SKIP
    click (bar (15.9), stepPoint (ed, 3, 'o'), [&] { setParam (p, ParamIDs::oct (3), 1.0f); });
    click (bar (16.4), stepPoint (ed, 13, 'o'), [&] { setParam (p, ParamIDs::oct (13), 1.0f); });
    click (bar (16.9), stepPoint (ed, 7, 'm'), [&] { setParam (p, ParamIDs::mode (7), 1.0f); });
    click (bar (17.4), stepPoint (ed, 10, 'm'), [&] { setParam (p, ParamIDs::mode (10), 1.0f); });
    at (bar (17.4) + 0.28, [&] { setParam (p, ParamIDs::mode (10), 2.0f); });
    // 5  Order: PING, RND, FWD
    click (bar (18.9), orderPoint (ed, 2), [&] { setParam (p, ParamIDs::order, 2.0f); });
    click (bar (19.9), orderPoint (ed, 3), [&] { setParam (p, ParamIDs::order, 3.0f); });
    click (bar (20.9), orderPoint (ed, 0), [&] { setParam (p, ParamIDs::order, 0.0f); });
    // 6  Swing und Length
    knobDrag (ed.kSwing, ParamIDs::swing, bar (21.8), bar (23.0), 0.5f, 0.66f, -34.0f);
    knobDrag (ed.kLen, ParamIDs::length, bar (23.4), bar (24.5), 16.0f, 12.0f, 26.0f);
    // 7  Random-Schalter und RANDOM-Knopf
    click (bar (25.3), centre (ed.rndPButton), [&] { setParam (p, ParamIDs::rndPitch, 1.0f); });
    click (bar (25.8), centre (ed.rndOButton), [&] { setParam (p, ParamIDs::rndOct, 1.0f); });
    click (bar (26.3), centre (ed.rndAButton), [&] { setParam (p, ParamIDs::rndAcc, 1.0f); });
    click (bar (27.3), centre (ed.randomButton), [&] { p.randomizeSteps(); setParam (p, ParamIDs::length, 16.0f); });

    std::sort (ev.begin(), ev.end(), [] (auto& x, auto& y) { return x.t < y.t; });

    // ---------------------------------------------------------------- Rendern
    const int totalSamples = (int) std::round (TOTAL * SR);
    juce::AudioBuffer<float> audio (2, totalSamples);
    audio.clear();
    Pluck synth;
    size_t evIdx = 0;
    int pos = 0, noteCount = 0;
    const int numFrames = (int) std::round (TOTAL * FPS);
    const juce::var layout = rects (ed);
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
            juce::MidiBuffer midi;
            midi.addEvents (pending, 0, -1, 0);
            pending.clear();
            none.setSize (0, n, false, false, true);
            if (pos < (int) ((GUI_UNTIL + 0.5 * BAR) * SR))   // gegen Ende keine neuen Noten mehr
                p.processBlock (none, midi);
            std::vector<std::pair<int, juce::MidiMessage>> msgs;
            for (const auto meta : midi) msgs.push_back ({ meta.samplePosition, meta.getMessage() });
            size_t mi = 0;
            for (int i = 0; i < n; ++i)
            {
                while (mi < msgs.size() && msgs[mi].first <= i)
                {
                    const auto m = msgs[mi++].second;
                    if (m.isNoteOn())
                    {
                        const int vel = juce::jlimit (30, 127, m.getVelocity() + synth.rnd.nextInt (11) - 5);
                        synth.noteOn (m.getNoteNumber(), vel); ++noteCount;
                    }
                    else if (m.isNoteOff()) synth.noteOff (m.getNoteNumber());
                }
                float l, r;
                synth.render (l, r);
                audio.setSample (0, pos + i, l);
                audio.setSample (1, pos + i, r);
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
            tick (ed);
            auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
            auto file = outDir.getChildFile ("frames").getChildFile (juce::String (f).paddedLeft ('0', 4) + ".jpg");
            file.deleteFile();
            juce::FileOutputStream os (file);
            juce::JPEGImageFormat jpg;
            jpg.setQuality (0.93f);
            jpg.writeImageToStream (img, os);
        }
        if (f % 150 == 0)
            std::printf ("frame %d / %d\n", f, numFrames);
    }

    // ---------------------------------------------------------------- FX: Ping-Pong-Delay (1/8 punktiert), Reverb, Hochpass, Pumpen
    {
        const int dly = (int) std::round (0.75 * BEAT * SR);
        std::vector<float> bl ((size_t) dly, 0.0f), br ((size_t) dly, 0.0f);
        int w = 0;
        for (int i = 0; i < totalSamples; ++i)
        {
            const float inL = audio.getSample (0, i), inR = audio.getSample (1, i);
            const float dl = bl[(size_t) w], dr = br[(size_t) w];
            bl[(size_t) w] = (inL + inR) * 0.5f * 0.6f + dr * 0.5f;
            br[(size_t) w] = dl * 0.5f;
            w = (w + 1) % dly;
            audio.setSample (0, i, inL + dl * 0.30f);
            audio.setSample (1, i, inR + dr * 0.30f);
        }
        juce::Reverb rev;
        rev.setSampleRate (SR);
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.72f; rp.damping = 0.5f; rp.wetLevel = 0.26f; rp.dryLevel = 0.8f; rp.width = 1.0f;
        rev.setParameters (rp);
        rev.processStereo (audio.getWritePointer (0), audio.getWritePointer (1), totalSamples);

        double hpL = 0, hpR = 0, xl = 0, xr = 0;
        const double a = std::exp (-juce::MathConstants<double>::twoPi * 110.0 / SR);
        for (int i = 0; i < totalSamples; ++i)
        {
            const double inL = audio.getSample (0, i), inR = audio.getSample (1, i);
            hpL = a * (hpL + inL - xl); xl = inL;
            hpR = a * (hpR + inR - xr); xr = inR;
            const double bt = (double) i / SR / BEAT;
            const double since = (bt - std::floor (bt)) * BEAT;
            const double pump = 0.8 + 0.2 * (1.0 - std::exp (-since / 0.09));
            audio.setSample (0, i, (float) (hpL * pump));
            audio.setSample (1, i, (float) (hpR * pump));
        }
        const int fadeIn = (int) (0.4 * SR), fadeOut = (int) (2.5 * SR);
        for (int ch = 0; ch < 2; ++ch)
        {
            audio.applyGainRamp (ch, 0, fadeIn, 0.0f, 1.0f);
            audio.applyGainRamp (ch, totalSamples - fadeOut, fadeOut, 1.0f, 0.0f);
        }
        const float peak = audio.getMagnitude (0, totalSamples);
        if (peak > 0.0f)
            audio.applyGain (0.89f / peak);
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
    outDir.getChildFile ("events.json").replaceWithText (juce::JSON::toString (juce::var (root)));
    std::printf ("done, %d notes\n", noteCount);
    return 0;
}
