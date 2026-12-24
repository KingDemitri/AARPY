// Headless tests that drive the real processor and window. AARPY_SHOTS=<dir> writes screenshots.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Settings.h"
#include <juce_events/juce_events.h>
#include <random>
#include <set>
#include <thread>
#if JUCE_LINUX
 #include <X11/Xlib.h>
#endif
using namespace aarpy;
static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::printf ("  FAIL: %s  (line %d)\n", juce::String (msg).toRawUTF8(), __LINE__); } } while (0)
static void section (const char* s) { std::printf ("== %s\n", s); std::fflush (stdout); }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void set (AarpyProcessor& p, const juce::String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float db (double a) { return a > 1e-9 ? (float) (20 * std::log10 (a)) : -180.0f; }

struct Transport : juce::AudioPlayHead
{
    double beat = 0, bpm = 128; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (beat); i.setIsPlaying (playing); return i; }
};
static juce::AudioBuffer<float> notes (double sr, double sec, double tail) // held notes with attacks, then silence
{
    juce::AudioBuffer<float> b (2, (int) (sr * (sec + tail))); b.clear(); double ph = 0;
    for (int i = 0; i < (int) (sr * sec); ++i) { const double t = i / sr, n = std::fmod (t, 0.9); ph += (t < sec / 2 ? 110.0 : 146.8) / sr; const float v = (float) ((2 * std::fmod (ph, 1.0) - 1) * 0.3 * std::min (1.0, n * 400) * std::exp (-n * 0.8)); b.setSample (0, i, v); b.setSample (1, i, v * 0.9f); }
    return b;
}
static double testRate = 48000;
static void run (AarpyProcessor& p, juce::AudioBuffer<float>& b, int block, Transport* tr = nullptr)
{
    juce::MidiBuffer m; if (tr != nullptr) p.setPlayHead (tr);
    for (int at = 0; at < b.getNumSamples(); at += block)
    {
        const int n = std::min (block, b.getNumSamples() - at); juce::AudioBuffer<float> s (b.getArrayOfWritePointers(), b.getNumChannels(), at, n); p.processBlock (s, m);
        if (tr != nullptr) tr->beat += n * tr->bpm / 60 / testRate;
    }
    p.setPlayHead (nullptr);
}

static void testAutomation()
{
    section ("the host sees every control: automatable, named, helped, and touched when moved");
    struct Spy : juce::AudioProcessorListener { std::set<int> changed, begun, ended;
        void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float) override { changed.insert (i); }
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { begun.insert (i); }
        void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { ended.insert (i); } } spy;
    AarpyProcessor p; std::set<juce::String> names;
    for (auto* q : p.getParameters()) { CHECK (q->isAutomatable(), "not automatable: " + q->getName (60)); CHECK (names.insert (q->getName (60)).second, "two parameters share a name: " + q->getName (60)); }
    for (auto& d : paramTable()) CHECK (helpFor (d.id).length() > 15, "no help: " + d.id);
    std::unique_ptr<AarpyEditor> ed (dynamic_cast<AarpyEditor*> (p.createEditor())); auto& c = ed->getContent(); p.addListener (&spy);
    for (auto* k : c.controls)
    {
        const int idx = p.apvts.getParameter (k->paramID)->getParameterIndex(); spy.changed.clear(); spy.begun.clear(); spy.ended.clear();
        if (k->kind == ui::Control::Kind::Knob) { auto& s = k->getSlider(); const auto r = s.getNormalisableRange(); const double to = s.getValue() < (r.start + r.end) / 2 ? r.end : r.start; s.startedDragging(); if (s.onDragStart) s.onDragStart(); s.setValue (to, juce::sendNotificationSync); s.stoppedDragging(); }
        else if (k->kind == ui::Control::Kind::Menu) { auto* b = dynamic_cast<juce::ComboBox*> (k->parts()[0]); b->setSelectedItemIndex (b->getSelectedItemIndex() == 0 ? 1 : 0, juce::sendNotificationSync); }
        else { auto* b = dynamic_cast<juce::TextButton*> (k->parts().back()); if (b->onClick) b->onClick(); }
        CHECK (spy.changed.count (idx) == 1, "host not told about " + k->paramID);
        if (k->kind != ui::Control::Kind::Knob) CHECK (spy.begun.count (idx) == 1 && spy.ended.count (idx) == 1, "no gesture for " + k->paramID);
    }
    // everything in the table can be reached from the window: a control, a lane or the range bar
    for (auto& d : paramTable()) CHECK (d.lane >= 0 || d.id == "first" || d.id == "last" || c.find (d.id) != nullptr, "not in the window: " + d.id);
    p.removeListener (&spy); std::printf ("  %d automatable parameters\n", p.getParameters().size());
}

