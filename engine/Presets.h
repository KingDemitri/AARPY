// Factory presets: Style -> Preset. Only the listed values change; the rest use defaults.
#pragma once
#include "ParamTable.h"
#include <map>
#include <utility>
namespace aarpy {
using Values = std::vector<std::pair<std::string, float>>;
struct FactoryPreset { const char* style; const char* name; Values v; };
inline Values lane (const char* id, std::initializer_list<float> x) { Values v; int i = 0; for (float f : x) { v.push_back ({ std::string (id) + (i < 9 ? "0" : "") + std::to_string (i + 1), f }); ++i; } return v; }
inline Values join (std::initializer_list<Values> l) { Values v; for (auto& x : l) v.insert (v.end(), x.begin(), x.end()); return v; }
inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> p = [] {
        const Values hop = lane ("val", { 10, 4, 0, 31, 58, 62, 42, 21, 42, 85, 100, 69, 38, 50, 40, 31 });
        const Values up = lane ("val", { 0, 25, 60, 100, 0, 25, 60, 100, 0, 25, 60, 100, 0, 25, 60, 100 });
        const Values drum = lane ("val", { 2, 30, 45, 8, 60, 20, 75, 50, 2, 90, 35, 8, 60, 70, 25, 95 });
        std::vector<FactoryPreset> f;
        f.push_back ({ "Init", "Default", {} });
        f.push_back ({ "Bass", "Skipping Stone", join ({ hop, { { "source", 1 }, { "high", 24 }, { "skipFb", -26.4f }, { "cutoff", 1800 }, { "filtFol", 150 }, { "reso", 35 }, { "gate", 70 } } }) });
        f.push_back ({ "Bass", "Both Sides", join ({ hop, { { "source", 1 }, { "high", 12 }, { "scale", 4 }, { "rateFb", 45 }, { "slowest", 2 }, { "fastest", 4 }, { "cutoff", 1500 }, { "filtFol", 180 }, { "reso", 40 } } }) });
        f.push_back ({ "Bass", "Dropped Ball", join ({ hop, { { "source", 1 }, { "high", 12 }, { "stepFb", 80 }, { "bounces", 5 }, { "cutoff", 2200 }, { "filtFol", 120 }, { "drive", 25 } } }) });
        f.push_back ({ "Bass", "Trill Bass", join ({ up, { { "source", 1 }, { "high", 7 }, { "scale", 6 }, { "rate", 2 }, { "last", 4 }, { "retrig", 1 }, { "drive", 35 }, { "cutoff", 3000 }, { "reset", 1 }, { "out", -2.5f } } }) });
        f.push_back ({ "Bass", "Slide Machine", join ({ lane ("val", { 0, 0, 58, 0, 42, 0, 100, 58 }), lane ("gld", { 0, 0, 1, 0, 1, 0, 1, 1 }), { { "source", 0 }, { "last", 8 }, { "high", 12 }, { "scale", 4 }, { "gate", 100 }, { "cutoff", 1200 }, { "filtFol", 250 }, { "reso", 55 }, { "drive", 40 }, { "out", -2.5f } } }) });
        f.push_back ({ "Pads and Chords", "Octave Lift", join ({ up, { { "low", -12 }, { "high", 12 }, { "scale", 3 }, { "width", 60 }, { "release", 120 }, { "swing", 30 }, { "dlyMix", 25 } } }) });
        f.push_back ({ "Pads and Chords", "Ricochet Choir", join ({ hop, { { "low", -12 }, { "high", 12 }, { "scale", 3 }, { "skip", 3 }, { "skipFb", 19 }, { "stepFb", 56 }, { "width", 80 }, { "release", 150 }, { "attack", 6 }, { "rev05", 1 }, { "rev10", 1 }, { "dlyMix", 30 } } }) });
        f.push_back ({ "Pads and Chords", "Slow Tide", join ({ hop, { { "low", -12 }, { "high", 12 }, { "scale", 3 }, { "rate", 8 }, { "rateFb", 40 }, { "slowest", 3 }, { "fastest", 2 }, { "gate", 110 }, { "attack", 40 }, { "release", 500 }, { "width", 70 }, { "dlyMix", 35 }, { "dlyFb", 55 } } }) });
        f.push_back ({ "Pads and Chords", "Trance Gate", join ({ lane ("val", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }), lane ("vel", { 100, 0, 70, 100, 0, 80, 100, 0, 100, 0, 70, 100, 60, 0, 100, 70 }), lane ("flt", { 0, 0, 10, 20, 0, -10, 15 }), { { "cutoff", 5000 }, { "fltLen", 7 }, { "gate", 75 }, { "release", 40 }, { "dlyMix", 20 }, { "out", 2.5f } } }) });
        f.push_back ({ "Pads and Chords", "Off the Map", join ({ hop, { { "low", -12 }, { "high", 12 }, { "scale", 3 }, { "skip", 3 }, { "skipFb", 19 }, { "stepFb", 100 }, { "rateFb", 25 }, { "grid", 0 }, { "bounces", 6 }, { "width", 90 }, { "release", 90 }, { "dlyMix", 30 } } }) });
        f.push_back ({ "Keys and Plucks", "Classic Up", join ({ up, { { "source", 1 }, { "last", 4 }, { "scale", 6 }, { "gate", 70 } } }) });
        f.push_back ({ "Keys and Plucks", "Up and Down", join ({ lane ("val", { 0, 25, 60, 85, 100 }), { { "source", 1 }, { "last", 5 }, { "order", 1 }, { "high", 24 }, { "scale", 4 }, { "gate", 65 } } }) });
        f.push_back ({ "Keys and Plucks", "Staircase", join ({ up, { { "source", 1 }, { "last", 4 }, { "scale", 4 }, { "reset", 1 }, { "climb", 5 }, { "climbLen", 3 }, { "dlyMix", 25 } } }) });
        f.push_back ({ "Keys and Plucks", "Always Changing", join ({ hop, { { "source", 1 }, { "high", 24 }, { "scale", 4 }, { "mutate", 45 }, { "evolve", 1 }, { "reset", 2 }, { "rat08", 3 }, { "rat13", 2 }, { "dlyMix", 30 } } }) });
        f.push_back ({ "Keys and Plucks", "Drifting Lanes", join ({ up, lane ("vel", { 100, 45, 70, 55, 90 }), lane ("flt", { 0, 25, -20, 35, 10, -30, 20 }), lane ("pan", { -60, 60, 0 }), { { "source", 1 }, { "scale", 6 }, { "velLen", 5 }, { "fltLen", 7 }, { "panLen", 3 }, { "cutoff", 3000 }, { "reso", 30 }, { "out", 3.5f } } }) });
        f.push_back ({ "Drums", "Reshuffle", join ({ drum, { { "source", 2 }, { "gate", 100 }, { "attack", .3f }, { "rat08", 3 }, { "out", -4.5f } } }) });
        f.push_back ({ "Drums", "Skip Rope", join ({ drum, { { "source", 2 }, { "gate", 100 }, { "attack", .3f }, { "skipFb", 22 }, { "rat05", 2 }, { "rat12", 4 }, { "out", -6.0f } } }) });
        f.push_back ({ "Drums", "Marbles", join ({ drum, { { "source", 2 }, { "gate", 100 }, { "attack", .3f }, { "stepFb", 70 }, { "bounces", 5 }, { "roll", 2 }, { "out", -5.0f } } }) });
        f.push_back ({ "Drums", "Tumble Fill", join ({ drum, { { "source", 2 }, { "gate", 100 }, { "attack", .3f }, { "rateFb", 60 }, { "slowest", 2 }, { "fastest", 4 }, { "roll", -2 }, { "rat04", 4 }, { "rat16", 6 }, { "rev07", 1 }, { "out", -4.5f } } }) });
        f.push_back ({ "Drums", "Never the Same Bar", join ({ drum, { { "source", 2 }, { "gate", 100 }, { "attack", .3f }, { "mutate", 35 }, { "evolve", 1 }, { "reset", 1 }, { "rat15", 3 }, { "out", -4.0f } } }) });
        f.push_back ({ "Drums", "Loud Steers", join ({ drum, { { "source", 2 }, { "gate", 100 }, { "attack", .3f }, { "follow", 3 }, { "followAmt", 90 }, { "bounces", 4 }, { "out", -4.5f } } }) });
        f.push_back ({ "Movement", "Reverse Pulls", join ({ lane ("val", { 0, 0, 58, 0, 0, 100, 0, 58 }), lane ("rev", { 0, 1, 0, 0, 1, 0, 1, 0 }), { { "last", 8 }, { "rate", 8 }, { "scale", 3 }, { "gate", 100 }, { "release", 60 }, { "width", 40 } } }) });
        f.push_back ({ "Movement", "Machine Gun Dust", join ({ hop, { { "rate", 1 }, { "high", 24 }, { "scale", 1 }, { "stepFb", 65 }, { "bounces", 8 }, { "roll", 1 }, { "gate", 60 }, { "attack", .5f }, { "release", 12 }, { "width", 100 }, { "drive", 30 }, { "cutoff", 9000 }, { "filtFol", 100 } } }) });
        return f;
    }();
    return p;
}
inline Params makeParams (const Values& v)
{
    Params p; std::map<std::string, float> m; for (auto& x : v) m[x.first] = x.second;
    for (auto& d : paramTable()) { auto it = m.find (d.id); d.apply (p, it == m.end() ? d.def : it->second); }
    return p;
}
}
