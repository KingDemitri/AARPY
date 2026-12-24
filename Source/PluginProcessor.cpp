#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Settings.h"

using namespace aarpy;

static void atomicMax (std::atomic<float>& a, float v) { float c = a.load(); while (v > c && ! a.compare_exchange_weak (c, v)) {} }

juce::String aarpy::valueText (const ParamDef& d, float v)
{
    if (d.isChoice()) return d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, juce::roundToInt (v))];
    if ((d.id == "velLen" || d.id == "fltLen" || d.id == "panLen") && v < 0.5f) return "Steps";
    if (d.unit == "Hz") return v >= 19000.0f ? juce::String ("Open") : v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    juce::String s = d.decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, d.decimals);
    if (d.min < 0 && v > 0 && s.getFloatValue() > 0) s = "+" + s;
    return d.unit.empty() ? s : d.unit == "x" ? s + "x" : s + " " + d.unit;
}

float aarpy::parseValue (const ParamDef& d, const juce::String& text)
{
    const auto t = text.trim().toLowerCase();
    if (d.isChoice()) { for (int i = 0; i < (int) d.choices.size(); ++i) if (t == juce::String (d.choices[(size_t) i]).toLowerCase()) return (float) i; }
    if (t == "steps") return 0;
    if (t == "open") return d.max;
    float v = t.retainCharacters ("0123456789.-").getFloatValue();
    if (t.contains ("k")) v *= 1000.0f;
    return juce::jlimit (d.min, d.max, v);
}

juce::String aarpy::helpFor (const juce::String& id)
{
    static const std::map<juce::String, juce::String> ui = {
        { "bypass", "Bypass: hear your sound with AARPY switched off." },
        { "help", "Help: hover over anything to see what it does. Click again to turn the tips off." },
        { "preset", "Presets: click for the full list, sorted by style. The menu also saves, imports and exports presets, and you can drop preset files onto the window. Arrows step through them." },
        { "logo", "Settings: help tips and window size." },
        { "undo", "Undo (Ctrl+Z)" }, { "redo", "Redo (Ctrl+Shift+Z)" },
        { "keep", "Keep: stops Evolve and holds on to the variation you are hearing right now." },
        { "random", "Random: new random values for this lane, inside the pattern's range." },
        { "clear", "Clear: sets this lane back to its starting values." },
        { "shapes", "Shapes: ready-made patterns. Classic arp directions, evenly spread rhythms, and tools to shift, flip or copy the steps." },
        { "window", "Pattern range: drag either end to set the first and last step, or drag the middle to slide the whole range along." } };
    if (auto it = ui.find (id); it != ui.end()) return it->second;
    for (auto& d : paramTable()) if (id == juce::String (d.id)) return d.help;
    return {};
}

juce::AudioProcessorValueTreeState::ParameterLayout AarpyProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& d : paramTable())
    {
        const juce::ParameterID pid { d.id, 1 };
        if (d.isChoice())
        {
            juce::StringArray names; for (auto& c : d.choices) names.add (c);
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, names, (int) d.def));
            continue;
        }
        juce::NormalisableRange<float> r (d.min, d.max, d.whole ? 1.0f : 0.0f);
        if (d.skewCentre > 0) r.setSkewForCentre (d.skewCentre);
        const ParamDef* dp = &d;
        layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def, juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([dp] (float v, int) { return valueText (*dp, v); })
            .withValueFromStringFunction ([dp] (const juce::String& s) { return parseValue (*dp, s); })));
    }
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "bypass", 1 }, "Bypass", juce::StringArray { "Off", "On" }, 0));
    return layout;
}

AarpyProcessor::AarpyProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto& d : paramTable()) raw.push_back (apvts.getRawParameterValue (d.id));
    bypassParam = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("bypass"));
    startTimer (100);
}

AarpyProcessor::~AarpyProcessor() { stopTimer(); alive->store (false); }

bool AarpyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void AarpyProcessor::prepareToPlay (double sr, int block)
{
    rate = sr;
    engine.prepare (sr);
    scratch.assign ((size_t) std::max (16, block), 0.0f);
    freeBeat = 0;
}

void AarpyProcessor::readParams (Params& p) const
{
    const auto& t = paramTable();
    for (size_t i = 0; i < t.size(); ++i) { const float v = raw[i]->load(); t[i].apply (p, std::isfinite (v) ? juce::jlimit (t[i].min, t[i].max, v) : t[i].def); }
    if (p.seq.last < p.seq.first) std::swap (p.seq.first, p.seq.last);
    p.bypass = bypassParam != nullptr && bypassParam->getIndex() == 1;
}
Params AarpyProcessor::currentParams() const { Params p; readParams (p); return p; }

void AarpyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), nch = std::min (2, getTotalNumOutputChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (nch == 0 || n == 0 || rate <= 0 || scratch.empty()) return;

    readParams (live);
    double bpm = 120, beat = freeBeat;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) beat = *q;
        }
    if (! std::isfinite (bpm) || bpm < 1) bpm = 120;
    if (! std::isfinite (beat) || std::abs (beat) > 1.0e8) beat = 0;
    const double bps = std::min (bpm, 2000.0) / 60.0 / rate;
    freeBeat = beat + n * bps; // keeps running when the host is stopped, so live playing works

    atomicMax (inPeak, buffer.getMagnitude (0, n));
    const int most = (int) scratch.size();
    for (int at = 0; at < n; at += most) // some hosts send more than they promised
    {
        const int len = std::min (most, n - at);
        float* l = buffer.getWritePointer (0, at);
        float* r = nch > 1 ? buffer.getWritePointer (1, at) : scratch.data();
        if (nch == 1) std::copy (l, l + len, r);
        engine.process (l, r, len, beat + at * bps, bps, live);
        if (nch == 1) for (int i = 0; i < len; ++i) l[i] = 0.5f * (l[i] + r[i]);
    }
    atomicMax (outPeak, buffer.getMagnitude (0, n));
    playStep.store (engine.lastIndex()); hitCount.store (engine.hits()); loopIndex.store (engine.loop (live)); inLevel.store (engine.inputLevel());
    double t = 0.1 + live.releaseMs * 0.001 + live.seq.base * std::exp2 ((double) live.seq.slowOct) * 1.5 * 60.0 / bpm;
    if (live.source == Source::Hits) t += std::min (2.0, 1.25 * 60.0 / bpm);
    if (live.delayMix > 0) t += live.delayBeats * 60.0 / bpm * (1.0 + std::log (0.001) / std::log (std::max (0.02, (double) live.delayFb))) * 2.0;
    tail.store (std::min (t, 60.0));
}

// ---------------------------------------------------------------- parameters

juce::String AarpyProcessor::stepId (int l, int s) { return juce::String (lanes()[(size_t) l].id) + juce::String (s + 1).paddedLeft ('0', 2); }

void AarpyProcessor::setParam (const juce::String& id, float v)
{
    if (auto* prm = apvts.getParameter (id))
    {
        const float n = prm->convertTo0to1 (v);
        if (std::abs (n - prm->getValue()) < 1.0e-7f) return;
        prm->beginChangeGesture(); prm->setValueNotifyingHost (n); prm->endChangeGesture();
    }
}

void AarpyProcessor::keepVariation()
{
    noteUserActivity();
    if (getParam ("evolve") > 0.5f) setParam ("variation", (float) ((juce::roundToInt (getParam ("variation")) + loopIndex.load()) % 1000));
    setParam ("evolve", 0);
}

juce::ValueTree AarpyProcessor::snapshotParams() const
{
    juce::ValueTree t ("PRESET");
    const auto& tb = paramTable();
    for (size_t i = 0; i < tb.size(); ++i) t.setProperty (juce::Identifier (tb[i].id), raw[i]->load(), nullptr);
    return t;
}

void AarpyProcessor::applyParams (const juce::ValueTree& t)
{
    for (auto& d : paramTable())
    {
        const juce::Identifier id (d.id);
        const float v = t.hasProperty (id) ? (float) t.getProperty (id) : d.def;
        setParam (d.id, juce::jlimit (d.min, d.max, std::isfinite (v) ? v : d.def));
    }
}

// ---------------------------------------------------------------- presets

const juce::String AarpyProcessor::getProgramName (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return {};
    return juce::String (factoryPresets()[(size_t) i].style) + " - " + factoryPresets()[(size_t) i].name;
}

void AarpyProcessor::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    const bool msg = juce::MessageManager::existsAndIsCurrentThread();
    if (historyPos >= 0 && msg) captureIfChanged (true);
    juce::ValueTree t ("PRESET");
    for (auto& kv : factoryPresets()[(size_t) index].v) t.setProperty (juce::Identifier (kv.first), kv.second, nullptr);
    applyParams (t);
    currentFactory.store (index);
    setPresetName (factoryPresets()[(size_t) index].name);
    if (historyPos >= 0 && msg) captureIfChanged (true);
}

static juce::String cleanName (const juce::String& n) { return n.removeCharacters ("/\\&:*?\"<>|").trim(); }

bool AarpyProcessor::exportPreset (const juce::File& destIn)
{
    const auto dest = destIn.hasFileExtension ("aarpypreset") ? destIn : juce::File (destIn.getFullPathName() + kExt);
    auto t = snapshotParams();
    t.setProperty ("name", dest.getFileNameWithoutExtension(), nullptr);
    t.setProperty ("plugin", "AARPY", nullptr);
    auto xml = t.createXml();
    return xml != nullptr && xml->writeTo (dest);
}

bool AarpyProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = cleanName (name);
    if (clean.isEmpty()) return false;
    GlobalSettings::presetFolder().createDirectory();
    const bool ok = exportPreset (GlobalSettings::presetFolder().getChildFile (clean + kExt));
    if (ok) setPresetName (clean);
    return ok;
}

bool AarpyProcessor::isPresetFile (const juce::File& f)
{
    if (! f.existsAsFile() || ! f.hasFileExtension ("aarpypreset") || f.getSize() > 1024 * 1024) return false;
    auto xml = juce::XmlDocument::parse (f);
    return xml != nullptr && xml->hasTagName ("PRESET");
}