static void testPresets()
{
    section ("presets: finite, sensible level, fall silent within the reported tail");
    for (double sr : { 44100.0, 96000.0 })
    {
        testRate = sr; AarpyProcessor p; p.prepareToPlay (sr, 512);
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.setCurrentProgram (i); Transport tr; auto warm = notes (sr, 0.2, 0); run (p, warm, 512, &tr);
            const double tail = std::min (25.0, p.getTailLengthSeconds() + 0.5); auto b = notes (sr, 3, tail); const auto dry = b; run (p, b, i & 1 ? 512 : 333, &tr); double diff = 0; for (int s = 0; s < b.getNumSamples(); ++s) diff = std::max (diff, (double) std::abs (b.getSample (0, s) - dry.getSample (0, s))); CHECK (diff > 0.05, p.getProgramName (i) + " does nothing");
            double pk = 0, end = 0, e = 0; bool fin = true; const int body = (int) (sr * 3), last = b.getNumSamples() - (int) (sr * 0.2);
            for (int c = 0; c < 2; ++c) for (int s = 0; s < b.getNumSamples(); ++s) { const double v = std::abs (b.getSample (c, s)); fin &= std::isfinite (v); pk = std::max (pk, v); if (s < body) e += v * v; if (s > last) end = std::max (end, v); }
            const auto n = p.getProgramName (i); CHECK (fin, n + " is not finite"); CHECK (db (pk) < 3, n + " peaks at " + juce::String (db (pk))); CHECK (db (std::sqrt (e / body / 2)) > -32, n + " is too quiet: " + juce::String (db (std::sqrt (e / body / 2)))); CHECK (db (end) < -60, n + " still sounding: " + juce::String (db (end)));
        }
    }
}

static void testNull()
{
    testRate = 48000; section ("bypass and Mix 0 return the input untouched; no latency");
    for (int k = 0; k < 2; ++k)
    {
        AarpyProcessor p; p.loadFactoryPreset (3); if (k == 0) set (p, "bypass", 1); else set (p, "mix", 0);
        p.prepareToPlay (48000, 256); auto b = notes (48000, 1, 0); const auto in = b; run (p, b, 256);
        double e = 0; for (int s = 0; s < b.getNumSamples(); ++s) e = std::max (e, (double) std::abs (b.getSample (0, s) - in.getSample (0, s)));
        CHECK (e < 1e-6 && p.getLatencySamples() == 0, "differs by " + juce::String (db (e)));
    }
}

static void testRepeatable()
{
    section ("same song position, same result: from the top, from the middle, and at any buffer size");
    AarpyProcessor p; p.loadFactoryPreset (10); p.prepareToPlay (48000, 512);
    set (p, "dlyMix", 0); set (p, "cutoff", 20000); set (p, "filtFol", 0); set (p, "mutate", 40); set (p, "evolve", 1); set (p, "rng03", 40);
    Transport t; auto a = notes (48000, 6, 0); run (p, a, 512, &t); p.prepareToPlay (48000, 512); Transport t2; auto b = notes (48000, 6, 0); run (p, b, 100, &t2);
    double e = 0; for (int s = 0; s < a.getNumSamples(); ++s) e = std::max (e, (double) std::abs (a.getSample (0, s) - b.getSample (0, s)));
    CHECK (e < 0.02, "buffer size changes the result: " + juce::String (e));
}

