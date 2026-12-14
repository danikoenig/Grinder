#pragma once
// Grinder - LINK: Verbindung zwischen Grinder-Instanzen im selben DAW-Prozess.
//
// Jede Instanz bekommt eine Nummer (GRINDER 1, 2, ...). Eine Instanz mit LINK an folgt dem
// ersten Grinder ohne LINK (dem Leader): Sie spielt nur die Antwort, der Leader nur den Call.
// Der Leader veroeffentlicht pro Block seine Sequenz, die Call&Response-Einstellungen und den
// Zaehlerstand (vor und nach dem Block, jeweils mit Beat-Position). Der Follower nimmt den
// Stand, dessen Beat zu seinem Blockanfang passt - egal, in welcher Reihenfolge die DAW die
// Spuren rechnet. Alles lock-frei (Seqlock), damit es im Audio-Thread laufen darf.
#include "SeqCore.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace gr
{
struct LinkData
{
    Settings call;
    int mode = 2, bars = 1, bpb = 4;
    float tension = 0.3f;
    std::uint32_t seed = 1;
    bool hostRun = false;
    SyncState atStart, atEnd;
    double beatStart = 0.0, beatEnd = 0.0;
};

class LinkHub
{
public:
    static constexpr int kSlots = 32;

    // Neue Instanz anmelden: kleinste freie Nummer (1-basiert), -1 wenn voll
    int join()
    {
        for (int i = 0; i < kSlots; ++i)
        {
            bool expected = false;
            if (slots[(size_t) i].used.compare_exchange_strong (expected, true))
            {
                auto& s = slots[(size_t) i];
                s.follower.store (false); s.linkedTo.store (0); s.published.store (false);
                return i + 1;
            }
        }
        return -1;
    }
    void leave (int id)
    {
        if (id < 1 || id > kSlots) return;
        auto& s = slots[(size_t) id - 1];
        s.follower.store (false); s.linkedTo.store (0); s.published.store (false);
        s.used.store (false);
    }

    void setFollower (int id, bool f) { if (valid (id)) slots[(size_t) id - 1].follower.store (f); }
    void setLinkedTo (int id, int leader) { if (valid (id)) slots[(size_t) id - 1].linkedTo.store (leader); }
    int linkedTo (int id) const { return valid (id) ? slots[(size_t) id - 1].linkedTo.load() : 0; }

    bool isLeaderCandidate (int id) const
    {
        return valid (id) && slots[(size_t) id - 1].used.load() && ! slots[(size_t) id - 1].follower.load()
               && slots[(size_t) id - 1].published.load();
    }

    // Leader fuer einen Follower: der gewuenschte, sonst der mit der kleinsten Nummer
    int pickLeader (int self, int wanted) const
    {
        if (wanted != self && isLeaderCandidate (wanted)) return wanted;
        for (int i = 1; i <= kSlots; ++i)
            if (i != self && isLeaderCandidate (i)) return i;
        return 0;
    }
    // Naechster Leader nach "current" (zum Durchschalten per Klick)
    int nextLeader (int self, int current) const
    {
        for (int d = 1; d <= kSlots; ++d)
        {
            const int i = (current - 1 + d) % kSlots + 1;
            if (i != self && isLeaderCandidate (i)) return i;
        }
        return 0;
    }
    int leaderCount (int self) const
    {
        int n = 0;
        for (int i = 1; i <= kSlots; ++i) if (i != self && isLeaderCandidate (i)) ++n;
        return n;
    }

    // Hat dieser Leader einen verbundenen Follower?
    bool hasFollower (int leader) const
    {
        for (int i = 0; i < kSlots; ++i)
        {
            const auto& s = slots[(size_t) i];
            if (s.used.load() && s.follower.load() && s.linkedTo.load() == leader) return true;
        }
        return false;
    }

    // Leader schreibt (nur ein Schreiber pro Slot)
    void publish (int id, const LinkData& d)
    {
        if (! valid (id)) return;
        auto& s = slots[(size_t) id - 1];
        s.seq.fetch_add (1, std::memory_order_acq_rel);    // ungerade = wird geschrieben
        std::memcpy (&s.data, &d, sizeof (LinkData));
        s.seq.fetch_add (1, std::memory_order_acq_rel);
        s.published.store (true);
    }
    // Follower liest; false, wenn gerade geschrieben wird (dann diesen Block ohne Abgleich)
    bool read (int id, LinkData& out) const
    {
        if (! valid (id)) return false;
        const auto& s = slots[(size_t) id - 1];
        for (int attempt = 0; attempt < 4; ++attempt)
        {
            const auto a = s.seq.load (std::memory_order_acquire);
            if (a & 1u) continue;
            std::memcpy (&out, &s.data, sizeof (LinkData));
            std::atomic_thread_fence (std::memory_order_acquire);
            if (s.seq.load (std::memory_order_acquire) == a) return true;
        }
        return false;
    }

private:
    static bool valid (int id) { return id >= 1 && id <= kSlots; }
    struct Slot
    {
        std::atomic<bool> used { false }, follower { false }, published { false };
        std::atomic<int> linkedTo { 0 };
        std::atomic<std::uint32_t> seq { 0 };
        LinkData data;
    };
    std::array<Slot, kSlots> slots;
};
} // namespace gr
