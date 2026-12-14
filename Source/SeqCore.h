#pragma once
// Grinder - Sequencer-Kern (ohne JUCE, daher einzeln testbar).
// Uebernommen aus dem Step-Sequencer von «The One»: jede gespielte MIDI-Note ist der Grundton
// einer 16-Step-Sequenz (Metropolis-Prinzip: Pitch in Halbtoenen, Step ON / MUTE / SKIP,
// Order FWD / REV / PING / RND). Neu gegenueber The One: Ausgabe als MIDI-Noten (Slide = Legato-
// Ueberlappung), Raster am DAW-Tempo mit Quantize und Swing.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gr
{
constexpr int kSteps = 16;
constexpr int kRates = 8;
constexpr double kRateBeats[kRates] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0 };
inline const char* rateName (int i)
{
    static const char* n[kRates] = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" };
    return n[i < 0 ? 0 : (i >= kRates ? kRates - 1 : i)];
}
constexpr int kDefaultRate = 4;   // 1/16

enum StepMode { kOn = 0, kMute = 1, kSkip = 2 };
enum Order { kFwd = 0, kRev = 1, kPing = 2, kRnd = 3 };

struct Step
{
    int pitch = 0;        // Halbtoene, -24..24
    int oct = 0;          // -2..+2
    bool slide = false;   // gleitet in den naechsten Step (Legato-Ueberlappung)
    bool accent = false;
    int mode = kOn;
};

struct Settings
{
    bool on = true, latch = false, quant = true;
    int rate = kDefaultRate;
    int len = kSteps;
    float gate = 0.5f;        // Anteil des Rasters
    int order = kFwd;
    float rnd = 0.3f;         // Wahrscheinlichkeit fuer die RND-Schalter
    bool rndPitch = false, rndOct = false, rndAcc = false;
    float velRnd = 0.0f;
    float swing = 0.5f;       // 0.5 = gerade, 0.667 = triolisch
    int vel = 70, accVel = 127;
    Step steps[kSteps];
};

struct Clock
{
    double sampleRate = 44100.0, bpm = 120.0;
    bool hostPlaying = false, hasPpq = false;
    double ppq = 0.0;
};

struct NoteIn  { int offset; bool on; int note; };
struct NoteOut { int offset; bool on; int note; int vel; bool acc = false; };

// Zaehlerstand des Sequencers (fuer LINK: das zweite Grinder uebernimmt ihn vom ersten)
struct SyncState
{
    bool running = false, pendingFirst = true, haveEnd = false, wasHost = false;
    int root = 60, stageIdx = 0, dir = 1, lastRate = -1;
    float lastSwing = -1.0f;
    std::int64_t k = 0;
    double anchor = 0.0, expectedEnd = 0.0, freeBeat = 0.0;
};

class Core
{
public:
    void reset()
    {
        running = false; sounding = -1; offActive = false; prevSlide = false; keys.clear();
        haveEnd = false; freeBeat = 0.0; wasHost = false; lastRate = -1; lastSwing = -1.0f;
        shownStage = -1; shownRoot = -1;
    }

    // Alles stumm, Sequenz stoppen (Panic / Plugin aus)
    void stopAll (std::vector<NoteOut>& out, int offset = 0)
    {
        o = &out;
        stopRun (offset);
        keys.clear();
    }

    void process (const Settings& settings, const Clock& clock, const NoteIn* in, int nIn, int numSamples, std::vector<NoteOut>& out)
    {
        cfg = &settings; o = &out; n = numSamples;
        spb = 60.0 / std::clamp (clock.bpm, 20.0, 999.0) * clock.sampleRate;
        const bool hostRun = clock.hostPlaying && clock.hasPpq;
        beat0 = hostRun ? clock.ppq : freeBeat;
        rBeats = kRateBeats[std::clamp (cfg->rate, 0, kRates - 1)];
        delay = (double) std::clamp ((cfg->swing - 0.5f) * 2.0f, 0.0f, 0.6f) * rBeats;

        if (! cfg->on)
        {
            stopRun (0);
            keys.clear();
        }
        else
        {
            if (running && wasHost && ! hostRun)
                stopRun (0);   // DAW gestoppt: Sequenz stoppt mit, auch im Latch-Modus
            const bool jump = haveEnd && std::fabs (beat0 - expectedEnd) > 1.0e-3;
            if (running && (jump || (hostRun && ! wasHost)))
            {
                // Sprung im DAW-Transport oder Play gedrueckt: Raster der DAW, Sequenz ab Step 1
                noteOffNow (0);
                offActive = false; prevSlide = false;
                anchor = 0.0;
                k = firstPulseAtOrAfter (beat0);
                if (hostRun && ! wasHost) pendingFirst = true;
            }
            else if (running && (cfg->rate != lastRate || std::fabs (cfg->swing - lastSwing) > 1.0e-6f))
                k = firstPulseAtOrAfter (beat0);   // Raster geaendert: keine Doppeltrigger
            if (running && ! cfg->latch && keys.empty())
                stopRun (0);
            if (! running && hostRun && ! wasHost && ! keys.empty())
                startRun (0);   // DAW startet, Taste wird noch gehalten
        }
        lastRate = cfg->rate; lastSwing = cfg->swing;

        if (cfg->on)
            for (int i = 0; i < nIn; ++i)
            {
                const auto& e = in[i];
                const int off = std::clamp (e.offset, 0, n - 1);
                advanceTo (off);
                if (e.on)
                {
                    keys.erase (std::remove (keys.begin(), keys.end(), e.note), keys.end());
                    keys.push_back (e.note);
                    root = e.note;   // letzte Taste = Grundton der Sequenz
                    if (! running) startRun (off);
                }
                else
                {
                    keys.erase (std::remove (keys.begin(), keys.end(), e.note), keys.end());
                    if (! keys.empty()) root = keys.back();
                    else if (! cfg->latch) stopRun (off);
                }
            }
        advanceTo (n);

        expectedEnd = beat0 + (double) n / spb;
        freeBeat = expectedEnd;
        haveEnd = true;
        wasHost = hostRun;
        shownStage = running ? stageIdx : -1;
        shownRoot = running ? root : -1;
    }