bool AarpyProcessor::loadUserPreset (const juce::File& f)
{
    if (! isPresetFile (f)) return false;
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    if (historyPos >= 0) captureIfChanged (true);
    applyParams (juce::ValueTree::fromXml (*xml));
    setPresetName (f.getFileNameWithoutExtension());
    if (historyPos >= 0) captureIfChanged (true);
    return true;
}

int AarpyProcessor::importPresets (const juce::Array<juce::File>& files, juce::StringArray* rejected)
{
    auto dir = GlobalSettings::presetFolder();
    dir.createDirectory();
    int count = 0; juce::File last;
    for (auto& f : files)
    {
        auto refuse = [&] { if (rejected != nullptr) rejected->add (f.getFileName()); };
        if (! isPresetFile (f)) { refuse(); continue; }
        auto base = cleanName (f.getFileNameWithoutExtension());
        if (base.isEmpty()) base = "Imported";
        auto dest = dir.getChildFile (base + kExt);
        if (dest != f)
        {
            for (int n = 2; dest.exists(); ++n) dest = dir.getChildFile (base + " " + juce::String (n) + kExt);
            if (! f.copyFileTo (dest)) { refuse(); continue; }
        }
        last = dest; ++count;
    }
    if (count > 0) loadUserPreset (last);
    return count;
}

// ---------------------------------------------------------------- state

void AarpyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const juce::ScopedLock sl (stateLock);
    juce::ValueTree root ("AARPY");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("uiScale", uiScale.load(), nullptr);
    root.setProperty ("preset", presetName, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void AarpyProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("AARPY")) return;
    {
        const juce::ScopedLock sl (stateLock);
        auto params = root.getChildWithName (apvts.state.getType());
        if (params.isValid()) apvts.replaceState (params);
        uiScale.store ((float) (double) root.getProperty ("uiScale", -1.0));
        presetName = root.getProperty ("preset", "Default").toString();
    }
    // a loaded project starts a fresh undo history
    if (juce::MessageManager::existsAndIsCurrentThread()) { history.clear(); historyPos = -1; }
    else juce::MessageManager::callAsync ([this, a = alive] { if (a->load()) { history.clear(); historyPos = -1; } });
}

// ---------------------------------------------------------------- undo / redo

uint64_t AarpyProcessor::fullHash() const
{
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h] (uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (auto* r : raw) { const float v = r->load(); uint32_t u; std::memcpy (&u, &v, 4); mix (u); }
    mix ((uint64_t) getPresetName().hashCode64());
    return h;
}

AarpyProcessor::Snapshot AarpyProcessor::makeSnapshot()
{
    Snapshot s;
    auto t = snapshotParams();
    t.setProperty ("presetName", getPresetName(), nullptr);
    { juce::MemoryOutputStream os (s.packed, false); juce::GZIPCompressorOutputStream gz (os, 6); t.writeToStream (gz); }
    return s;
}

void AarpyProcessor::applySnapshot (const Snapshot& s)
{
    juce::MemoryInputStream in (s.packed, false);
    juce::GZIPDecompressorInputStream gz (in);
    auto t = juce::ValueTree::readFromStream (gz);
    if (! t.isValid()) return;
    applyParams (t);
    setPresetName (t.getProperty ("presetName", "Default").toString());
    baselineHash = pendingHash = fullHash(); pendingTicks = 0; userTouched = false;
}

void AarpyProcessor::captureIfChanged (bool userEdit)
{
    if (historyPos >= 0 && fullHash() == baselineHash) return;
    if (historyPos < 0) { history.clear(); history.push_back (makeSnapshot()); historyPos = 0; }
    else if (! userEdit) history[(size_t) historyPos] = makeSnapshot();
    else
    {
        history.erase (history.begin() + historyPos + 1, history.end());
        history.push_back (makeSnapshot());
        if ((int) history.size() > maxHistory) history.erase (history.begin());
        historyPos = (int) history.size() - 1;
    }
    baselineHash = pendingHash = fullHash(); pendingTicks = 0;
}

bool AarpyProcessor::undo()
{
    captureIfChanged (true);
    if (! canUndo()) return false;
    applySnapshot (history[(size_t) --historyPos]);
    return true;
}

bool AarpyProcessor::redo()
{
    captureIfChanged (true);
    if (! canRedo()) return false;
    applySnapshot (history[(size_t) ++historyPos]);
    return true;
}

void AarpyProcessor::timerCallback()
{
    const juce::ScopedTryLock tl (stateLock);
    if (! tl.isLocked()) return; // the host is saving or loading: try next tick
    if (historyPos < 0) { captureIfChanged (false); return; }
    const auto h = fullHash();
    if (h == baselineHash) { pendingTicks = 0; return; }
    if (h != pendingHash) { pendingHash = h; pendingTicks = 0; return; }
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
    if (++pendingTicks >= 2) { captureIfChanged (userTouched); userTouched = false; }
}

juce::AudioProcessorEditor* AarpyProcessor::createEditor() { return new AarpyEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AarpyProcessor(); }