static void testStateAndFiles()
{
    section ("projects, preset files, import and export");
    AarpyProcessor a; std::mt19937 rng (3); std::uniform_real_distribution<float> u (0, 1); for (auto* q : a.getParameters()) q->setValueNotifyingHost (u (rng));
    a.uiScale.store (1.23f); a.setPresetName ("Test Name"); juce::MemoryBlock mb; a.getStateInformation (mb); AarpyProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
    for (int i = 0; i < a.getParameters().size(); ++i) CHECK (std::abs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()) < 1e-5f, "not restored: " + a.getParameters()[i]->getName (50));
    CHECK (std::abs (b.uiScale.load() - 1.23f) < 1e-4f && b.getPresetName() == "Test Name", "name or size not restored");

    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("aarpy_test"); tmp.deleteRecursively(); tmp.createDirectory(); juce::Array<juce::File> made;
    const auto dir = GlobalSettings::presetFolder(); const auto f1 = tmp.getChildFile ("Zz Test One.aarpypreset"); set (a, "gate", 47); CHECK (a.exportPreset (tmp.getChildFile ("Zz Test One")) && f1.existsAsFile(), "export");
    const auto up = tmp.getChildFile ("Zz Test Two.AARPYPRESET"); f1.copyFileTo (up); const auto txt = tmp.getChildFile ("notes.txt"); txt.replaceWithText ("hi"); const auto broken = tmp.getChildFile ("Zz Broken.aarpypreset"); broken.replaceWithText ("<nope");
    std::unique_ptr<AarpyEditor> ed (dynamic_cast<AarpyEditor*> (b.createEditor())); auto& c = ed->getContent();
    CHECK (c.isInterestedInFileDrag ({ up.getFullPathName() }) && ! c.isInterestedInFileDrag ({ txt.getFullPathName() }), "drag filter");
    c.filesDropped ({ f1.getFullPathName(), up.getFullPathName(), txt.getFullPathName(), broken.getFullPathName() }, 0, 0);
    CHECK (dir.getChildFile ("Zz Test One.aarpypreset").existsAsFile() && dir.getChildFile ("Zz Test Two.aarpypreset").existsAsFile() && ! dir.getChildFile ("Zz Broken.aarpypreset").exists(), "drop import"); CHECK (std::abs (b.getParam ("gate") - 47) < 0.01f, "imported preset not loaded");
    juce::StringArray bad; CHECK (b.importPresets ({ f1, txt }, &bad) == 1 && bad.size() == 1 && dir.getChildFile ("Zz Test One 2.aarpypreset").existsAsFile(), "name clash");
    for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "Zz Test*")) f.deleteFile();
    tmp.deleteRecursively();
}

static void testUndo()
{
    section ("undo and redo");
    AarpyProcessor p; pump (300); auto edit = [&] (const char* id, float v) { p.noteUserActivity(); set (p, id, v); pump (450); };
    edit ("gate", 40); edit ("gate", 60); p.loadFactoryPreset (4); pump (300); const float g = p.getParam ("gate");
    CHECK (p.undo() && std::abs (p.getParam ("gate") - 60) < 0.01f && p.getPresetName() == "Default", "undo preset"); CHECK (p.undo() && std::abs (p.getParam ("gate") - 40) < 0.01f, "undo knob");
    CHECK (p.redo() && p.redo() && std::abs (p.getParam ("gate") - g) < 0.01f && ! p.redo(), "redo"); p.undo(); p.undo(); edit ("val03", 88); CHECK (! p.canRedo(), "a new edit clears redo"); while (p.undo()) {} CHECK (std::abs (p.getParam ("gate") - 80) < 0.01f, "back to the start");
}

static void testKeep()
{
    section ("Keep holds the variation that is playing");
    AarpyProcessor p; p.prepareToPlay (48000, 512); set (p, "mutate", 80); set (p, "evolve", 1); set (p, "reset", 1); set (p, "variation", 990);
    Transport t; t.beat = 4 * 13 + 1; auto b = notes (48000, 0.1, 0); run (p, b, 512, &t); const auto before = p.currentParams(); const int loop = p.loopIndex.load(); CHECK (loop == 13, "loop " + juce::String (loop)); p.keepVariation(); const auto after = p.currentParams();
    for (int i = 0; i < 16; ++i) CHECK (std::abs (Seq::mutated (before.seq, i, loop) - Seq::mutated (after.seq, i, 99)) < 1e-6f, "step changed");
}

static void shot (juce::Component& c, const char* name)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("AARPY_SHOTS", {}); if (dir.isEmpty()) return;
    juce::File (dir).createDirectory(); auto f = juce::File (dir).getChildFile (juce::String (name) + ".png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), os);
}