    // Anzeige
    int stage() const { return shownStage; }
    int rootNote() const { return shownRoot; }
    int soundingNote() const { return sounding; }
    bool isRunning() const { return running; }
    int lastRoot() const { return root; }               // letzte gespielte Taste (auch wenn die Sequenz steht)
    double nextFreeBeat() const { return freeBeat; }    // Beat-Position ohne laufende DAW

    // LIVE/LINK: Zaehlerstand lesen und uebernehmen
    SyncState getSync() const
    {
        SyncState s;
        s.running = running; s.pendingFirst = pendingFirst; s.haveEnd = haveEnd; s.wasHost = wasHost;
        s.root = root; s.stageIdx = stageIdx; s.dir = dir; s.lastRate = lastRate; s.lastSwing = lastSwing;
        s.k = k; s.anchor = anchor; s.expectedEnd = expectedEnd; s.freeBeat = freeBeat;
        return s;
    }
    // Uebernimmt den Stand; eine klingende Note wird beendet, wenn die Sequenz dort nicht mehr laeuft
    void setSync (const SyncState& s, std::vector<NoteOut>& out)
    {
        o = &out;
        if (running && ! s.running) stopRun (0);
        if (! s.running) prevSlide = false;
        running = s.running; pendingFirst = s.pendingFirst; haveEnd = s.haveEnd; wasHost = s.wasHost;
        root = s.root; stageIdx = s.stageIdx; dir = s.dir; lastRate = s.lastRate; lastSwing = s.lastSwing;
        k = s.k; anchor = s.anchor; expectedEnd = s.expectedEnd; freeBeat = s.freeBeat;
    }

private:
    const Settings* cfg = nullptr;
    std::vector<NoteOut>* o = nullptr;
    int n = 0;
    double spb = 22050.0, beat0 = 0.0, rBeats = 0.25, delay = 0.0;
    double freeBeat = 0.0, expectedEnd = 0.0, anchor = 0.0;
    bool haveEnd = false, wasHost = false;
    int lastRate = -1; float lastSwing = -1.0f;
    std::int64_t k = 0;

    std::vector<int> keys;
    int root = 60, stageIdx = 0, dir = 1, sounding = -1;
    int shownStage = -1, shownRoot = -1;
    bool running = false, pendingFirst = true, prevSlide = false, offActive = false;
    double offBeat = 0.0;
    std::uint32_t rng = 0x1234abcdu;

    // ---- Zufall (xorshift) -------------------------------------------------------
    std::uint32_t next32() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
    int nextInt (int m) { return (int) (next32() % (std::uint32_t) m); }
    float nextFloat() { return (float) (next32() >> 8) / 16777216.0f; }
    bool nextBool() { return (next32() & 1u) != 0; }

    // ---- Raster ----------------------------------------------------------------
    double pulseTime (std::int64_t i) const { return anchor + (double) i * rBeats + ((i & 1) ? delay : 0.0); }
    std::int64_t firstPulseAtOrAfter (double beat) const
    {
        std::int64_t i = (std::int64_t) std::floor ((beat - anchor) / rBeats) - 1;
        while (pulseTime (i) < beat - 1.0e-6) ++i;
        return i;
    }

    // ---- Steps ---------------------------------------------------------------
    int modeOf (int s) const { return cfg->steps[std::clamp (s, 0, kSteps - 1)].mode; }
    int len() const { return std::clamp (cfg->len, 1, kSteps); }

