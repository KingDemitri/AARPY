// Feedback step sequencer. Portable, no JUCE, no allocation.
// Rate and skip feedback formulas were fitted to a recording of the reference device (tools/check.cpp replays it).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace aarpy {
constexpr int kMaxSteps = 32, kMaxHits = 16;
struct Step { float value = .5f, range = 0, vel = 1, chance = 1; int ratchet = 1; bool glide = false, reverse = false; float filt = 0, pan = 0; };
enum class Follow { Off, Rate, Skip, Ricochet };
struct SeqParams
{
    Step step[kMaxSteps];
    int first = 0, last = 15, skip = 1, order = 0; // order: 0 skip, 1 ping-pong, 2 random
    double base = .25, grid = .125;                // step length and quantize grid, beats
    float rateFb = 0, rateBalance = 0, slowOct = 4, fastOct = 4, skipFb = 0, stepFb = 0, swing = 0;
    bool quant = true;
    int bounces = 3;
    double resetBeats = 16;                        // 0 = never
    float mutate = 0; int variation = 0; bool evolve = false;
    float climb = 0; int climbLoops = 4;
    int velLen = 0, filtLen = 0, panLen = 0;       // 0 = move with the steps
    Follow follow = Follow::Off; float followAmt = 0;
    uint32_t seed = 1;
};
struct Hit { double beat = 0, len = 0; int idx = 0; float u = 0, vel = 0, filt = 0, pan = 0, semi = 0; bool glide = false, reverse = false; int rep = 0; };

class Seq
{
public:
    // Jump to a song position: replay from the last reset, so the same bar always plays the same.
    void locate (const SeqParams& p, double beat)
    {
        reset (p.resetBeats > 0 ? std::floor (beat / p.resetBeats) * p.resetBeats : std::floor (beat));
        Hit h[kMaxHits];
        for (int guard = 0; t + 1e-9 < beat && guard < 8000; ++guard) next (p, h);
        if (t < beat) t = beat;
    }
    void reset (double beat) { start = t = beat; pos = 0; count = 0; uPrev = 0; prevPos = -1; dir = 1; pp = 1; }
    double nextBeat() const { return t; }
    int loopIndex (const SeqParams& p) const { const double L = p.resetBeats > 0 ? p.resetBeats : 16; return (int) (((int64_t) std::floor (t / L + 1e-9)) & 0xFFFFF); }

