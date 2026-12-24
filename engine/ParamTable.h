// One table for every parameter: range, display, engine mapping and help text. Order is fixed: append only.
#pragma once
#include "Engine.h"
#include <functional>
#include <string>
namespace aarpy {
struct ParamDef
{
    std::string id, name; float min, max, def, skewCentre; std::vector<std::string> choices; std::string unit; int decimals;
    std::function<void (Params&, float)> apply; std::string help; int lane = -1, step = -1; bool whole = false;
    bool isChoice() const { return ! choices.empty(); }
};
struct Rate { const char* name; double beats, grid; };
inline const std::vector<Rate>& rates()
{
    static const std::vector<Rate> r = { { "1/64", .0625, .0625 }, { "1/32T", 1. / 12, 1. / 24 }, { "1/32", .125, .125 }, { "1/16T", 1. / 6, 1. / 12 }, { "3/64", .1875, .0625 }, { "1/16", .25, .125 },
        { "1/8T", 1. / 3, 1. / 12 }, { "3/32", .375, .125 }, { "1/8", .5, .125 }, { "1/4T", 2. / 3, 1. / 12 }, { "3/16", .75, .125 }, { "1/4", 1, .125 }, { "3/8", 1.5, .125 }, { "1/2", 2, .125 }, { "1 bar", 4, .125 } };
    return r;
}
struct Scale { const char* name; int bits; };
inline int bitsOf (std::initializer_list<int> n) { int b = 0; for (int x : n) b |= 1 << x; return b; }
inline const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s = { { "Free", 0 }, { "Chromatic", 0xFFF }, { "Octaves", 1 }, { "Octaves + Fifths", bitsOf ({ 0, 7 }) }, { "Minor Penta", bitsOf ({ 0, 3, 5, 7, 10 }) }, { "Major Penta", bitsOf ({ 0, 2, 4, 7, 9 }) },
        { "Minor", bitsOf ({ 0, 2, 3, 5, 7, 8, 10 }) }, { "Major", bitsOf ({ 0, 2, 4, 5, 7, 9, 11 }) }, { "Dorian", bitsOf ({ 0, 2, 3, 5, 7, 9, 10 }) }, { "Phrygian", bitsOf ({ 0, 1, 3, 5, 7, 8, 10 }) },
        { "Harmonic Minor", bitsOf ({ 0, 2, 3, 5, 7, 8, 11 }) }, { "Minor Chord", bitsOf ({ 0, 3, 7 }) }, { "Major Chord", bitsOf ({ 0, 4, 7 }) } };
    return s;
}
struct Lane { const char* id; const char* name; float min, max, def; const char* help; };
enum LaneId { LVal, LRange, LVel, LChance, LRatchet, LGlide, LReverse, LFilt, LPan, kLanes };
inline const std::vector<Lane>& lanes()
{
    static const std::vector<Lane> l = {
        { "val", "Value", 0, 100, 50, "Value: how high each step sits between Low and High. In Hits mode it picks which hit plays. The feedback knobs also read this lane, so changing a bar changes the timing and the route too." },
        { "rng", "Range", 0, 100, 0, "Range: how far above its value a step may randomly land. The ghost bar shows the room it has." },
        { "vel", "Level", 0, 100, 100, "Level: how loud each step plays. At 0 the step is a rest." },
        { "chn", "Chance", 0, 100, 100, "Chance: how often the step plays. The same spot in your song always makes the same choice, so your export matches what you heard." },
        { "rat", "Ratchet", 1, 8, 1, "Ratchet: splits the step into this many quick repeats." },
        { "gld", "Glide", 0, 1, 0, "Glide: the step slides in from the pitch before it." },
        { "rev", "Reverse", 0, 1, 0, "Reverse: the step plays its audio backwards." },
        { "flt", "Filter", -100, 100, 0, "Filter: moves the filter up or down for this step, by up to 4 octaves." },
        { "pan", "Pan", -100, 100, 0, "Pan: places this step to the left or right." } };
    return l;
}
inline void applyLane (Params& p, int lane, int i, float v)
{
    auto& s = p.seq.step[i];
    switch (lane) { case LVal: s.value = v * .01f; break; case LRange: s.range = v * .01f; break; case LVel: s.vel = v * .01f; break; case LChance: s.chance = v >= 99.5f ? 2.f : v * .01f; break;
        case LRatchet: s.ratchet = (int) std::lround (v); break; case LGlide: s.glide = v > .5f; break; case LReverse: s.reverse = v > .5f; break; case LFilt: s.filt = v * .01f; break; case LPan: s.pan = v * .01f; break; default: break; }
}
inline const float* defaultValues() { static const float v[16] = { 0, 50, 25, 75, 50, 100, 60, 35, 0, 50, 75, 25, 100, 60, 85, 40 }; return v; }
inline const std::vector<ParamDef>& paramTable()
{
    static const std::vector<ParamDef> table = [] {
        std::vector<ParamDef> t; using P = Params;
        auto knob = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit, int dec, std::function<void (P&, float)> f, const char* help, float skew = 0) { t.push_back ({ id, name, lo, hi, def, skew, {}, unit, dec, std::move (f), help, -1, -1, false }); };
        auto whole = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit, std::function<void (P&, float)> f, const char* help) { t.push_back ({ id, name, lo, hi, def, 0, {}, unit, 0, std::move (f), help, -1, -1, true }); };
        auto pick = [&] (const char* id, const char* name, std::vector<std::string> c, int def, std::function<void (P&, float)> f, const char* help) { t.push_back ({ id, name, 0, (float) c.size() - 1, (float) def, 0, std::move (c), "", 0, std::move (f), help, -1, -1, true }); };
        std::vector<std::string> rn, sn; for (auto& r : rates()) rn.push_back (r.name); for (auto& s : scales()) sn.push_back (s.name);
        const std::vector<std::string> offOn = { "Off", "On" };

        pick ("rate", "Rate", rn, 5, [] (P& p, float v) { const auto& r = rates()[(size_t) std::clamp ((int) std::lround (v), 0, (int) rates().size() - 1)]; p.seq.base = r.beats; p.seq.grid = r.grid; }, "Rate: how long one step lasts, in time with your song.");
        knob ("swing", "Swing", -100, 100, 0, "%", 0, [] (P& p, float v) { p.seq.swing = v * .01f; }, "Swing: right makes every other step late, left makes it early (shuffle). It has no effect while Rate Feedback is on, because that sets the timing.");
        pick ("order", "Order", { "Skip", "Ping-pong", "Random" }, 0, [] (P& p, float v) { p.seq.order = (int) std::lround (v); }, "Order: Skip jumps by the Skip amount and wraps round, Ping-pong turns back at both ends, Random jumps anywhere.");
        whole ("skip", "Skip", -16, 16, 1, "", [] (P& p, float v) { p.seq.skip = (int) std::lround (v); }, "Skip: how many steps it moves each time. 1 plays in order, 3 leaps about, minus numbers run backwards, 0 stays on one step.");
        whole ("first", "First Step", 1, 32, 1, "", [] (P& p, float v) { p.seq.first = (int) std::lround (v) - 1; }, "First Step: where the pattern starts.");
        whole ("last", "Last Step", 1, 32, 16, "", [] (P& p, float v) { p.seq.last = (int) std::lround (v) - 1; }, "Last Step: where the pattern ends. Go past 16 for longer patterns.");
        pick ("reset", "Restart", { "Never", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 3, [] (P& p, float v) { static const double b[] = { 0, 4, 8, 16, 32, 64 }; p.seq.resetBeats = b[std::clamp ((int) std::lround (v), 0, 5)]; }, "Restart: brings the pattern back to its first step this often, so wild feedback still lands on the bar. Bars count as four beats.");
        pick ("trig", "Restart Now", offOn, 0, [] (P& p, float v) { p.trig = v > .5f; }, "Restart Now: sends the pattern back to its first step the moment this turns on. Made for automation or a pad.");

        knob ("rateFb", "Rate Feedback", -100, 100, 0, "%", 1, [] (P& p, float v) { p.seq.rateFb = v * .01f; }, "Rate Feedback: each step's value bends how long it lasts. Right makes high steps faster, left makes them slower.");
        knob ("rateBal", "Balance", 0, 100, 50, "%", 0, [] (P& p, float v) { p.seq.rateBalance = v * .01f; }, "Balance: the value that keeps the normal speed. At 50% steps above it bend one way and steps below it the other, so the timing swings to both sides. At 0% everything bends one way.");
        knob ("slowest", "Slowest", 1, 16, 4, "x", 1, [] (P& p, float v) { p.seq.slowOct = std::log2 (std::max (1.f, v)); }, "Slowest: the most Rate Feedback may stretch a step. 2x means never longer than twice the Rate; 1x means it can't slow down at all.", 4);
        knob ("fastest", "Fastest", 1, 16, 4, "x", 1, [] (P& p, float v) { p.seq.fastOct = std::log2 (std::max (1.f, v)); }, "Fastest: the most Rate Feedback may squeeze a step. 2x means never shorter than half the Rate; 1x means it can't speed up at all.", 4);
        pick ("grid", "Stay on Grid", offOn, 1, [] (P& p, float v) { p.seq.quant = v > .5f; }, "Stay on Grid: snaps Rate Feedback to 1/32 notes (or triplets), so it stays in time. Off lets it drift freely.");
        knob ("skipFb", "Skip Feedback", -100, 100, 0, "%", 1, [] (P& p, float v) { p.seq.skipFb = v * .01f; }, "Skip Feedback: each step's value changes how far the next jump goes, so the pattern finds its own route through the steps.");
        knob ("stepFb", "Ricochet", -100, 100, 0, "%", 1, [] (P& p, float v) { p.seq.stepFb = v * .01f; }, "Ricochet: the pattern bounces off its own values. Steps land somewhere new and throw off quick extra hits, like a dropped ball.");
        whole ("bounces", "Bounces", 0, 8, 3, "", [] (P& p, float v) { p.seq.bounces = (int) std::lround (v); }, "Bounces: the most extra hits one Ricochet can throw off. 0 keeps the jumping around without the bursts.");
        pick ("follow", "Sound Steers", { "Off", "Rate", "Skip", "Ricochet" }, 0, [] (P& p, float v) { p.seq.follow = (Follow) (int) std::lround (v); }, "Sound Steers: lets the loudness of the incoming audio push one of the three feedbacks. Louder input means more of it.");
        knob ("followAmt", "Steer Amount", -100, 100, 50, "%", 0, [] (P& p, float v) { p.seq.followAmt = v * .01f; }, "Steer Amount: how hard the incoming loudness pushes the feedback chosen in Sound Steers.");

        knob ("mutate", "Mutate", 0, 100, 0, "%", 0, [] (P& p, float v) { p.seq.mutate = v * .01f; }, "Mutate: how much of the pattern gets swapped for new values, and how far they move. Your own bars stay as you drew them; turn it to 0 to get them back.");
        whole ("variation", "Variation", 0, 999, 0, "", [] (P& p, float v) { p.seq.variation = (int) std::lround (v); }, "Variation: which mutation you hear. Each number is a different version of your pattern, and the same number always gives the same one.");
        pick ("evolve", "Evolve", offOn, 0, [] (P& p, float v) { p.seq.evolve = v > .5f; }, "Evolve: moves to a new variation at every restart. When you hear one you like, press Keep.");
        knob ("climb", "Climb", -12, 12, 0, "st", 0, [] (P& p, float v) { p.seq.climb = std::round (v); }, "Climb: raises (or lowers) the whole pattern by this many semitones at each restart, then drops back after Climb Loops.");
        whole ("climbLen", "Climb Loops", 1, 8, 4, "", [] (P& p, float v) { p.seq.climbLoops = (int) std::lround (v); }, "Climb Loops: how many restarts the climb lasts before it starts again from the bottom.");
        whole ("velLen", "Level Lane Length", 0, 32, 0, "", [] (P& p, float v) { p.seq.velLen = (int) std::lround (v); }, "Level Lane Length: gives the Level lane its own loop length so accents drift against the notes. 0 keeps it with the steps.");
        whole ("fltLen", "Filter Lane Length", 0, 32, 0, "", [] (P& p, float v) { p.seq.filtLen = (int) std::lround (v); }, "Filter Lane Length: gives the Filter lane its own loop length. 0 keeps it with the steps.");
        whole ("panLen", "Pan Lane Length", 0, 32, 0, "", [] (P& p, float v) { p.seq.panLen = (int) std::lround (v); }, "Pan Lane Length: gives the Pan lane its own loop length. 0 keeps it with the steps.");

        pick ("source", "Source", { "Live", "Grab", "Hits" }, 0, [] (P& p, float v) { p.source = (Source) (int) std::lround (v); }, "Source: Live arps the sound as it plays (pads, held notes). Grab restarts from the last note's attack on every step (plucks, basses). Hits is for drums: it finds each hit in the last bar, and the step values choose which one plays.");
        whole ("low", "Low", -24, 24, 0, "st", [] (P& p, float v) { p.loSemi = v; }, "Low: the pitch a step plays when its bar is at the bottom, in semitones from your note. Not used in Hits mode.");
        whole ("high", "High", -24, 24, 12, "st", [] (P& p, float v) { p.hiSemi = v; }, "High: the pitch a step plays when its bar is at the top, in semitones from your note. Not used in Hits mode.");
        pick ("scale", "Scale", sn, 6, [] (P& p, float v) { p.scale = scales()[(size_t) std::clamp ((int) std::lround (v), 0, (int) scales().size() - 1)].bits; }, "Scale: which pitches the steps may land on, counted from the note you feed in. Octaves and Fifths are the safest on moving melodies and full chords.");
        knob ("tune", "Tune", -24, 24, 0, "st", 2, [] (P& p, float v) { p.tune = v; }, "Tune: shifts everything up or down, drums included.");
        knob ("roll", "Roll Pitch", -12, 12, 0, "st", 1, [] (P& p, float v) { p.rollSemi = v; }, "Roll Pitch: each repeat inside a ratchet or bounce moves by this much, for rising or falling rolls.");
        knob ("gate", "Gate", 5, 150, 80, "%", 0, [] (P& p, float v) { p.gate = v * .01f; }, "Gate: how much of its step each hit fills. Low is tight and plucky; over 100% overlaps the next step.");
        knob ("attack", "Attack", .1f, 200, 2, "ms", 1, [] (P& p, float v) { p.attackMs = v; }, "Attack: how quickly each hit fades in. Keep it short on drums.", 10);
        knob ("release", "Release", 1, 1500, 30, "ms", 0, [] (P& p, float v) { p.releaseMs = v; }, "Release: how long each hit fades after its gate closes.", 80);
        pick ("retrig", "Follow Attacks", offOn, 0, [] (P& p, float v) { p.retrig = v > .5f; }, "Follow Attacks: a new note or hit in the input restarts the current step at once, even in the middle of it. Good for trills on basses.");
        knob ("width", "Width", 0, 100, 0, "%", 0, [] (P& p, float v) { p.width = v * .01f; }, "Width: throws odd and even steps to opposite sides.");

        knob ("cutoff", "Cutoff", 30, 20000, 20000, "Hz", 0, [] (P& p, float v) { p.cutoff = v; }, "Cutoff: low-pass filter on the arped sound. The Filter lane and Value to Filter move it from here.", 900);
        knob ("reso", "Resonance", 0, 100, 15, "%", 0, [] (P& p, float v) { p.reso = v * .01f; }, "Resonance: the whistle at the cutoff.");
        knob ("filtFol", "Value to Filter", -400, 400, 0, "%", 0, [] (P& p, float v) { p.filtFollow = v * .01f; }, "Value to Filter: lets the step values move the filter as well. Minus turns it upside down. 100% is one octave each way.");
        knob ("smooth", "Smooth", 1, 500, 15, "ms", 0, [] (P& p, float v) { p.smoothMs = v; }, "Smooth: rounds off the filter's jumps between steps.", 40);
        knob ("jitter", "Jitter", 0, 100, 0, "%", 0, [] (P& p, float v) { p.jitter = v * .003f; }, "Jitter: adds a little random movement to the filter on every hit.");
        knob ("drive", "Drive", 0, 100, 0, "%", 0, [] (P& p, float v) { p.drive = v * .01f; }, "Drive: warm distortion before the filter.");
        pick ("dlyTime", "Echo Time", { "1/32", "1/16", "1/8T", "1/8", "3/16", "1/4", "3/8", "1/2" }, 4, [] (P& p, float v) { static const double b[] = { .125, .25, 1. / 3, .5, .75, 1, 1.5, 2 }; p.delayBeats = b[std::clamp ((int) std::lround (v), 0, 7)]; }, "Echo Time: the gap between echoes, in time with your song.");
        knob ("dlyFb", "Echo Repeats", 0, 90, 35, "%", 0, [] (P& p, float v) { p.delayFb = v * .01f; }, "Echo Repeats: how many times the echo comes back, bouncing left and right.");
        knob ("dlyMix", "Echo", 0, 100, 0, "%", 0, [] (P& p, float v) { p.delayMix = v * .01f; }, "Echo: how loud the echoes are.");
        knob ("mix", "Mix", 0, 100, 100, "%", 0, [] (P& p, float v) { p.mix = v * .01f; }, "Mix: blends the arp with your untouched sound.");
        knob ("out", "Output", -24, 24, 0, "dB", 1, [] (P& p, float v) { p.outDb = v; }, "Output: volume of the arped sound.");

        for (int l = 0; l < kLanes; ++l)
            for (int i = 0; i < kMaxSteps; ++i)
            {
                const auto& L = lanes()[(size_t) l]; const std::string num = (i < 9 ? "0" : "") + std::to_string (i + 1);
                ParamDef d { L.id + num, "Step " + std::to_string (i + 1) + " " + L.name, L.min, L.max, l == LVal ? defaultValues()[i & 15] : L.def, 0, {}, l < LRatchet || l > LReverse ? "%" : "", 0, [l, i] (P& p, float v) { applyLane (p, l, i, v); }, L.help, l, i, l >= LRatchet && l <= LReverse };
                if (l == LGlide || l == LReverse) d.choices = offOn;
                t.push_back (std::move (d));
            }
        return t;
    }();
    return table;
}
}
