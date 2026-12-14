#pragma once
// Grinder - Call & Response und MIDI-Export (ohne JUCE, daher einzeln testbar).
//
// makeResponse(): baut aus der laufenden Sequenz (Call) eine Antwort-Sequenz (Response).
//   Die Tonleiter wird aus den Steps erkannt, alle neuen Toene bleiben darin.
//   MIRROR  = Melodie auf den Kopf gestellt (diatonisch um den Grundton gespiegelt)
//   REVERSE = Sequenz rueckwaerts
//   ANSWER  = gleicher Rhythmus, eine Quinte versetzt (Dominante); der letzte Ton loest auf
//             den Grundton auf (endet der Call schon auf dem Grundton, endet die Antwort offen
//             auf der Quinte)
//   VARY    = erste Haelfte bleibt, zweite Haelfte wird variiert
//   Tension = zusaetzliche Veraenderung (0 = nah am Original, 1 = frei und spannungsreich)
//   Seed    = welche Variante (NEW wuerfelt eine andere)
//   Alles ohne Speicher-Allokation, damit es auch im Audio-Thread laufen kann.
//
// render(): spielt eine Sequenz ueber eine Anzahl Beats durch und liefert Noten (fuer MIDI-Files).
#include "SeqCore.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gr
{
enum RespMode { kMirror = 0, kReverse = 1, kAnswer = 2, kVary = 3 };

namespace phrase
{
    struct Scale { int n; int pc[7]; };
    // Reihenfolge = Vorrang bei Gleichstand (Moll zuerst: House/Techno)
    inline const Scale* scales (int& count)
    {
        static const Scale s[] = {
            { 7, { 0, 2, 3, 5, 7, 8, 10 } },   // Moll (aeolisch)
            { 7, { 0, 2, 4, 5, 7, 9, 11 } },   // Dur
            { 7, { 0, 2, 3, 5, 7, 9, 10 } },   // dorisch
            { 7, { 0, 1, 3, 5, 7, 8, 10 } },   // phrygisch
            { 7, { 0, 2, 4, 5, 7, 9, 10 } },   // mixolydisch
            { 7, { 0, 2, 3, 5, 7, 8, 11 } },   // harmonisch Moll
        };
        count = (int) (sizeof (s) / sizeof (s[0]));
        return s;
    }

    inline int mod12 (int a) { return ((a % 12) + 12) % 12; }

    // Tonleiter, die am besten zu den gespielten Steps passt (Grundton = 0)
    inline Scale detect (const Settings& s)
    {
        int hist[12] = {};
        hist[0] += 2;   // Grundton zaehlt immer
        for (int i = 0; i < std::clamp (s.len, 1, kSteps); ++i)
            if (s.steps[i].mode == kOn)
                hist[mod12 (s.steps[i].pitch)]++;
        int count = 0;
        const Scale* sc = scales (count);
        int best = 0, bestScore = -1000;
        for (int k = 0; k < count; ++k)
        {
            bool in[12] = {};
            for (int j = 0; j < sc[k].n; ++j) in[sc[k].pc[j]] = true;
            int score = 0;
            for (int p = 0; p < 12; ++p) score += in[p] ? hist[p] : -2 * hist[p];
            if (score > bestScore) { bestScore = score; best = k; }
        }
        return sc[best];
    }

    // Halbton -> diatonische Stufe (naechster Ton der Tonleiter); Stufe 7 = Oktave
    inline int toDegree (const Scale& sc, int semis)
    {
        const int oct = (int) std::floor ((double) semis / 12.0);
        const int pc = semis - oct * 12;
        int bestJ = 0, bestD = 100;
        for (int j = 0; j <= sc.n; ++j)
        {
            const int v = j < sc.n ? sc.pc[j] : 12;
            const int d = std::abs (v - pc);
            if (d < bestD) { bestD = d; bestJ = j; }
        }
        return oct * sc.n + bestJ;
    }
    inline int fromDegree (const Scale& sc, int deg)
    {
        const int oct = (int) std::floor ((double) deg / (double) sc.n);
        const int j = deg - oct * sc.n;
        return oct * 12 + sc.pc[j];
    }
    inline bool inScale (const Scale& sc, int semis)
    {
        const int pc = mod12 (semis);
        for (int j = 0; j < sc.n; ++j) if (sc.pc[j] == pc) return true;
        return false;
    }

    // Kleiner deterministischer Zufall (pro Step und Seed gleich -> Antwort bleibt stabil)
    inline float hashf (std::uint32_t seed, int a, int b)
    {
        std::uint32_t x = seed * 0x9E3779B1u ^ (std::uint32_t) (a * 0x85EBCA77) ^ (std::uint32_t) (b * 0xC2B2AE3D);
        x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
        return (float) (x >> 8) / 16777216.0f;
    }

    // Absolute Hoehe eines Steps (Halbtoene vom Grundton) und zurueck in Pitch + Oktave
    inline int absOf (const Step& st) { return st.pitch + 12 * st.oct; }
    inline void setAbs (Step& st, int a)
    {
        a = std::clamp (a, -48, 48);
        int oct = 0;
        while (a - 12 * oct > 24 && oct < 2) ++oct;
        while (a - 12 * oct < -24 && oct > -2) --oct;
        st.oct = oct;
        st.pitch = std::clamp (a - 12 * oct, -24, 24);
    }
}

// Antwort-Sequenz aus dem Call (gleiche Laenge, Rate, Gate ...)
inline Settings makeResponse (const Settings& call, int mode, float tension, std::uint32_t seed)
{
    using namespace phrase;
    Settings r = call;
    const int L = std::clamp (call.len, 1, kSteps);
    const Scale sc = detect (call);

    int onIdx[kSteps], nOn = 0;
    for (int i = 0; i < L; ++i) if (call.steps[i].mode == kOn) onIdx[nOn++] = i;

    switch (mode)
    {
        case kMirror:
            for (int i = 0; i < L; ++i)
            {
                const int a = absOf (call.steps[i]);
                setAbs (r.steps[i], inScale (sc, a) ? fromDegree (sc, -toDegree (sc, a)) : -a);
            }
            break;

        case kReverse:
            for (int i = 0; i < L; ++i)
            {
                r.steps[i] = call.steps[L - 1 - i];
                // Slide verbindet Step i mit i+1: rueckwaerts gehoert er an den Step davor
                r.steps[i].slide = (L - 2 - i >= 0) ? call.steps[L - 2 - i].slide : false;
            }
            break;

        case kAnswer:
        {
            // Eine Quinte versetzt; Lage so, dass die Antwort im gleichen Register bleibt
            double mean = 0.0;
            for (int k = 0; k < nOn; ++k) mean += absOf (call.steps[onIdx[k]]);
            mean = nOn > 0 ? mean / nOn : 0.0;
            int bestShift = 4;
            double bestDist = 1.0e9;
            for (int shift : { 4, -3 })   // Quinte rauf oder Quarte runter (gleicher Ton)
            {
                double m = 0.0;
                for (int k = 0; k < nOn; ++k) m += fromDegree (sc, toDegree (sc, absOf (call.steps[onIdx[k]])) + shift);
                m = nOn > 0 ? m / nOn : 0.0;
                if (std::fabs (m - mean - 2.0) < bestDist) { bestDist = std::fabs (m - mean - 2.0); bestShift = shift; }
            }
            for (int i = 0; i < L; ++i)
                setAbs (r.steps[i], fromDegree (sc, toDegree (sc, absOf (call.steps[i])) + bestShift));
            if (nOn > 0)
            {
                // Schluss: auf den Grundton aufloesen (bzw. offen auf der Quinte, wenn der Call schon dort endet)
                const int last = onIdx[nOn - 1];
                const bool callEndsHome = mod12 (absOf (call.steps[last])) == 0;
                const int target = callEndsHome ? 7 : 0;
                const int cur = absOf (r.steps[last]);
                int best = target, bd = 1000;
                for (int o = -3; o <= 3; ++o)
                {
                    const int c = target + 12 * o;
                    if (std::abs (c - cur) < bd) { bd = std::abs (c - cur); best = c; }
                }
                setAbs (r.steps[last], best);
            }
            break;
        }

        case kVary:
        default:
            // zweite Haelfte: Nachbartoene in der Tonleiter, Rhythmus bleibt
            for (int k = nOn / 2; k < nOn; ++k)
            {
                const int i = onIdx[k];
                const float h = hashf (seed, i, 1);
                const int step = h < 0.35f ? 1 : (h < 0.7f ? -1 : (h < 0.85f ? 2 : -2));
                setAbs (r.steps[i], fromDegree (sc, toDegree (sc, absOf (call.steps[i])) + step));
            }
            break;
    }

    // Tension: weitere Veraenderung je Step (deterministisch pro Seed)
    const float t = std::clamp (tension, 0.0f, 1.0f);
    if (t > 0.0f)
    {
        int nowOn = 0;
        for (int i = 0; i < L; ++i) if (r.steps[i].mode == kOn) ++nowOn;
        int lastOn = -1;
        for (int i = L - 1; i >= 0; --i) if (r.steps[i].mode == kOn) { lastOn = i; break; }
        for (int i = 0; i < L; ++i)
        {
            auto& st = r.steps[i];
            if (st.mode == kSkip) continue;
            const bool keepEnd = (mode == kAnswer && i == lastOn);   // Aufloesung nicht zerstoeren
            if (st.mode == kOn && ! keepEnd && hashf (seed, i, 2) < t * 0.6f)
            {
                const float h = hashf (seed, i, 3);
                int d = h < 0.5f ? 1 : -1;
                if (t > 0.5f && hashf (seed, i, 4) < t - 0.4f) d *= 2;
                int a = fromDegree (sc, toDegree (sc, absOf (st)) + d);
                if (t > 0.65f && hashf (seed, i, 5) < (t - 0.65f) * 0.8f)
                    a += (hashf (seed, i, 6) < 0.5f ? 1 : -1);   // chromatischer Nachbarton = Spannung
                setAbs (st, a);
            }
            if (! keepEnd && hashf (seed, i, 7) < t * 0.22f)
            {
                if (st.mode == kOn && nowOn > (L + 1) / 2) { st.mode = kMute; --nowOn; }
                else if (st.mode == kMute) { st.mode = kOn; ++nowOn; }
            }
            if (hashf (seed, i, 8) < t * 0.3f)
                st.accent = ! st.accent;
        }
    }
    return r;
}

// ---- Rendern (fuer MIDI-Files) -------------------------------------------------
struct PNote { double start, len; int note, vel; bool acc = false; };

// Spielt die Sequenz (wie live, aber ohne die RND-Schalter) ab Beat 0 ueber totalBeats durch.
// Ergebnis: Noten mit Beginn und Laenge in Beats, verschoben um offsetBeats.
inline void render (const Settings& s, int root, double totalBeats, double offsetBeats, std::vector<PNote>& out,
                    std::uint32_t seed = 1)
{
    const int L = std::clamp (s.len, 1, kSteps);
    const double rb = kRateBeats[std::clamp (s.rate, 0, kRates - 1)];
    const double delay = (double) std::clamp ((s.swing - 0.5f) * 2.0f, 0.0f, 0.6f) * rb;
    auto pulse = [&] (long long i) { return (double) i * rb + ((i & 1) ? delay : 0.0); };

    int cand[kSteps], nc = 0;
    for (int i = 0; i < L; ++i) if (s.steps[i].mode != kSkip) cand[nc++] = i;
    if (nc == 0) return;

    int stage = -1, dir = 1;
    std::uint32_t rng = seed * 2654435761u + 12345u;
    auto nextStage = [&] () -> int
    {
        if (stage < 0)
        {
            if (s.order == kRev) return cand[nc - 1];
            if (s.order == kRnd) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return cand[rng % (std::uint32_t) nc]; }
            return cand[0];
        }
        if (nc == 1) return cand[0];
        if (s.order == kRnd)
        {
            int r = stage;
            for (int t = 0; t < 5 && r == stage; ++t) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; r = cand[rng % (std::uint32_t) nc]; }
            return r;
        }
        if (s.order == kPing)
        {
            int i = stage;
            for (int t = 0; t < 2 * L + 2; ++t)
            {
                int j = i + dir;
                if (j >= L || j < 0) { dir = -dir; j = i + dir; }
                i = std::clamp (j, 0, L - 1);
                if (s.steps[i].mode != kSkip) return i;
            }
            return cand[0];
        }
        const int d = s.order == kRev ? -1 : 1;
        for (int j = 1; j <= L; ++j) { const int i = ((stage + d * j) % L + L) % L; if (s.steps[i].mode != kSkip) return i; }
        return cand[0];
    };

    const double gate = (double) std::clamp (s.gate, 0.05f, 1.0f) * rb;
    int prev = -1;            // Index der letzten Note in out (fuer Slide)
    bool prevSlide = false;
    for (long long k = 0; ; ++k)
    {
        const double t = pulse (k);
        if (t >= totalBeats - 1.0e-9) break;
        stage = nextStage();
        const auto& st = s.steps[stage];
        if (st.mode != kOn) { prev = -1; prevSlide = false; continue; }
        const int note = std::clamp (root + st.pitch + 12 * st.oct, 0, 127);
        const int vel = std::clamp (st.accent ? s.accVel : s.vel, 1, 127);
        if (prevSlide && prev >= 0)
        {
            auto& p = out[(size_t) prev];
            if (p.note == note)
            {
                // gleiche Note mit Slide: klingt weiter (wie live)
                prevSlide = st.slide;
                p.len = (st.slide ? pulse (k + 1) + 0.02 : t + gate) - (p.start - offsetBeats);
                continue;
            }
            p.len = (t + 0.02) - (p.start - offsetBeats);   // Legato: leichte Ueberlappung
        }
        const double len = st.slide ? pulse (k + 1) - t + 0.02 : gate;
        out.push_back ({ offsetBeats + t, len, note, vel, st.accent });
        prev = (int) out.size() - 1;
        prevSlide = st.slide;
    }
    // Noten am Ende abschneiden
    for (auto& p : out)
        if (p.start < offsetBeats + totalBeats && p.start + p.len > offsetBeats + totalBeats)
            p.len = offsetBeats + totalBeats - p.start;
}
} // namespace gr