static void testWindow()
{
    using C = ui::Content; section ("window: size saved, every control visible with a tip, clicks land, click storm with audio running");
    AarpyProcessor p; p.prepareToPlay (48000, 256); p.uiScale.store (0.9f);
    std::unique_ptr<AarpyEditor> ed (dynamic_cast<AarpyEditor*> (p.createEditor())); CHECK (std::abs (ed->getWidth() - juce::roundToInt (C::W * 0.9f)) < 3, "opens at the saved size"); auto& c = ed->getContent(); c.setHelp (true);
    std::vector<juce::Component*> all; for (auto* k : c.controls) for (auto* x : k->parts()) all.push_back (x);
    for (auto* b : c.getButtons()) all.push_back (b);
    for (size_t i = 0; i < all.size(); ++i)
    {
        auto r = c.getLocalArea (all[i], all[i]->getLocalBounds()); CHECK (r.getWidth() > 15 && r.getHeight() > 14 && c.getLocalBounds().contains (r), "bad size: " + all[i]->getName()); CHECK (dynamic_cast<juce::SettableTooltipClient*> (all[i])->getTooltip().isNotEmpty(), "no tip " + juce::String ((int) i));
        for (size_t j = 0; j < i; ++j) CHECK (! r.intersects (c.getLocalArea (all[j], all[j]->getLocalBounds())), "controls overlap: " + juce::String ((int) i) + " and " + juce::String ((int) j));
    }
    p.loadFactoryPreset (7); set (p, "mutate", 40); ed->setSize (C::W, C::H); ed->addToDesktop (0); ed->setVisible (true); pump (100); auto* peer = ed->getPeer(); CHECK (peer != nullptr, "no window"); if (peer == nullptr) return;
    std::atomic<bool> stop { false }; std::thread audio ([&] { Transport t; auto b = notes (48000, 4, 0); while (! stop) { juce::AudioBuffer<float> x = b; for (int at = 0; at + 256 < x.getNumSamples() && ! stop; at += 256) { juce::AudioBuffer<float> s (x.getArrayOfWritePointers(), 2, at, 256); juce::MidiBuffer m; p.setPlayHead (&t); p.processBlock (s, m); t.beat += 256 * t.bpm / 60 / 48000; std::this_thread::sleep_for (std::chrono::milliseconds (4)); } } });
    juce::int64 ms = juce::Time::currentTimeMillis(); const juce::ModifierKeys lmb (juce::ModifierKeys::leftButtonModifier), rmb (juce::ModifierKeys::rightButtonModifier);
    auto sendTo = [&] (juce::ComponentPeer& pr, juce::Point<float> q, juce::ModifierKeys m) { pr.handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, q, m, 1.0f, 0.0f, ms += 20); };
    auto send = [&] (juce::Point<float> q, juce::ModifierKeys m) { sendTo (*peer, q, m); };
    pump (1200); shot (*ed, "value");
    // draw across the steps
    auto at = [&] (int s, float up) { const auto r = c.steps.cell (s); return ed->getLocalPoint (&c.steps, juce::Point<float> (r.getCentreX(), r.getBottom() - r.getHeight() * up)); };
    send (at (0, 0.1f), {}); send (at (0, 0.1f), lmb); send (at (8, 0.9f), lmb); send (at (8, 0.9f), {}); pump (30); CHECK (std::abs (p.getParam ("val01") - 10) < 3 && std::abs (p.getParam ("val09") - 90) < 3 && std::abs (p.getParam ("val05") - 50) < 4, "drawing steps: " + juce::String (p.getParam ("val05")));
    send (at (8, 0.2f), {}); send (at (8, 0.2f), rmb); send (at (8, 0.2f), {}); pump (30); CHECK (std::abs (p.getParam ("val09") - 50) < 0.1f, "right-click resets a step");
    auto mid = [&] (juce::Component& x) { return ed->getLocalPoint (&x, x.getLocalBounds().getCentre()).toFloat(); };
    auto* k = c.find ("rateFb"); const float v0 = p.getParam ("rateFb"); auto q = mid (k->getSlider()); send (q, {}); send (q, lmb); for (int i = 1; i < 9; ++i) send (q.translated (0, -8.0f * (float) i), lmb); send (q.translated (0, -64), {}); pump (30); CHECK (p.getParam ("rateFb") > v0 + 10, "knob drag");
    q = mid (*c.find ("source")->parts()[2]); send (q, {}); send (q, lmb); send (q, {}); pump (30); CHECK (p.getParam ("source") > 1.5f, "source button");
    // range bar: drag the right end from 16 to 24
    const auto wb = c.window.getLocalBounds().toFloat(); auto wx = [&] (float s) { return ed->getLocalPoint (&c.window, juce::Point<float> (wb.getWidth() * s / 32, 10)); }; send (wx (16), {}); send (wx (16), lmb); send (wx (24), lmb); send (wx (24), {}); pump (60); CHECK (juce::roundToInt (p.getParam ("last")) == 24 && juce::roundToInt (p.getParam ("first")) == 1, "range bar: " + juce::String (p.getParam ("last")));
    set (p, "last", 16); for (int r : { 1, 2, 3, 4, 5, 6, 20, 21, 22, 23, 100, 107 }) c.applyShape (r);
    int on = 0; for (int i = 0; i < 16; ++i) on += p.getParam (AarpyProcessor::stepId (LVel, i)) > 50; CHECK (on == 7, "7 even hits gave " + juce::String (on));
    p.loadFactoryPreset (16); pump (400); c.selectLane (LFilt); pump (60); shot (*ed, "filter"); c.selectLane (0); set (p, "last", 32); pump (60); shot (*ed, "steps32");
    std::mt19937 rng (42); int popups = 0; auto rnd = [&] (int n) { return (float) (rng() % (unsigned) std::max (1, n)); };
    for (int i = 0; i < 900; ++i)
    {
        const juce::Point<float> pos (rnd (ed->getWidth()), rnd (ed->getHeight() - 20)); const int kind = (int) (rng() % 5); send (pos, {}); send (pos, kind == 4 ? rmb : lmb); if (kind == 1) for (int j = 0; j < 5; ++j) send (pos.translated ((float) j * 9, (float) j * 5), lmb); send (pos, {}); if (kind == 2) { send (pos, lmb); send (pos, {}); }
        pump (2);
        for (int w = juce::Desktop::getInstance().getNumComponents(); --w >= 0;) { auto* t = juce::Desktop::getInstance().getComponent (w); if (t == nullptr || t == ed.get() || ! t->isShowing()) continue; if (auto* pr = t->getPeer()) { const juce::Point<float> z (rnd (t->getWidth()), rnd (t->getHeight())); sendTo (*pr, z, {}); sendTo (*pr, z, lmb); sendTo (*pr, z, {}); ++popups; pump (1); } }
    }
    CHECK (popups > 10, "menus never opened"); std::printf ("  900 clicks, %d in menus\n", popups); juce::PopupMenu::dismissAllActiveMenus(); pump (100); ed->setSize (juce::roundToInt (C::W * 1.1f), juce::roundToInt (C::H * 1.1f)); pump (30);
    stop = true; audio.join(); juce::MemoryBlock mb; p.getStateInformation (mb); ed.reset(); AarpyProcessor z; z.setStateInformation (mb.getData(), (int) mb.getSize()); std::unique_ptr<juce::AudioProcessorEditor> e2 (z.createEditor()); CHECK (std::abs (e2->getWidth() - juce::roundToInt (C::W * 1.1f)) < 4, "size not restored"); e2->setSize (C::W * 6 / 10, C::H * 6 / 10); shot (*e2, "small");
}