    int nextStage (int s)
    {
        const int L = len();
        int cand[kSteps], nc = 0;
        for (int i = 0; i < L; ++i) if (modeOf (i) != kSkip) cand[nc++] = i;
        if (s >= L) s %= L;
        if (nc == 0) return std::clamp (s, 0, L - 1);
        if (nc == 1) return cand[0];
        if (cfg->order == kRnd)
        {
            int r = cand[nextInt (nc)];
            for (int t = 0; t < 4 && r == s; ++t) r = cand[nextInt (nc)];
            return r;
        }
        if (cfg->order == kPing)
        {
            int i = s;
            for (int t = 0; t < 2 * L + 2; ++t)
            {
                int j = i + dir;
                if (j >= L || j < 0) { dir = -dir; j = i + dir; }
                i = std::clamp (j, 0, L - 1);
                if (modeOf (i) != kSkip) return i;
            }
            return cand[0];
        }
        const int d = cfg->order == kRev ? -1 : 1;
        for (int j = 1; j <= L; ++j) { const int i = ((s + d * j) % L + L) % L; if (modeOf (i) != kSkip) return i; }
        return cand[0];
    }

    int firstStage()
    {
        dir = 1;
        const int L = len();
        if (cfg->order == kRev) return nextStage (0);   // rueckwaerts: letzte aktive Stufe
        if (cfg->order == kRnd) return nextStage (-1);
        for (int i = 0; i < L; ++i) if (modeOf (i) != kSkip) return i;
        return 0;
    }

    // ---- Ausgabe ---------------------------------------------------------------
    void noteOffNow (int pos)
    {
        if (sounding >= 0) { o->push_back ({ pos, false, sounding, 0 }); sounding = -1; }
    }

    void startRun (int off)
    {
        running = true; pendingFirst = true; prevSlide = false; offActive = false; dir = 1;
        const double now = beat0 + (double) off / spb;
        if (cfg->quant) { anchor = 0.0; k = firstPulseAtOrAfter (now); }
        else            { anchor = now; k = 0; }   // erster Step sofort, Raster ab Tastendruck
    }

    void stopRun (int off)
    {
        noteOffNow (off);
        running = false; offActive = false; prevSlide = false;
    }

    void fire (int pos, double t)
    {
        stageIdx = pendingFirst ? firstStage() : nextStage (stageIdx);
        pendingFirst = false;
        const int st = stageIdx;
        const auto& S = cfg->steps[st];
        if (S.mode != kOn) { noteOffNow (pos); offActive = false; prevSlide = false; return; }   // MUTE

        // Zufall: Pitch von einem anderen aktiven Step, Oktave springt, Accent kippt
        auto roll = [&] { return cfg->rnd > 0.0f && nextFloat() < cfg->rnd; };
        int pitch = S.pitch, oct = S.oct;
        bool acc = S.accent;
        if (cfg->rndPitch && roll())
        {
            int cand[kSteps], nc = 0;
            for (int i = 0; i < len(); ++i) if (i != st && modeOf (i) == kOn) cand[nc++] = i;
            if (nc > 0) pitch = cfg->steps[cand[nextInt (nc)]].pitch;
        }
        if (cfg->rndOct && roll())
        {
            // Sprung auf eine andere Oktave im Bereich -2..+2 (kleine Spruenge bevorzugt)
            static const int jumps[] = { -2, -1, -1, 1, 1, 2 };
            int cand[6], nc = 0;
            for (int j : jumps) if (oct + j >= -2 && oct + j <= 2) cand[nc++] = j;
            if (nc > 0) oct += cand[nextInt (nc)];
        }
        if (cfg->rndAcc && roll()) acc = ! acc;

        const int note = std::clamp (root + pitch + 12 * oct, 0, 127);
        float v = (float) (acc ? cfg->accVel : cfg->vel);
        if (cfg->velRnd > 0.0f) v *= 1.0f + (nextFloat() * 2.0f - 1.0f) * cfg->velRnd * 0.45f;
        const int vel = std::clamp ((int) std::lround (v), 1, 127);

        if (prevSlide && sounding >= 0)
        {
            // Slide: neue Note kommt, bevor die alte endet (Legato / Glide im Ziel-Synth)
            if (note != sounding)
            {
                const int old = sounding;
                o->push_back ({ pos, true, note, vel, acc });
                o->push_back ({ pos, false, old, 0 });
                sounding = note;
            }
        }
        else
        {
            noteOffNow (pos);
            o->push_back ({ pos, true, note, vel, acc });
            sounding = note;
        }
        prevSlide = S.slide;
        offActive = ! prevSlide;
        offBeat = t + (double) std::clamp (cfg->gate, 0.05f, 1.0f) * rBeats;
    }

    void advanceTo (int endSample)
    {
        while (running)
        {
            const double tp = pulseTime (k);
            const double tpS = (tp - beat0) * spb;
            const double toS = offActive ? (offBeat - beat0) * spb : 1.0e18;
            const double next = std::min (tpS, toS);
            if (next >= (double) endSample) break;
            const int at = std::clamp ((int) std::floor (next + 0.5), 0, n - 1);
            if (toS <= tpS) { noteOffNow (at); offActive = false; }
            else { ++k; fire (at, tp); }
        }
    }
};
} // namespace gr