    // The hits of the current step (the first lands on nextBeat()), then moves on. level = input loudness 0..1.
    int next (const SeqParams& p, Hit* out, float level = 0)
    {
        const int lo = std::clamp (p.first, 0, kMaxSteps - 1), hi = std::clamp (p.last, lo, kMaxSteps - 1), n = hi - lo + 1;
        const float fol = level * p.followAmt;
        const float rateFb = p.rateFb + (p.follow == Follow::Rate ? fol : 0.f);
        const float skipFb = p.skipFb + (p.follow == Follow::Skip ? fol : 0.f);
        const float stepFb = std::clamp (p.stepFb + (p.follow == Follow::Ricochet ? fol : 0.f), -1.f, 1.f);
        loop = loopIndex (p); seedNow = p.seed;

        const int idx0 = lo + mod (pos + (int) std::lround (stepFb * (float) (n - 1) * uPrev), n);
        int idx = idx0; float u = pick (p, idx, 0);

        // rate feedback: up to 4 octaves of tempo at 100%, held between the Fastest and Slowest limits
        const bool bent = std::abs (rateFb) > 1e-4f;
        const float oct = std::clamp (-rateFb * 4.f * (u - p.rateBalance), -p.fastOct, p.slowOct);
        double d = p.base * std::exp2 ((double) oct), end = t + d;
        if (bent && p.quant) end = std::max (t + p.grid, std::round (end / p.grid) * p.grid);
        else if (! bent) end += (count & 1 ? -1 : 1) * .4 * (double) p.swing * p.base;
        end = std::max (end, t + .004);
        d = end - t;

        int m = 0;
        const Step& s = p.step[idx];
        if (rnd (7) < s.chance && laneOf (p, p.velLen, idx, lo).vel > .004f)
        {
            const int rat = std::clamp (s.ratchet, 1, 8);
            const int nb = rat > 1 ? 0 : std::min (p.bounces, (int) std::lround (std::abs (stepFb) * (float) p.bounces * u * 1.25f));
            for (int r = 0; r < rat; ++r) { out[m] = make (p, idx, lo, u, t + d * r / rat, d / rat); out[m].vel *= 1.f - .08f * (float) r; out[m].rep = r; ++m; }
            if (nb > 0) // a bouncing ball: each gap is 0.72 of the one before
            {
                double sum = 0, g = 1; for (int b = 0; b <= nb; ++b) { sum += g; g *= .72; }
                double at = t, gap = d / sum; out[0].len = gap; float ub = u;
                for (int b = 1; b <= nb && m < kMaxHits; ++b)
                {
                    at += gap; gap *= .72;
                    idx = lo + mod (idx - lo + (int) std::lround (stepFb * (float) (n - 1) * ub), n);
                    ub = pick (p, idx, b);
                    out[m] = make (p, idx, lo, ub, at, gap); out[m].vel *= std::pow (.86f, (float) b); out[m].rep = b; ++m;
                }
            }
        }
        uPrev = u;
        move (p, n, (int) std::lround ((float) p.skip + skipFb * 15.f * u), std::abs (skipFb) > 1e-4f);
        t = end; ++count;
        if (p.resetBeats > 0) // never run past the reset line
        {
            const double line = (std::floor (start / p.resetBeats + 1e-9) + 1) * p.resetBeats;
            if (t >= line - 1e-6) { for (int i = 0; i < m; ++i) out[i].len = std::min (out[i].len, std::max (.01, line - out[i].beat)); reset (line); }
        }
        return m;
    }
    // what a step plays after mutation (for the display)
    static float mutated (const SeqParams& p, int i, int loopIdx)
    {
        const int v = (p.variation + (p.evolve ? loopIdx : 0)) % 1000;
        const float base = p.step[i].value;
        if (p.mutate <= 0 || hash ((uint32_t) (v * 977 + i * 31 + 5), 3) >= p.mutate) return base;
        return std::clamp (base + (hash ((uint32_t) (v * 977 + i * 31 + 5), 9) - .5f) * (.35f + p.mutate), 0.f, 1.f);
    }
private:
    static int mod (int a, int n) { a %= n; return a < 0 ? a + n : a; }
    static float hash (uint32_t a, uint32_t salt)
    {
        uint32_t h = a * 2654435761u ^ salt * 1274126177u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
        return (float) (h >> 8) / 16777216.f;
    }
    float rnd (int salt) const { return hash (seedNow * 7919u ^ (uint32_t) (count * 40503) ^ (uint32_t) (std::llround (start * 16) * 97), (uint32_t) salt); }
    float pick (const SeqParams& p, int i, int b) const { return std::clamp (mutated (p, i, loop) + p.step[i].range * rnd (11 + b), 0.f, 1.f); }
    const Step& laneOf (const SeqParams& p, int len, int idx, int lo) const { return p.step[len > 0 ? std::min (kMaxSteps - 1, lo + (int) (count % len)) : idx]; }
    Hit make (const SeqParams& p, int idx, int lo, float u, double at, double len) const
    {
        Hit h; h.beat = at; h.len = len; h.idx = idx; h.u = u;
        h.vel = laneOf (p, p.velLen, idx, lo).vel; h.filt = laneOf (p, p.filtLen, idx, lo).filt; h.pan = laneOf (p, p.panLen, idx, lo).pan;
        h.glide = p.step[idx].glide; h.reverse = p.step[idx].reverse;
        h.semi = p.climb * (float) (loop % std::max (1, p.climbLoops));
        return h;
    }
    void move (const SeqParams& p, int n, int by, bool fed)
    {
        if (p.order == 2) { prevPos = pos; pos = std::min (n - 1, (int) (rnd (23) * (float) n)); return; }
        if (fed && n > 2) // feedback can cancel the skip or bounce between two steps: keep walking
        {
            if (mod (by, n) == 0) by = dir;
            if (mod (pos + by, n) == prevPos) by += by < 0 ? -1 : 1;
            if (mod (by, n) == 0) by = dir;
        }
        if (by != 0) dir = by < 0 ? -1 : 1;
        prevPos = pos;
        if (p.order == 1 && n > 1)
        {
            int q = pos + by * pp; const int span = 2 * (n - 1); q = mod (q, span); // reflect at both ends
            const bool back = q >= n - 1; const int np = q > n - 1 ? span - q : q;
            if (pos + by * pp >= n - 1 || pos + by * pp <= 0) pp = back && by > 0 ? -1 : (np == 0 ? 1 : (pos + by * pp >= n - 1 ? -1 : 1)) * (by < 0 ? -1 : 1);
            pos = np;
        }
        else pos = mod (pos + by, n);
    }
    double t = 0, start = 0; int pos = 0, prevPos = -1, dir = 1, pp = 1, loop = 0; int64_t count = 0; float uPrev = 0; uint32_t seedNow = 1;
};
}
