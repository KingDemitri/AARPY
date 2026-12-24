// Arps the incoming audio. Every hit re-reads recent input at its own speed, so there is no pitch shifter and no latency.
#pragma once
#include "Seq.h"
#include <cstring>
#include <vector>
namespace aarpy {
enum class Source { Live, Grab, Hits };
struct Params
{
    SeqParams seq; Source source = Source::Live;
    float loSemi = 0, hiSemi = 12, tune = 0, rollSemi = 0;
    int scale = 0xFFF;                       // semitone offsets allowed, bit 0 = the note as played
    float gate = .8f, attackMs = 2, releaseMs = 25, width = 0, mix = 1, outDb = 0;
    float cutoff = 20000, reso = .15f, filtFollow = 0, smoothMs = 15, jitter = 0, drive = 0;
    double delayBeats = .75; float delayFb = .35f, delayMix = 0;
    bool retrig = false, bypass = false, trig = false;
};
class Engine
{
public:
    void prepare (double rate)
    {
        sr = rate; size = 1; while (size < (int) (rate * 12)) size <<= 1;
        dsize = 1; while (dsize < (int) (rate * 4) + 8) dsize <<= 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.f);
        for (auto& b : dl) b.assign ((size_t) dsize, 0.f);
        reset();
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
        for (auto& b : dl) std::fill (b.begin(), b.end(), 0.f);
        for (auto& v : vo) v = {};
        w = lastOn = 0; lastLoud = -(1 << 30); env = 0; hold = nOn = nPend = 0; fast = slow = hp = px = level = 0; have = false; wetNow = -1; gainNow = -1; dt = -1; lastRate = 1; lastEnd = -1; jit = 0; mo = .5f; fl = 0;
        for (auto& a : ic) a[0] = a[1] = 0;
    }
    void process (float* L, float* R, int n, double beat, double bps, const Params& p)
    {
        if (! have || std::abs (beat - expect) > .02) { seq.locate (p.seq, beat); nPend = 0; have = true; lastEnd = -1; }
        if (p.trig && ! trigWas) { seq.reset (beat); nPend = 0; }
        trigWas = p.trig;
        const float wetT = p.bypass ? 0.f : p.mix, gT = std::pow (10.f, p.outDb * .05f), step = (float) (1 / (.02 * sr));
        if (wetNow < 0) wetNow = wetT;
        if (gainNow < 0) gainNow = gT;
        const float dtT = (float) std::clamp (p.delayBeats / std::max (1e-9, bps), 32., .98 * (double) dsize);
        if (dt < 0) dt = dtT;
        cSm = cf (std::max (.3f, p.smoothMs)); const float cG = cf (8), cD = cf (90), driveG = 1 + p.drive * p.drive * 24, driveC = std::pow (driveG, -.55f);
        for (int i = 0; i < n; ++i)
        {
            const double b = beat + i * bps; float l = L[i], r = R[i];
            if (! std::isfinite (l)) l = 0;
            if (! std::isfinite (r)) r = 0;
            const auto k = (size_t) (w & (size - 1)); buf[0][k] = l; buf[1][k] = r;
            const bool attack = detect (.5f * (l + r), b); ++w;
            while (seq.nextBeat() <= b + 1e-9) { nPend = std::min (nPend, kPend - kMaxHits); nPend += seq.next (p.seq, pend + nPend, level); }
            for (int q = 0; q < nPend;) if (pend[q].beat <= b + 1e-9) { begin (pend[q], p, b, bps); pend[q] = pend[--nPend]; } else ++q;
            if (attack && p.retrig && lastEnd > b + .01) { Hit h = lastHit; h.beat = b; h.len = lastEnd - b; begin (h, p, b, bps); }
            float o[2] = { 0, 0 };
            for (auto& v : vo) if (v.on) run (v, o);
            if (p.drive > 0) for (float& x : o) x += (std::tanh (x * driveG) * driveC - x) * std::min (1.f, p.drive * 8);
            filter (o, p);
            if (p.delayMix > 0 || dRing > 0)
            {
                dt += (dtT - dt) * cD; const double rp = (double) w - (double) dt; const auto j = (int64_t) std::floor (rp); const float f = (float) (rp - (double) j);
                float e[2]; for (int c = 0; c < 2; ++c) { const auto& D = dl[c]; const float a = D[(size_t) (j & (dsize - 1))]; e[c] = a + f * (D[(size_t) ((j + 1) & (dsize - 1))] - a); }
                const auto wk = (size_t) (w & (dsize - 1)); // ping-pong
                dl[0][wk] = o[0] * .5f + o[1] * .5f + e[1] * p.delayFb; dl[1][wk] = e[0] * (p.delayFb > .01f ? 1.f : 0.f);
                o[0] += e[0] * p.delayMix; o[1] += e[1] * p.delayMix; dRing = p.delayMix > 0 ? dsize : dRing - 1;
                if (dRing == 0) for (auto& x : dl) std::fill (x.begin(), x.end(), 0.f);
            }
            wetNow += std::clamp (wetT - wetNow, -step, step); gainNow += (gT - gainNow) * cG;
            L[i] = l + (o[0] * gainNow - l) * wetNow; R[i] = r + (o[1] * gainNow - r) * wetNow;
        }
        expect = beat + n * bps;
    }
    int lastIndex() const { return shown; }
    int hits() const { return nHits; }
    int loop (const Params& p) const { return seq.loopIndex (p.seq); }
    float inputLevel() const { return level; }
private:
    static constexpr int kPend = 64, kVoices = 14, kOns = 64;
    struct Voice { bool on = false, rev = false, loops = true; double pos = 0, rate = 1, rateT = 1, old = 0; float rk = 1; int xf = 0, xfLen = 1; float env = 0, a = 1, r = 1, gl = 1, gr = 1; int64_t left = 0, floor = 0; };
    struct Onset { int64_t at; double beat; };

