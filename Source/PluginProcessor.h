#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets.h"
#include <array>
#include <map>
#include <atomic>
#include <memory>

namespace aarpy
{
juce::String valueText (const ParamDef&, float v);
float parseValue (const ParamDef&, const juce::String&);
juce::String helpFor (const juce::String& id);
}

class AarpyProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    AarpyProcessor();
    ~AarpyProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "AARPY"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return tail.load(); }

    int getNumPrograms() override { return (int) aarpy::factoryPresets().size(); }
    int getCurrentProgram() override { return currentFactory.load(); }
    void setCurrentProgram (int i) override { loadFactoryPreset (i); }
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---- presets
    static constexpr const char* kExt = ".aarpypreset";
    void loadFactoryPreset (int index);
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File&);
    bool exportPreset (const juce::File& dest);
    int importPresets (const juce::Array<juce::File>&, juce::StringArray* rejected = nullptr);
    static bool isPresetFile (const juce::File&);
    juce::String getPresetName() const { const juce::ScopedLock sl (stateLock); return presetName; }
    void setPresetName (const juce::String& n) { const juce::ScopedLock sl (stateLock); presetName = n; }

    // ---- editing helpers. Every change goes through the host, so automation and "last tweaked" see it.
    void setParam (const juce::String& id, float value);
    float getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    static juce::String stepId (int lane, int step);
    void keepVariation();

    // ---- undo / redo (message thread)
    bool undo();
    bool redo();
    bool canUndo() const { return historyPos > 0; }
    bool canRedo() const { return historyPos >= 0 && historyPos + 1 < (int) history.size(); }
    void noteUserActivity() { userTouched = true; }

    // ---- shared with the window
    std::atomic<float> uiScale { -1.0f };
    std::atomic<int> playStep { -1 }, hitCount { 0 }, loopIndex { 0 };
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, inLevel { 0 };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    aarpy::Params currentParams() const;

private:
    void timerCallback() override;
    void readParams (aarpy::Params&) const;
    juce::ValueTree snapshotParams() const;
    void applyParams (const juce::ValueTree&);
    struct Snapshot { juce::MemoryBlock packed; };
    Snapshot makeSnapshot();
    void applySnapshot (const Snapshot&);
    void captureIfChanged (bool userEdit);
    uint64_t fullHash() const;

    aarpy::Engine engine;
    std::vector<const std::atomic<float>*> raw;
    juce::AudioParameterChoice* bypassParam = nullptr;
    aarpy::Params live;
    std::vector<float> scratch;
    double freeBeat = 0, rate = 0;
    std::atomic<double> tail { 2.0 };

    mutable juce::CriticalSection stateLock;
    juce::String presetName { "Default" };
    std::atomic<int> currentFactory { 0 };
    std::vector<Snapshot> history;
    int historyPos = -1;
    static constexpr int maxHistory = 1000;
    uint64_t baselineHash = 0, pendingHash = 0;
    int pendingTicks = 0;
    bool userTouched = false;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AarpyProcessor)
};
