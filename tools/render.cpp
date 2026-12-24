#include "../engine/Presets.h"
#include <cstdio>
#include <string>
using namespace aarpy; using V = std::vector<float>;
static const double SR = 48000, BPM = 132, BPS = BPM / 60 / SR; static uint32_t r = 5;
static float rn() { r = r * 1664525u + 1013904223u; return (float) (r >> 8) / 8388608.f - 1; }
struct St { V l, r; };
static size_t N (double beats) { return (size_t) (beats / BPS); }
static St bass (double beats) { St s { V (N (beats)), V (N (beats)) }; double a = 0, b = 0; float lp = 0, l2 = 0; for (size_t i = 0; i < s.l.size(); ++i) { const double f = 55; a = std::fmod (a + f / SR, 1); b = std::fmod (b + f * 1.006 / SR, 1); const float x = (float) (a + b - 1); lp += (x - lp) * .16f; l2 += (lp - l2) * .16f; s.l[i] = s.r[i] = std::tanh (l2 * 1.6f) * .45f * std::min (1.f, (float) i / 200.f); } return s; }
static St pad (double beats) { St s { V (N (beats)), V (N (beats)) }; const int ch[2][4] = { { 57, 60, 64, 71 }, { 53, 60, 64, 69 } }; double ph[4][4] = {}; float lp[2] = {}; for (size_t i = 0; i < s.l.size(); ++i) { const int c = ((int) ((double) i * BPS / 8)) & 1; float o[2] = {}; for (int n = 0; n < 4; ++n) for (int u = 0; u < 4; ++u) { ph[n][u] = std::fmod (ph[n][u] + 440 * std::exp2 ((ch[c][n] - 69 + (u - 1.5) * .09) / 12) / SR, 1); o[u & 1] += (float) ph[n][u] - .5f; } for (int k = 0; k < 2; ++k) lp[k] += (o[k] - lp[k]) * .13f; const float e = std::min (1.f, (float) std::fmod ((double) i * BPS, 8) * 6); s.l[i] = lp[0] * .22f * e; s.r[i] = lp[1] * .22f * e; } return s; }
static St drums (double beats) { St s { V (N (beats)), V (N (beats)) }; const char* K = "x.....x...x....."; const char* S = "....x..g.g..x..g"; const char* H = "x.x.x.x.x.x.x.xx"; for (int st = 0; st < (int) (beats * 4); ++st) { const size_t at = N (st * .25); double p = 0, q = 0; float h = 0, prev = 0, bp = 0; for (size_t i = 0; i < (size_t) (.32 * SR) && at + i < s.l.size(); ++i) { const float t = (float) ((double) i / SR), w = rn(); float x = 0; if (K[st & 15] == 'x') { p += (48 + 190 * std::exp (-t * 38)) / SR; x += std::sin (6.2832f * (float) p) * std::exp (-t * 11) * .85f; } if (S[st & 15] != '.') { const float g = S[st & 15] == 'x' ? 1.f : .28f; q += (185 + 90 * std::exp (-t * 60)) / SR; bp += (w - bp) * .55f; x += g * (std::sin (6.2832f * (float) q) * std::exp (-t * 26) * .4f + bp * std::exp (-t * 17) * .5f); } if (H[st & 15] == 'x') { h = w - prev; prev = w; x += h * std::exp (-t * (st % 16 == 14 ? 14.f : 60.f)) * .16f; } s.l[at + i] += x; s.r[at + i] += x; } } return s; }
static void go (St& s, const Params& p) { Engine e; e.prepare (SR); for (size_t i = 0; i < s.l.size(); i += 256) { const int n = (int) std::min<size_t> (256, s.l.size() - i); e.process (&s.l[i], &s.r[i], n, (double) i * BPS, BPS, p); } }
int main (int argc, char** av)
{
    const bool reel = argc > 1; St out;
    for (auto& f : factoryPresets())
    {
        for (auto& x : f.v) { bool ok = false; for (auto& d : paramTable()) ok |= d.id == x.first; if (! ok) { printf ("unknown parameter %s in %s\n", x.first.c_str(), f.name); return 1; } }
        const std::string st = f.style; const bool dr = st == "Drums"; St s = dr ? drums (20) : st == "Bass" ? bass (20) : pad (20); const St dry = s;
        go (s, makeParams (f.v)); double e = 0, ed = 0; float pk = 0; const size_t a0 = N (4);
        for (size_t i = a0; i < s.l.size(); ++i) { e += s.l[i] * s.l[i] + s.r[i] * s.r[i]; ed += dry.l[i] * dry.l[i] + dry.r[i] * dry.r[i]; pk = std::max ({ pk, std::abs (s.l[i]), std::abs (s.r[i]) }); }
        const int sec = (int) ((double) out.l.size() / SR); printf ("%d:%02d %-16s %-20s level vs dry %+.1f dB  peak %.2f\n", sec / 60, sec % 60, f.style, f.name, 10 * std::log10 (e / ed + 1e-12), pk);
        const size_t end = N (13); for (size_t i = a0; i < end; ++i) { const float g = std::min ({ 1.f, (float) (i - a0) / 300, (float) (end - i) / 6000 }) * .6f; out.l.push_back (s.l[i] * g); out.r.push_back (s.r[i] * g); }
        for (int i = 0; i < 12000; ++i) { out.l.push_back (0); out.r.push_back (0); }
    }
    if (! reel) return 0;
    const uint32_t nb = (uint32_t) out.l.size() * 4; FILE* f = fopen (av[1], "wb"); auto u4 = [&] (uint32_t x) { fwrite (&x, 4, 1, f); }; auto u2 = [&] (uint16_t x) { fwrite (&x, 2, 1, f); };
    fwrite ("RIFF", 1, 4, f); u4 (36 + nb); fwrite ("WAVEfmt ", 1, 8, f); u4 (16); u2 (1); u2 (2); u4 (48000); u4 (192000); u2 (4); u2 (16); fwrite ("data", 1, 4, f); u4 (nb);
    for (size_t i = 0; i < out.l.size(); ++i) { u2 ((uint16_t) (int16_t) (std::clamp (out.l[i], -1.f, 1.f) * 32000)); u2 ((uint16_t) (int16_t) (std::clamp (out.r[i], -1.f, 1.f) * 32000)); }
    fclose (f);
}
