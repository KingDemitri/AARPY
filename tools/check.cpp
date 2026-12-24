#include "../engine/Engine.h"
#include <cstdio>
#include <string>
using namespace aarpy;
static int bad = 0;
#define CHECK(c,msg) do { const bool ok_=(c); printf("%s %s\n", ok_?"ok  ":"FAIL", msg); bad += !ok_; } while(0)
int main() {
    const int v[16] = { 63,60,58,73,86,88,78,68,78,99,106,91,76,82,77,73 };
    SeqParams p; for (int i = 0; i < 16; ++i) p.step[i].value = v[i] / 127.f;
    p.resetBeats = 0; p.skipFb = -.264f; p.quant = false;
    Seq s; s.reset (0); Hit h[kMaxHits]; printf ("skip walk: ");
    int w[40]; for (int& x : w) { s.next (p, h); x = h[0].idx + 1; printf ("%d ", x); } puts ("");
    const int heard[] = { 16,15,14,12,10,8,7,6,4,3,2,1,16 }; int at = 0; while (at < 20 && w[at] != 16) ++at;
    bool same = true; for (int i = 0; i < 13; ++i) if (i != 11 && i != 12) same &= w[at + i] == heard[i];
    CHECK (same, "skip feedback walks the steps heard in the recording");
    p.skipFb = 0; p.rateFb = -.551f; p.base = .75 / 4; s.reset (0); double t[17]; for (double& x : t) { x = s.nextBeat(); s.next (p, h); }
    const int hs[] = { 0,5,7,8,11,12,13 }; const int ms[] = { 255,342,273,296,366,296,322 }; double worst = 0;
    for (int i = 0; i < 7; ++i) { const double m = (t[hs[i] + 1] - t[hs[i]]) * 638.3; worst = std::max (worst, std::abs (m / ms[i] - 1)); printf ("  step %d: %.0f ms, recording %d ms\n", hs[i] + 1, m, ms[i]); }
    CHECK (worst < .04, "rate feedback within 4% of the recording");
    p.quant = true; p.base = .25; { SeqParams q = p; q.rateFb = 1; q.rateBalance = .5f; q.slowOct = 1; q.fastOct = 2; q.quant = false; Seq z; z.reset (0); double lo1 = 9, hi1 = 0, pb = 0; for (int i = 0; i < 64; ++i) { z.next (q, h); const double l = z.nextBeat() - pb; pb = z.nextBeat(); lo1 = std::min (lo1, l); hi1 = std::max (hi1, l); } printf ("  rate limits: %.3f to %.3f beats around .25\n", lo1, hi1); CHECK (lo1 > .0624 && hi1 < .501 && lo1 < .25 && hi1 > .25, "Slowest / Fastest limits hold and Balance swings both ways"); }
    { SeqParams q; q.order = 1; q.last = 4; Seq z; z.reset (0); std::string got; for (int i = 0; i < 10; ++i) { z.next (q, h); got += std::to_string (h[0].idx); } CHECK (got.compare ("0123432101") == 0, ("ping-pong " + got).c_str()); }
    s.reset (0); bool g = true; for (int i = 0; i < 200; ++i) { const double b = s.nextBeat() * 8; g &= std::abs (b - std::round (b)) < 1e-6; s.next (p, h); } CHECK (g, "quantized rate feedback stays on the grid");
    // same song position, same notes
    p.resetBeats = 16; p.stepFb = .8f; p.skipFb = .3f; for (auto& q : p.step) q.range = .2f;
    Seq a, b; a.locate (p, 0); b.locate (p, 21.3); while (a.nextBeat() < b.nextBeat() - 1e-9) a.next (p, h); bool eq = true; Hit h2[kMaxHits];
    for (int i = 0; i < 100; ++i) { const int x = a.next (p, h), y = b.next (p, h2); eq &= x == y; for (int k = 0; k < x && eq; ++k) eq &= h[k].idx == h2[k].idx && std::abs (h[k].beat - h2[k].beat) < 1e-9; } CHECK (eq, "starting mid-song gives the same pattern");
    { uint32_t z = 3; int few = 99; for (int k = 0; k < 4000; ++k) { SeqParams q; for (auto& s1 : q.step) { z = z * 1664525u + 1013904223u; s1.value = (float) (z >> 8) / 16777216.f; } q.skipFb = (float) (k % 201 - 100) / 100; q.skip = 1; if (k % 201 == 100) continue; q.resetBeats = 0;
        Seq c; c.reset (0); bool seen[32] = {}; int d = 0; for (int i = 0; i < 64; ++i) { c.next (q, h); if (! seen[h[0].idx]) { seen[h[0].idx] = true; ++d; } } few = std::min (few, d); }
      printf ("  fewest different steps visited: %d\n", few); CHECK (few >= 3, "skip feedback never freezes (4000 patterns)"); }
    // pitch accuracy + stress
    for (double sr : { 44100., 96000. }) for (float semi : { -12.f, 7.f, 12.f, 24.f }) {
        Engine e; e.prepare (sr); Params q; q.cutoff = 20000; q.loSemi = q.hiSemi = semi; q.seq.base = 1; q.gate = 1; std::vector<float> L ((size_t) sr * 3), R; double ph = 0; for (auto& x : L) { x = .5f * (float) std::sin (ph); ph += 6.283185307 * 220 / sr; } R = L;
        for (size_t i = 0; i + 256 <= L.size(); i += 256) e.process (&L[i], &R[i], 256, (double) i * 2 / sr, 2 / sr, q);
        double cr = 0; const auto A = (size_t) (sr * 2.05), B = (size_t) (sr * 2.4); for (size_t i = A; i < B; ++i) cr += L[i - 1] < 0 && L[i] >= 0; const double f = cr / .35, want = 220 * std::exp2 (semi / 12);
        char m[80]; snprintf (m, 80, "%.0f Hz rate, %+.0f semitones: %.0f Hz (want %.0f)", sr, semi, f, want); CHECK (std::abs (f / want - 1) < .02, m);
    }
    uint32_t r = 7; auto rn = [&] { r = r * 1664525u + 1013904223u; return (float) (r >> 8) / 16777216.f; }; float pk = 0; bool fin = true;
    for (int trial = 0; trial < 150; ++trial) { Engine e; e.prepare (48000); Params q; for (auto& s1 : q.seq.step) { s1.value = rn(); s1.range = rn(); s1.vel = rn(); s1.chance = rn(); s1.ratchet = 1 + (int) (rn() * 8); s1.reverse = rn() > .6f; }
        q.seq.rateFb = rn() * 2 - 1; q.seq.skipFb = rn() * 2 - 1; q.seq.stepFb = rn() * 2 - 1; q.seq.quant = rn() > .5f; q.seq.swing = rn() * 2 - 1; q.seq.first = (int) (rn() * 31); q.seq.last = (int) (rn() * 31); q.seq.skip = (int) (rn() * 33) - 16; q.source = (Source) (int) (rn() * 3); q.loSemi = -24; q.hiSemi = 24; q.filtFollow = rn() * 8 - 4; q.cutoff = 400; q.reso = rn(); q.drive = rn(); q.jitter = rn(); q.retrig = rn() > .5f; q.delayMix = rn(); q.delayFb = rn() * .9f; q.rollSemi = rn() * 24 - 12; q.seq.climb = rn() * 24 - 12; q.seq.mutate = rn(); q.seq.evolve = true; q.seq.order = (int) (rn() * 3); q.seq.follow = (Follow) (int) (rn() * 4); q.seq.followAmt = rn() * 2 - 1; q.seq.base = .0625 * (1 + (int) (rn() * 8)); q.seq.filtLen = (int) (rn() * 9); for (auto& s1 : q.seq.step) { s1.filt = rn() * 2 - 1; s1.pan = rn() * 2 - 1; s1.glide = rn() > .7f; }
        double at1 = 0; for (int k = 0; k < 300; ++k) { float L[173], R[173]; for (int i = 0; i < 173; ++i) L[i] = R[i] = (rn() - .5f) * ((k * 173 + i) % 9000 < 1500 ? 1.f : .05f); if (k % 90 == 89) at1 = rn() * 200; e.process (L, R, 173, at1, 2.3 / 48000, q); at1 += 173 * 2.3 / 48000; for (float x : L) { fin &= std::isfinite (x); pk = std::max (pk, std::abs (x)); } } }
    printf ("peak %.2f\n", pk); CHECK (fin && pk < 6, "150 random settings with jumps stay finite and bounded");
    printf (bad ? "%d FAILED\n" : "all passed\n", bad); return bad;
}