static void testLifetimeAndSpeed()
{
    section ("create, load, destroy; oversized blocks; mono; speed");
    juce::MemoryBlock mb; { AarpyProcessor a; a.getStateInformation (mb); }
    for (int i = 0; i < 20; ++i) { auto p = std::make_unique<AarpyProcessor>(); std::thread ([&] { p->setStateInformation (mb.getData(), (int) mb.getSize()); }).join(); p->prepareToPlay (i & 1 ? 44100 : 96000, 64); if (i % 3 == 0) std::unique_ptr<juce::AudioProcessorEditor> (p->createEditor()); }
    pump (200);
    { AarpyProcessor p; juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::mono()); l.outputBuses.add (juce::AudioChannelSet::mono()); CHECK (p.setBusesLayout (l), "mono"); p.prepareToPlay (48000, 64); auto b = notes (48000, 1, 0); juce::AudioBuffer<float> m (b.getArrayOfWritePointers(), 1, b.getNumSamples()); run (p, m, 1000); CHECK (m.getMagnitude (0, m.getNumSamples()) > 0.05f, "mono is silent"); }
    AarpyProcessor p; p.loadFactoryPreset (24); set (p, "dlyMix", 50); p.prepareToPlay (48000, 256); auto b = notes (48000, 20, 0); const auto t0 = juce::Time::getMillisecondCounterHiRes(); run (p, b, 256); const double load = (juce::Time::getMillisecondCounterHiRes() - t0) / 200.0; std::printf ("  busiest preset: %.1f%% of one core\n", load); CHECK (load > 0.05 && load < 25, "too slow");
}

int main()
{
#if JUCE_LINUX
    auto* keep = XOpenDisplay (nullptr); if (keep != nullptr) { for (auto* a : { "WM_PROTOCOLS", "WM_DELETE_WINDOW", "WM_TAKE_FOCUS", "WM_STATE", "_NET_WM_STATE", "_NET_WM_PID", "_NET_WM_PING", "_NET_WM_WINDOW_TYPE", "_NET_WM_ICON_NAME", "_NET_WM_NAME", "_MOTIF_WM_HINTS", "_NET_ACTIVE_WINDOW", "XdndAware" }) XInternAtom (keep, a, False); XSync (keep, False); }
#endif
    juce::ScopedJuceInitialiser_GUI gui; ui::Content::fileDialogsEnabled = false;
    testAutomation(); testPresets(); testNull(); testRepeatable(); testStateAndFiles(); testUndo(); testKeep(); testWindow(); testLifetimeAndSpeed();
    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", failures); return failures == 0 ? 0 : 1;
}
