#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace aarpy::ui
{
namespace Col
{
    const juce::Colour bg     { 0xff14131a }, panel { 0xff1f1d28 }, well { 0xff100f15 }, line { 0xff353142 }, text { 0xffece8f2 }, dim { 0xff9a93a8 };
    const juce::Colour sun    { 0xffffc04d }, coral { 0xffff7660 }, mint { 0xff74e0bd }, violet { 0xffa996ff }, sky { 0xff6fc3f5 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (15.0f)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (16.0f)); }
};

// One cell on a panel: a title with a knob, a drop-down, a toggle or a row of buttons under it, bound to one parameter.
class Control : public juce::Component
{
public:
    enum class Kind { Knob, Menu, Toggle, Row };
    Control (AarpyProcessor&, const juce::String& id, const juce::String& title, Kind, juce::Colour);
    void resized() override;
    void paint (juce::Graphics&) override;
    std::vector<juce::Component*> parts();
    const juce::String paramID;
    const Kind kind;
    juce::Slider& getSlider() { return slider; }
private:
    struct TypeSlider : juce::Slider { void mouseDoubleClick (const juce::MouseEvent&) override { showTextBox(); } void mouseDown (const juce::MouseEvent&) override; juce::RangedAudioParameter* prm = nullptr; };
    void choose (int i);
    void showChoice (float v);
    juce::RangedAudioParameter* prm;
    juce::String title;
    TypeSlider slider; juce::ComboBox box; juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    std::unique_ptr<juce::ParameterAttachment> pAtt;
};

class UndoArrowButton : public juce::Button
{
public:
    explicit UndoArrowButton (bool r) : juce::Button (r ? "Redo" : "Undo"), isRedo (r) {}
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    bool isRedo;
};

// The pattern: draw the selected lane, watch the route it takes.
class StepView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepView (AarpyProcessor&);
    ~StepView() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void setLane (int l) { lane = l; repaint(); }
    int getLane() const { return lane; }
    void tick();
    int shownSteps() const;
    juce::Rectangle<float> cell (int step) const;
private:
    void edit (juce::Point<float>);
    void write (int l, int step, float v);
    void endEdit();
    float laneValue (int l, int s) const { return proc.getParam (AarpyProcessor::stepId (l, s)); }
    juce::String describe (int step) const;
    AarpyProcessor& proc;
    int lane = 0, hover = -1, lastStep = -1, lastHits = 0; float lastV = 0, paintV = 0; bool erasing = false, ranging = false;
    std::vector<juce::RangedAudioParameter*> held;
    struct Trail { int step; float age; };
    std::vector<Trail> trail;
};

// Which steps are in the pattern: drag the ends, or the middle to slide it.
class WindowBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WindowBar (AarpyProcessor& p) : proc (p) {}
    ~WindowBar() override { finish(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { finish(); }
private:
    void finish();
    void set (const char* id, int v);
    AarpyProcessor& proc; int mode = 0, grab = 0, f0 = 0, l0 = 0; bool active = false;
};

class Meter : public juce::Component { public: float v = 0; juce::String label; void paint (juce::Graphics&) override; };

class Content : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    static constexpr int W = 1280, H = 872;
    explicit Content (AarpyProcessor&);
    ~Content() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override { proc.noteUserActivity(); }
    void setHelp (bool);
    void selectLane (int);
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragHover = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void importFiles (const juce::Array<juce::File>&);
    void applyShape (int);
    std::function<void()> onSizeRequest;
    static inline bool fileDialogsEnabled = true; // the test app switches OS dialogs off
    juce::OwnedArray<Control> controls;
    std::vector<juce::Button*> getButtons();
    Control* find (const juce::String& id);
    StepView steps;
    WindowBar window;
private:
    struct Panel { juce::String title; juce::Rectangle<int> r; juce::Colour c; };
    void timerCallback() override;
    Control* add (const juce::String& id, const juce::String& title, Control::Kind, juce::Colour);
    void showSettingsMenu(); void handleSettings (int);
    void showPresetMenu();   void handlePreset (int);
    void showShapeMenu();
    void stepPreset (int);
    void askSavePreset(); void finishSave (int);
    void chooseImport(); void chooseExport();
    void importChosen (const juce::FileChooser&); void exportChosen (const juce::FileChooser&);
    void refreshUserPresets();
    void flash (const juce::String&);
    void randomLane(); void clearLane();

    AarpyProcessor& proc;
    LookAndFeel lnf;
    juce::TextButton logo { "AARPY" }, prev { "<" }, next { ">" }, presetBtn, help { "?" }, bypass { "BYPASS" }, keep { "KEEP" }, random { "RANDOM" }, clear { "CLEAR" }, shapes { "SHAPES" };
    UndoArrowButton undoBtn { false }, redoBtn { true };
    juce::OwnedArray<juce::TextButton> laneTabs;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    Meter inMeter, outMeter;
    std::vector<Panel> panels;
    std::unique_ptr<juce::TooltipWindow> tips;
    std::unique_ptr<juce::AlertWindow> saveDialog;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userPresets;
    juce::String flashText; juce::uint32 flashUntil = 0;
    int presetIndex = 0; bool dragHover = false;
};
}

class AarpyEditor : public juce::AudioProcessorEditor
{
public:
    explicit AarpyEditor (AarpyProcessor&);
    ~AarpyEditor() override { content.reset(); }
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (aarpy::ui::Col::bg); }
    bool keyPressed (const juce::KeyPress&) override;
    aarpy::ui::Content& getContent() { return *content; }
    float getScale() const { return scale; }
private:
    AarpyProcessor& proc;
    std::unique_ptr<aarpy::ui::Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    float scale = 1.0f; bool initialising = true;
};
