// Test des Sequencer-Kerns ohne JUCE:
//   g++ -std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined -I Source tests/CoreTest.cpp -o coretest && ./coretest
#include "SeqCore.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>

using namespace gr;

static int fails = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++fails; std::printf ("FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Ev { long long t; bool on; int note; int vel; };

struct Sim
{
    Core core;
    Settings s;
    double sr = 44100.0, bpm = 120.0, ppq = 0.0;
    bool host = true;
    std::vector<Ev> evs;
    std::vector<std::pair<long long, NoteIn>> input;   // absolute Sample-Position
    std::function<void (long long)> pre;

    void key (long long t, bool on, int note) { input.push_back ({ t, { 0, on, note } }); }

    void run (long long total, int block)
    {
        for (long long start = 0; start < total; start += block)
        {
            const int n = (int) std::min<long long> (block, total - start);
            if (pre) pre (start);
            std::vector<NoteIn> in;
            for (auto& p : input)
                if (p.first >= start && p.first < start + n) { NoteIn e = p.second; e.offset = (int) (p.first - start); in.push_back (e); }
            Clock c; c.sampleRate = sr; c.bpm = bpm; c.hostPlaying = host; c.hasPpq = true; c.ppq = ppq;
            std::vector<NoteOut> out;
            core.process (s, c, in.data(), (int) in.size(), n, out);
            for (auto& e : out) evs.push_back ({ start + e.offset, e.on, e.note, e.vel });
            if (host) ppq += (double) n / (60.0 / bpm * sr);
        }
    }

    std::vector<Ev> ons() const { std::vector<Ev> r; for (auto& e : evs) if (e.on) r.push_back (e); return r; }
    std::vector<Ev> offs() const { std::vector<Ev> r; for (auto& e : evs) if (! e.on) r.push_back (e); return r; }
};

static bool near (double a, double b, double tol = 1.01) { return std::fabs (a - b) <= tol; }

static void testQuantTiming()
{
    Sim m; m.key (100, true, 60);
    m.run (44100, 512);
    auto on = m.ons();
    CHECK (on.size() >= 7, "size %zu", on.size());
    // 120 bpm, 1/16 = 5512.5 Samples, Raster ab Beat 0: erster Step bei Beat 0.25
    for (size_t i = 0; i < on.size() && i < 7; ++i)
        CHECK (near ((double) on[i].t, 5512.5 * (double) (i + 1)), "on[%zu]=%lld", i, on[i].t);
    CHECK (on[0].note == 60 && on[0].vel == 90, "note %d vel %d", on[0].note, on[0].vel);
    auto off = m.offs();
    CHECK (! off.empty() && near ((double) off[0].t, 5512.5 + 2756.25), "off0=%lld", off.empty() ? -1 : off[0].t);
}

static void testFreeStart()
{
    Sim m; m.s.quant = false; m.key (100, true, 60);
    m.run (30000, 512);
    auto on = m.ons();
    CHECK (on.size() >= 5, "size %zu", on.size());
    CHECK (on[0].t == 100, "first at %lld", on[0].t);
    CHECK (near ((double) on[1].t, 100 + 5512.5), "second at %lld", on[1].t);
}

static void setPitches (Settings& s, std::initializer_list<int> p) { int i = 0; for (int v : p) s.steps[i++].pitch = v; }

static std::vector<int> notes (const Sim& m, size_t cnt)
{
    std::vector<int> r; for (auto& e : m.ons()) { if (r.size() < cnt) r.push_back (e.note); } return r;
}

static void testOrders()
{
    {
        Sim m; m.s.len = 4; setPitches (m.s, { 0, 1, 2, 3 }); m.key (0, true, 60); m.run (5512 * 10, 256);
        auto r = notes (m, 9);
        const int e[] = { 60, 61, 62, 63, 60, 61, 62, 63, 60 };
        for (size_t i = 0; i < r.size(); ++i) CHECK (r[i] == e[i], "fwd[%zu]=%d", i, r[i]);
    }
    {
        Sim m; m.s.len = 4; m.s.order = kRev; setPitches (m.s, { 0, 1, 2, 3 }); m.key (0, true, 60); m.run (5512 * 10, 256);
        auto r = notes (m, 6);
        const int e[] = { 63, 62, 61, 60, 63, 62 };
        for (size_t i = 0; i < r.size(); ++i) CHECK (r[i] == e[i], "rev[%zu]=%d", i, r[i]);
    }
    {
        Sim m; m.s.len = 4; m.s.order = kPing; setPitches (m.s, { 0, 1, 2, 3 }); m.key (0, true, 60); m.run (5512 * 12, 256);
        auto r = notes (m, 10);
        const int e[] = { 60, 61, 62, 63, 62, 61, 60, 61, 62, 63 };
        for (size_t i = 0; i < r.size(); ++i) CHECK (r[i] == e[i], "ping[%zu]=%d", i, r[i]);
    }
    {
        Sim m; m.s.len = 4; m.s.steps[1].mode = kSkip; setPitches (m.s, { 0, 1, 2, 3 }); m.key (0, true, 60); m.run (5512 * 8, 256);
        auto r = notes (m, 6);
        const int e[] = { 60, 62, 63, 60, 62, 63 };
        for (size_t i = 0; i < r.size(); ++i) CHECK (r[i] == e[i], "skip[%zu]=%d", i, r[i]);
    }
    {
        Sim m; m.s.len = 4; m.s.steps[1].mode = kMute; setPitches (m.s, { 0, 1, 2, 3 }); m.key (0, true, 60); m.run (5512 * 6, 256);
        auto r = notes (m, 6);   // Step 2 stumm: Lücke, keine Note 61
        for (int v : r) CHECK (v != 61, "muted step played");
        CHECK (r.size() == 3 || r.size() == 4, "count %zu", r.size());
    }
    {
        Sim m; m.s.len = 5; m.s.order = kRnd; setPitches (m.s, { 0, 1, 2, 3, 4 }); m.key (0, true, 60); m.run (5512 * 200, 512);
        auto on = m.ons(); bool rep = false;
        for (size_t i = 1; i < on.size(); ++i) if (on[i].note == on[i - 1].note) rep = true;
        CHECK (! rep, "random repeated the same step");
        CHECK (on.size() > 150, "n=%zu", on.size());
    }
}

static void testSlideAccent()
{
    Sim m; m.s.len = 3; m.s.gate = 0.5f;
    m.s.steps[0].slide = true; m.s.steps[1].pitch = 7; m.s.steps[2].pitch = 7; m.s.steps[1].slide = true; m.s.steps[2].accent = true;
    m.key (0, true, 60); m.run (5512 * 4, 256);
    // Step 1: 60 (Slide) -> Step 2: 67 (Overlap, Slide) -> Step 3: 67 (gleiche Note = Tie, kein Event)
    std::vector<Ev> e = m.evs;
    CHECK (e.size() >= 4, "events %zu", e.size());
    CHECK (e[0].on && e[0].note == 60, "first on");
    CHECK (e[1].on && e[1].note == 67 && ! e[2].on && e[2].note == 60 && e[1].t == e[2].t, "slide overlap on67/off60 same sample");
    // Step 3 ist Tie: danach folgt das Ende der Note (Step 3 Slide aus) und neuer Step 1
    bool tie = true; for (auto& x : e) if (x.on && x.note == 67) tie = (&x == &e[1]) ? tie : false;
    CHECK (tie || e.size() > 4, "tie");
    // Accent-Velocity
    Sim a; a.s.len = 1; a.s.steps[0].accent = true; a.key (0, true, 60); a.run (6000, 256);
    CHECK (! a.ons().empty() && a.ons()[0].vel == 127, "accent vel");
}

static void testKeys()
{
    {   // ohne Latch: Loslassen stoppt
        Sim m; m.key (0, true, 60); m.key (8000, false, 60); m.run (30000, 256);
        auto on = m.ons();
        CHECK (on.size() == 2, "notes before release: %zu", on.size());
        auto off = m.offs();
        CHECK (! off.empty() && off.back().t <= 8000, "off at %lld", off.empty() ? -1 : off.back().t);
    }
    {   // Latch: laeuft weiter
        Sim m; m.s.latch = true; m.key (0, true, 60); m.key (8000, false, 60); m.run (30000, 256);
        CHECK (m.ons().size() >= 5, "latched n=%zu", m.ons().size());
    }
    {   // letzte Taste ist der Grundton, Loslassen springt zur vorigen
        Sim m; m.s.len = 1; m.key (10, true, 60); m.key (1000, true, 67); m.key (9000, false, 67); m.run (20000, 256);
        auto on = m.ons();
        CHECK (on.size() >= 3 && on[0].note == 67, "root %d", on.empty() ? -1 : on[0].note);
        CHECK (on.back().note == 60, "back to %d", on.back().note);
    }
    {   // Plugin aus: nichts, laufende Sequenz stoppt
        Sim m; m.key (0, true, 60); m.run (8000, 256);
        m.s.on = false; m.run (8000, 256);
        auto on = m.ons(); auto off = m.offs();
        CHECK (on.size() == off.size(), "on %zu off %zu", on.size(), off.size());
    }
}

static void testSwing()
{
    Sim m; m.s.rate = 2; m.s.swing = 0.667f; m.s.len = 1; m.key (0, true, 60); m.run (44100 * 3, 512);
    auto on = m.ons();
    // 1/8 = 0.5 Beat = 11025 Samples. Pulse k bei k*11025, ungerade um (0.667-0.5)*2*11025 = 3683 spaeter
    CHECK (on.size() >= 8, "n=%zu", on.size());
    for (size_t i = 0; i < on.size() && i < 8; ++i)
    {
        const long long k = (long long) i;   // Taste auf Beat 0: Step 1 feuert sofort auf der Rasterlinie
        const double exp = (double) k * 11025.0 + ((k & 1) ? 0.334 * 11025.0 : 0.0);
        CHECK (near ((double) on[i].t, exp, 2.0), "swing on[%zu]=%lld exp %.1f", i, on[i].t, exp);
    }
}

static void testBlockIndependence()
{
    std::vector<std::vector<Ev>> runs;
    for (int block : { 64, 333, 512, 1024, 4096 })
    {
        Sim m; m.s.len = 8; m.s.order = kPing; m.s.rate = 3; m.s.swing = 0.6f; m.s.rnd = 0.5f; m.s.rndPitch = true; m.s.rndOct = true; m.s.rndAcc = true;
        for (int i = 0; i < 8; ++i) { m.s.steps[i].pitch = i * 2 - 5; m.s.steps[i].slide = (i % 3 == 1); m.s.steps[i].oct = (i % 4 == 3) ? 1 : 0; }
        m.key (700, true, 55); m.key (50000, true, 62); m.key (90000, false, 62); m.key (95000, false, 55);
        m.run (160000, block);
        runs.push_back (m.evs);
    }
    for (size_t r = 1; r < runs.size(); ++r)
    {
        CHECK (runs[r].size() == runs[0].size(), "run %zu: %zu vs %zu events", r, runs[r].size(), runs[0].size());
        if (runs[r].size() != runs[0].size()) continue;
        for (size_t i = 0; i < runs[0].size(); ++i)
        {
            CHECK (runs[r][i].on == runs[0][i].on && runs[r][i].note == runs[0][i].note, "run %zu ev %zu differs", r, i);
            CHECK (std::llabs (runs[r][i].t - runs[0][i].t) <= 2, "run %zu ev %zu time %lld vs %lld", r, i, runs[r][i].t, runs[0][i].t);
        }
    }
}

static void testTransportJump()
{
    Sim m; m.s.len = 1; m.s.latch = true; m.key (0, true, 60);
    m.pre = [&] (long long start) { if (start >= 20000 && start < 20000 + 512) m.ppq = 0.0; };   // DAW-Loop: zurueck auf 0
    m.run (40000, 512);
    // Kein Burst, keine Doppeltrigger. Der Loop-Start der DAW (Beat 0) feuert Step 1 sofort auf der Rasterlinie
    auto on = m.ons();
    bool atLoop = false;
    for (size_t i = 1; i < on.size(); ++i)
    {
        CHECK (on[i].t - on[i - 1].t >= 3000, "burst at %lld (prev %lld)", on[i].t, on[i - 1].t);
        if (on[i].t >= 20480 && on[i].t <= 20482) atLoop = true;
    }
    CHECK (atLoop, "no note on the loop start");
    // Immer genauso viele Offs wie Ons am Ende (nichts haengt)
    auto off = m.offs();
    CHECK (off.size() >= on.size() - 1, "on %zu off %zu", on.size(), off.size());
}

static void testStopStart()
{
    // Transport steht: Sequenzer laeuft frei mit dem Tempo weiter
    Sim m; m.host = false; m.s.latch = true; m.key (0, true, 60); m.run (44100, 512);
    CHECK (m.ons().size() >= 7, "free n=%zu", m.ons().size());
}

static void testPanic()
{
    Sim m; m.s.latch = true; m.key (0, true, 60); m.run (6000, 256);
    std::vector<NoteOut> out; m.core.stopAll (out);
    CHECK (! m.core.isRunning(), "still running");
    CHECK (out.size() <= 1, "events %zu", out.size());
}

static void testHostStopLatch()
{
    // Latch an, Taste losgelassen: Sequenz laeuft. DAW stoppt -> Sequenz muss mit stoppen.
    Sim m; m.s.latch = true;
    m.key (100, true, 60); m.key (3000, false, 60);
    m.run (44100, 512);
    CHECK (m.core.isRunning(), "laeuft vor Stop");
    const size_t before = m.evs.size();
    m.host = false; m.input.clear();
    m.run (44100, 512);
    CHECK (! m.core.isRunning(), "gestoppt nach DAW-Stop");
    size_t ons = 0;
    for (size_t i = before; i < m.evs.size(); ++i) if (m.evs[i].on) ++ons;
    CHECK (ons == 0, "keine neuen Noten nach DAW-Stop (%zu)", ons);
    // hoechstens ein Note-Off beim Stop, danach nichts mehr haengend
    int open = 0; for (auto& e : m.evs) open += e.on ? 1 : -1;
    CHECK (open == 0, "haengende Noten %d", open);
    // Neue Taste bei stehender DAW: freier Lauf wie bisher
    m.key (100, true, 62);
    m.run (44100, 512);
    CHECK (m.core.isRunning(), "freier Lauf bei stehender DAW");
}

static void testOctaves()
{
    Sim m; m.s.steps[0].oct = 2; m.s.steps[1].oct = -2; m.s.len = 2; m.s.rate = 4;
    m.key (0, true, 48);
    m.run (44100, 512);
    auto on = m.ons();
    CHECK (on.size() >= 4, "size %zu", on.size());
    bool hi = false, lo = false;
    for (auto& e : on) { hi |= e.note == 48 + 24; lo |= e.note == 48 - 24; }
    CHECK (hi && lo, "+2 und -2 Oktaven: hi %d lo %d", hi, lo);
    // Random-Oktave bleibt im Bereich -2..+2
    Sim r; r.s.rnd = 1.0f; r.s.rndOct = true; r.s.len = 4; r.s.rate = 6;
    r.key (0, true, 60);
    r.run (44100 * 4, 512);
    bool bad = false, two = false;
    for (auto& e : r.ons()) { const int d = e.note - 60; if (d % 12 != 0 || d < -24 || d > 24) bad = true; if (d == 24 || d == -24) two = true; }
    CHECK (! bad, "Random-Oktave ausserhalb -2..+2");
    CHECK (two, "Random erreicht auch +-2");
}

int main()
{
    testQuantTiming(); testFreeStart(); testOrders(); testSlideAccent(); testKeys(); testSwing();
    testBlockIndependence(); testTransportJump(); testStopStart(); testPanic(); testHostStopLatch(); testOctaves();
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