    float rd (int c, double p) const
    {
        const auto i = (int64_t) std::floor (p); const float f = (float) (p - (double) i); const auto& B = buf[c];
        const float a = B[(size_t) ((i - 1) & (size - 1))], b0 = B[(size_t) (i & (size - 1))], c0 = B[(size_t) ((i + 1) & (size - 1))], d = B[(size_t) ((i + 2) & (size - 1))];
        const float c1 = .5f * (c0 - a), c2 = a - 2.5f * b0 + 2 * c0 - .5f * d, c3 = .5f * (d - a) + 1.5f * (b0 - c0);
        return ((c3 * f + c2) * f + c1) * f + b0;
    }
    bool detect (float x, double b)
    {
        hp = .97f * (hp + x - px); px = x; const float e = std::abs (hp) + .25f * std::abs (x);
        fast += (e - fast) * (e > fast ? cf (.4f) : cf (12)); slow += (e - slow) * cf (70);
        const float ax = std::abs (x); env += (ax - env) * (ax > env ? cf (2) : cf (180));
        level = std::clamp (1.f + std::log10 (std::max (env, 1e-4f)) * .5f, 0.f, 1.f); // -40..0 dB
        if (ax > .0025f) lastLoud = w; // -52 dB
        if (hold > 0) { --hold; return false; }
        if (fast < .012f || fast < slow * 2.1f) return false;
        const int64_t at = std::max<int64_t> (0, w - (int64_t) (.0025 * sr));
        if (nOn == kOns) { std::memmove (ons, ons + 1, sizeof (Onset) * (kOns - 1)); --nOn; }
        ons[nOn++] = { at, b }; lastOn = at; hold = (int) (.055 * sr);
        return true;
    }
    float cf (float ms) const { return 1.f - std::exp (-1000.f / (ms * (float) sr)); }
    static float snap (float s, int scale)
    {
        int best = 0; float bd = 99; const int r = (int) std::lround (s);
        for (int k = r - 6; k <= r + 6; ++k) if (scale >> (((k % 12) + 12) % 12) & 1) { const float d = std::abs ((float) k - s); if (d < bd - 1e-4f) { bd = d; best = k; } }
        return bd < 99 ? (float) best : s;
    }
    void begin (const Hit& h, const Params& p, double b, double bps)
    {
        // Grab and Hits play from memory: stop when the input does (Hits waits for the next drum)
        if (p.source != Source::Live && (double) (w - lastLoud) > (p.source == Source::Grab ? .08 * sr : std::min (1.25 / bps, 2 * sr))) { lastEnd = -1; return; }
        shown = h.idx; ++nHits; lastHit = h; lastEnd = h.beat + h.len;
        const double len = std::max (.006 * sr, h.len / bps * (double) p.gate);
        for (auto& v : vo) if (v.on && v.left > 0) v.left = 0; // the previous hit goes to its release
        Voice* v = &vo[0]; for (auto& c : vo) { if (! c.on) { v = &c; break; } if (c.env < v->env) v = &c; }
        *v = {}; v->on = true; v->rev = h.reverse;
        const bool drums = p.source == Source::Hits;
        const float semi = std::clamp ((drums ? 0.f : snap (p.loSemi + (p.hiSemi - p.loSemi) * h.u, p.scale)) + p.tune + h.semi + p.rollSemi * (float) h.rep, -48.f, 48.f);
        v->rateT = std::exp2 ((double) semi / 12); v->rate = h.glide ? lastRate : v->rateT; v->rk = h.glide ? cf ((float) (len / sr * 1000 * .22)) : 1.f; lastRate = v->rateT;
        v->left = (int64_t) len; v->a = cf (std::max (.05f, p.attackMs) * .4f); v->r = 1.f - cf (std::max (1.f, p.releaseMs) * .35f);
        const float pan = std::clamp (h.pan + p.width * (h.idx & 1 ? 1.f : -1.f) * .8f, -1.f, 1.f);
        v->gl = h.vel * std::min (1.f, 1 - pan); v->gr = h.vel * std::min (1.f, 1 + pan);
        moT = h.u; flT = h.filt; jseed = jseed * 1664525u + 1013904223u; jit = ((float) (jseed >> 8) / 8388608.f - 1) * p.jitter;
        const double now = (double) w - 4, top = std::max (v->rate, v->rateT);
        if (drums) // the value picks which recorded hit plays
        {
            int c[kOns], nc = 0; constexpr double span = 4;
            for (int i = nOn - 1; i >= 0 && b - ons[i].beat <= span && ons[i].beat <= b + .01; --i) if (w - ons[i].at < size - (int64_t) (3 * sr)) c[nc++] = i;
            if (nc == 0) { v->on = false; return; }
            auto phase = [&] (int i) { const double x = ons[i].beat + 1e-2; return x - std::floor (x / span) * span; };
            std::sort (c, c + nc, [&] (int x, int y) { const double a = phase (x), d = phase (y); return a < d || (! (d < a) && x < y); });
            const int pick = c[std::clamp ((int) (h.u * (float) nc), 0, nc - 1)];
            v->pos = (double) ons[pick].at; v->loops = false;
            const double nextAt = pick + 1 < nOn ? (double) ons[pick + 1].at : std::max (now, v->pos + .02 * sr);
            v->left = (int64_t) std::min (len, std::max (.02 * sr, (nextAt - v->pos) / top - .004 * sr));
            v->floor = ons[pick].at;
            if (v->rev) v->pos = std::min (now, v->pos + (double) v->left * top);
        }
        else
        {
            v->floor = w - lastOn < size / 2 ? lastOn : w - size / 2;
            const double fl0 = (double) v->floor;
            if (v->rev) v->pos = std::min (now, std::max (fl0, now - len * top) + len * top);
            else if (p.source == Source::Grab) v->pos = fl0;
            else v->pos = std::max (fl0, now - (std::max (0., (len + p.releaseMs * .001 * sr) * (top - 1)) + 8));
            v->pos = std::min (v->pos, now - 2);
        }
        v->pos = std::max (v->pos, 2.);
    }
    // Ran into "now": hop back to the best matching spot and crossfade.
    void hop (Voice& v)
    {
        const int L = (int) (.012 * sr); const double avail = v.pos - (double) v.floor;
        int lo = (int) (.012 * sr), hi = (int) std::min (avail - L, .11 * sr);
        if (hi <= lo) { if (avail > .006 * sr) { lo = (int) (avail * .5); hi = lo + 1; } else { v.rate = v.rateT = std::min (v.rate, 1.); return; } }
        const int coarse = std::max (4, (int) (sr / 8000)), st = std::max (4, (int) (sr / 6000));
        const auto e = (int64_t) v.pos; auto g = [&] (int64_t j) { const auto q = (size_t) (j & (size - 1)); return buf[0][q] + buf[1][q]; };
        auto score = [&] (int d, int s) { float xy = 0, yy = 1e-9f; for (int k = 0; k < 2 * L; k += s) { const float a = g (e - k), c = g (e - k - d); xy += a * c; yy += c * c; } return xy / std::sqrt (yy); };
        float best = -1e9f; int bd = lo;
        for (int d = lo; d < hi; d += coarse) { const float s = score (d, st); if (s > best) { best = s; bd = d; } }
        best = -1e9f; const int c0 = bd;
        for (int d = std::max (lo, c0 - coarse); d <= std::min (hi, c0 + coarse); ++d) { const float s = score (d, st / 2); if (s > best) { best = s; bd = d; } }
        v.old = v.pos; v.xfLen = v.xf = std::max (8, (int) (L * .6 / std::max (1., v.rate))); v.pos -= bd;
    }
    void run (Voice& v, float* o)
    {
        const double lim = (double) w - 4;
        if (! v.rev && v.xf == 0 && v.pos + 3 + .012 * sr * std::max (0., v.rate - 1) >= lim + 3)
        {
            if (! v.loops) v.left = 0;
            else if (v.rate > 1.0001) hop (v);
        }
        const double q = std::max (2., std::min (v.pos, lim)); float x = rd (0, q), y = rd (1, q);
        if (v.xf > 0)
        {
            const float t = (float) v.xf / (float) v.xfLen; const double qo = std::max (2., std::min (v.old, lim));
            x += (rd (0, qo) - x) * t; y += (rd (1, qo) - y) * t; v.old += v.rate; --v.xf;
        }
        if (v.left > 0) { v.env = std::min (1.f, v.env + (1.02f - v.env) * v.a); --v.left; }
        else { v.env *= v.r; if (v.env < 1e-4f) v.on = false; }
        o[0] += x * v.env * v.gl; o[1] += y * v.env * v.gr;
        v.rate += (v.rateT - v.rate) * (double) v.rk;
        v.pos += v.rev ? -v.rate : v.rate;
        if (v.rev && v.pos < (double) std::max<int64_t> (2, v.floor)) { v.left = 0; v.pos = (double) std::max<int64_t> (2, v.floor); }
    }
    void filter (float* o, const Params& p)
    {
        mo += (moT - mo) * cSm; fl += (flT + jit - fl) * cSm;
        const float fc = p.cutoff * std::exp2 (p.filtFollow * (mo - .5f) * 2 + fl * 4);
        if (fc > 18500 && open > 200) { ic[0][0] = ic[0][1] = o[0]; ic[1][0] = ic[1][1] = o[1]; ic[0][0] = ic[1][0] = 0; return; }
        open = fc > 18500 ? open + 1 : 0;
        const float g = std::tan (3.14159265f * std::clamp (fc, 25.f, std::min (19000.f, (float) sr * .45f)) / (float) sr), k = 1.9f - 1.75f * p.reso, a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        for (int c = 0; c < 2; ++c)
        {
            const float v3 = o[c] - ic[c][1], v1 = a1 * ic[c][0] + a2 * v3, v2 = ic[c][1] + a2 * ic[c][0] + a3 * v3;
            ic[c][0] = 2 * v1 - ic[c][0]; ic[c][1] = 2 * v2 - ic[c][1]; o[c] = v2;
        }
    }
    double sr = 48000, expect = 0, lastRate = 1, lastEnd = -1; int size = 0, dsize = 0, dRing = 0; std::vector<float> buf[2], dl[2];
    int64_t w = 0, lastOn = 0, lastLoud = -(1 << 30); int hold = 0, nOn = 0, nPend = 0, shown = 0, nHits = 0, open = 1000;
    float fast = 0, slow = 0, hp = 0, px = 0, env = 0, level = 0, mo = .5f, moT = .5f, fl = 0, flT = 0, jit = 0, cSm = 1, wetNow = -1, gainNow = -1, dt = -1, ic[2][2] {}; uint32_t jseed = 9;
    bool have = false, trigWas = false; Onset ons[kOns] {}; Voice vo[kVoices]; Hit pend[kPend], lastHit; Seq seq;
};
}
