#include "PluginEditor.h"
#include "Settings.h"

using namespace aarpy;
using namespace aarpy::ui;

static juce::Font font (float h, bool bold = false) { return juce::Font (bold ? juce::FontOptions (h, juce::Font::bold) : juce::FontOptions (h)); }

// ============================================================ look

LookAndFeel::LookAndFeel()
{
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2b2836));
    setColour (juce::TooltipWindow::textColourId, Col::text);
    setColour (juce::TooltipWindow::outlineColourId, Col::sun.withAlpha (0.6f));
    setColour (juce::PopupMenu::backgroundColourId, Col::panel);
    setColour (juce::PopupMenu::textColourId, Col::text);
    setColour (juce::PopupMenu::headerTextColourId, Col::sun);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff453f58));
    setColour (juce::ComboBox::textColourId, Col::text);
    setColour (juce::ComboBox::backgroundColourId, Col::well);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2836));
    setColour (juce::Slider::textBoxTextColourId, Col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, Col::text);
    setColour (juce::TextEditor::backgroundColourId, Col::well);
    setColour (juce::TextEditor::textColourId, Col::text);
    setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff5a5273));
    setColour (juce::AlertWindow::backgroundColourId, Col::panel);
    setColour (juce::AlertWindow::textColourId, Col::text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = std::min (area.getWidth(), area.getHeight()) - 4;
    const auto c = area.getCentre(); const float rad = size * 0.5f, ang = a0 + pos * (a1 - a0);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Path bg; bg.addCentredArc (c.x, c.y, rad - 2, rad - 2, 0, a0, a1, true);
    g.setColour (Col::line); g.strokePath (bg, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const auto& rng = s.getNormalisableRange();
    const float from = rng.start < 0 && rng.end > 0 ? (float) rng.convertTo0to1 (0.0) : 0.0f;
    juce::Path val; val.addCentredArc (c.x, c.y, rad - 2, rad - 2, 0, a0 + from * (a1 - a0), ang, true);
    g.setColour (col); g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (s.isMouseOverOrDragging() ? 0xff454056 : 0xff383446)); g.fillEllipse (juce::Rectangle<float> (size * 0.66f, size * 0.66f).withCentre (c));
    g.setColour (Col::text); g.drawLine ({ c.getPointOnCircumference (rad * 0.22f, ang), c.getPointOnCircumference (rad * 0.58f, ang) }, 3.0f);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f); const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    auto base = on ? accent : juce::Colour (0xff2b2836);
    if (over) base = base.brighter (0.12f);
    if (down) base = base.darker (0.2f);
    g.setColour (base); g.fillRoundedRectangle (r, 5.0f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return font (std::min (15.0f, (float) h * 0.55f), true); }

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour ((b.getToggleState() ? Col::bg : Col::text).withAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 1);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (14.0f)); l->setMinimumHorizontalScale (0.7f); l->setBorderSize ({ 0, 0, 0, 0 });
    for (int id : { (int) juce::Label::backgroundColourId, (int) juce::Label::outlineColourId }) l->setColour (id, juce::Colours::transparentBlack);
    return l;
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    g.setColour (Col::well); g.fillRoundedRectangle (0, 0, (float) w, (float) h, 5.0f);
    g.setColour (b.isMouseOver (true) ? Col::dim : Col::line); g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 5.0f, 1.0f);
    juce::Path p; const float x = (float) w - 11, y = (float) h * 0.5f; p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour (Col::dim); g.fillPath (p);
}
void LookAndFeel::positionComboBoxText (juce::ComboBox& b, juce::Label& l) { l.setBounds (4, 1, b.getWidth() - 20, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); l.setMinimumHorizontalScale (0.75f); }

// ============================================================ control

void Control::TypeSlider::mouseDown (const juce::MouseEvent& e)
{
    if ((e.mods.isAltDown() || e.mods.isCommandDown()) && prm != nullptr) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); return; }
    juce::Slider::mouseDown (e);
}

Control::Control (AarpyProcessor& p, const juce::String& id, const juce::String& t, Kind k, juce::Colour col) : paramID (id), kind (k), prm (p.apvts.getParameter (id)), title (t)
{
    jassert (prm != nullptr);
    if (kind == Kind::Knob)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 17);
        slider.setMouseDragSensitivity (200);
        slider.setColour (juce::Slider::rotarySliderFillColourId, col);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.prm = prm;
        addAndMakeVisible (slider);
        sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
    }
    else if (kind == Kind::Menu)
    {
        box.addItemList (prm->getAllValueStrings(), 1);
        addAndMakeVisible (box);
        cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, box);
    }
    else
    {
        const auto names = prm->getAllValueStrings();
        for (int i = 0; i < (kind == Kind::Row ? names.size() : 1); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (kind == Kind::Row ? names[i].toUpperCase() : juce::String ("OFF")));
            b->setColour (juce::TextButton::buttonOnColourId, col);
            b->onClick = [this, i] { choose (i); };
            addAndMakeVisible (b);
        }
        pAtt = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) { showChoice (v); });
        pAtt->sendInitialUpdate();
    }
    for (auto* c : parts()) c->setHelpText (helpFor (id));
}

void Control::choose (int i) { if (kind == Kind::Toggle) i = prm->getValue() > 0.5f ? 0 : 1; pAtt->setValueAsCompleteGesture ((float) i); }
void Control::showChoice (float v)
{
    const int sel = juce::roundToInt (v);
    if (kind == Kind::Row) for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == sel, juce::dontSendNotification);
    else { buttons[0]->setToggleState (sel == 1, juce::dontSendNotification); buttons[0]->setButtonText (sel == 1 ? "ON" : "OFF"); }
}
std::vector<juce::Component*> Control::parts()
{
    if (kind == Kind::Knob) return { &slider };
    if (kind == Kind::Menu) return { &box };
    std::vector<juce::Component*> v; for (auto* b : buttons) v.push_back (b); return v;
}
void Control::resized()
{
    auto r = getLocalBounds(); r.removeFromTop (18);
    if (kind == Kind::Knob) { slider.setBounds (r); return; }
    r = r.reduced (3, 0).withHeight (28).translated (0, 14);
    if (kind == Kind::Menu) { box.setBounds (r); return; }
    const int n = buttons.size(), w = r.getWidth() / n;
    for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (n > 1 ? 1 : 4, 0));
}
void Control::paint (juce::Graphics& g)
{
    g.setColour (Col::dim); g.setFont (font (13.0f));
    g.drawFittedText (title, getLocalBounds().removeFromTop (18), juce::Justification::centred, 1, 0.75f);
}

void UndoArrowButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff2b2836).brighter (down ? 0.25f : over ? 0.12f : 0.0f)); g.fillRoundedRectangle (r, 5.0f);
    const float cx = r.getCentreX(), cy = r.getCentreY(), u = r.getHeight() * 0.07f;
    juce::Path p, head;
    p.startNewSubPath (cx - 3.2f * u, cy - 1.6f * u); p.lineTo (cx + 1.2f * u, cy - 1.6f * u);
    p.addCentredArc (cx + 1.2f * u, cy + 0.4f * u, 2.0f * u, 2.0f * u, 0.0f, 0.0f, juce::MathConstants<float>::pi, false);
    p.lineTo (cx - 1.0f * u, cy + 2.4f * u);
    head.addTriangle (cx - 4.6f * u, cy - 1.6f * u, cx - 2.6f * u, cy - 3.3f * u, cx - 2.6f * u, cy + 0.1f * u);
    if (isRedo) { const auto flip = juce::AffineTransform::scale (-1.0f, 1.0f, cx, cy); p.applyTransform (flip); head.applyTransform (flip); }
    g.setColour (isEnabled() ? Col::text : Col::text.withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.fillPath (head);
}

void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat(); g.setColour (Col::dim); g.setFont (font (12.0f)); g.drawText (label, r.removeFromLeft (28), juce::Justification::centredLeft);
    r = r.withSizeKeepingCentre (r.getWidth(), 8); g.setColour (Col::well); g.fillRoundedRectangle (r, 4);
    const float db = v > 1.0e-5f ? 20.0f * std::log10 (v) : -100.0f, t = juce::jlimit (0.0f, 1.0f, (db + 48) / 54);
    g.setColour (db > 0 ? Col::coral : Col::mint); if (t > 0.01f) g.fillRoundedRectangle (r.withWidth (r.getWidth() * t), 4);
}

// ============================================================ steps

StepView::StepView (AarpyProcessor& p) : proc (p) {}
StepView::~StepView() { endEdit(); }

int StepView::shownSteps() const { return std::max (proc.getParam ("last"), proc.getParam ("first")) > 16.5f ? 32 : 16; }
juce::Rectangle<float> StepView::cell (int i) const
{
    const auto r = getLocalBounds().toFloat().reduced (10, 0).withTrimmedTop (12).withTrimmedBottom (22);
    const float w = r.getWidth() / (float) shownSteps();
    return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
}

juce::String StepView::describe (int s) const
{
    const auto& L = lanes()[(size_t) lane]; const float v = laneValue (lane, s);
    if (lane == LVal)
    {
        const auto p = proc.currentParams();
        if (p.source == Source::Hits) return "hit at " + juce::String (juce::roundToInt (v)) + "% of the bar";
        const float semi = p.loSemi + (p.hiSemi - p.loSemi) * v * 0.01f;
        return (semi > 0 ? "+" : "") + juce::String (semi, 1) + " st";
    }
    if (lane == LGlide || lane == LReverse) return v > 0.5f ? "on" : "off";
    if (lane == LRatchet) return juce::String (juce::roundToInt (v)) + "x";
    return (L.min < 0 && v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + "%";
}

void StepView::tick()
{
    const int h = proc.hitCount.load();
    if (h != lastHits) { lastHits = h; trail.insert (trail.begin(), { proc.playStep.load(), 0.0f }); if (trail.size() > 7) trail.pop_back(); }
    for (auto& t : trail) t.age += 0.045f;
    while (! trail.empty() && trail.back().age > 1) trail.pop_back();
    repaint();
}

void StepView::paint (juce::Graphics& g)
{
    g.setColour (Col::well); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    const auto prm = proc.currentParams(); const auto& L = lanes()[(size_t) lane];
    const int n = shownSteps(), loop = proc.loopIndex.load(); const bool bip = L.min < 0, onOff = lane == LGlide || lane == LReverse;
    const auto full = cell (0).withRight (cell (n - 1).getRight());
    g.setColour (Col::line.withAlpha (0.5f));
    for (int i = 1; i < 4; ++i) g.fillRect (full.getX(), full.getY() + full.getHeight() * (float) i / 4, full.getWidth(), 1.0f);
    for (int i = 0; i < n; i += 4) if (i > 0) g.fillRect (cell (i).getX() - 0.5f, full.getY(), 1.0f, full.getHeight());

    const int playing = ! trail.empty() ? trail.front().step : -1; const float glow = ! trail.empty() ? 1 - trail.front().age : 0;
    for (int i = 0; i < n; ++i)
    {
        const auto c = cell (i).reduced (n > 16 ? 1.5f : 3.0f, 0); const bool in = i >= prm.seq.first && i <= prm.seq.last;
        const float a = in ? 1.0f : 0.25f, v = laneValue (lane, i), t = (v - L.min) / (L.max - L.min);
        auto col = Col::sun.interpolatedWith (Col::coral, (float) i / (float) std::max (1, n - 1));
        if (lane == LRange) col = Col::violet; else if (lane == LFilt) col = Col::sky; else if (lane == LPan) col = Col::mint; else if (lane != LVal) col = Col::sun;
        if (i == playing) col = col.interpolatedWith (juce::Colours::white, juce::jlimit (0.0f, 1.0f, glow));
        if (lane == LVal || lane == LRange)
        {
            const float val = laneValue (LVal, i) * 0.01f, rng = laneValue (LRange, i) * 0.01f, H = c.getHeight();
            const float topV = std::min (1.0f, val + rng);
            if (rng > 0.004f) { g.setColour (Col::violet.withAlpha (0.35f * a)); g.fillRoundedRectangle (c.withTop (c.getBottom() - H * topV).withBottom (c.getBottom() - H * val), 3); }
            auto bar = c.withTop (c.getBottom() - std::max (3.0f, H * val));
            g.setColour ((lane == LVal ? col : col.withAlpha (0.5f)).withMultipliedAlpha (a * (prm.seq.step[i].vel > 0.01f ? 1.0f : 0.35f))); g.fillRoundedRectangle (bar, 3);
            if (prm.seq.mutate > 0 && in) { const float m = Seq::mutated (prm.seq, i, loop); if (std::abs (m - val) > 0.005f) { g.setColour (Col::mint); g.fillRect (c.withY (c.getBottom() - H * m - 1.5f).withHeight (3.0f)); } }
        }
        else if (onOff) { g.setColour (v > 0.5f ? col.withMultipliedAlpha (a) : Col::line.withMultipliedAlpha (a)); g.fillRoundedRectangle (c.withSizeKeepingCentre (c.getWidth(), std::min (c.getHeight(), 60.0f)), 4); }
        else if (bip)
        {
            const float mid = c.getCentreY(), y = c.getBottom() - c.getHeight() * t; g.setColour (col.withMultipliedAlpha (a));
            g.fillRoundedRectangle (c.withTop (std::min (y, mid) - 1.5f).withBottom (std::max (y, mid) + 1.5f), 3);
        }
        else if (lane == LRatchet)
        {
            const int k = juce::roundToInt (v); const float hgt = c.getHeight() / 8; g.setColour (col.withMultipliedAlpha (a));
            for (int j = 0; j < k; ++j) g.fillRoundedRectangle (c.withTop (c.getBottom() - hgt * (float) (j + 1) + 2).withHeight (hgt - 4), 3);
        }
        else { g.setColour (col.withMultipliedAlpha (a)); g.fillRoundedRectangle (c.withTop (c.getBottom() - std::max (3.0f, c.getHeight() * t)), 3); }

        g.setColour (i == playing ? Col::text : Col::dim.withAlpha (a)); g.setFont (font (12.0f, i == playing));
        g.drawText (juce::String (i + 1), cell (i).withY (c.getBottom() + 3).withHeight (16), juce::Justification::centred);
    }

    // the route: an arc for each of the last few jumps
    for (size_t k = 0; k + 1 < trail.size(); ++k)
    {
        const int to = trail[k].step, from = trail[k + 1].step;
        if (to == from || to >= n || from >= n || to < 0 || from < 0) continue;
        auto top = [&] (int s) { return juce::Point<float> (cell (s).getCentreX(), full.getBottom() - full.getHeight() * std::max (0.02f, lane == LVal ? laneValue (LVal, s) * 0.01f : 0.5f)); };
        const auto a = top (from), b = top (to); juce::Path p; p.startNewSubPath (a);
        p.quadraticTo ((a.x + b.x) * 0.5f, std::max (full.getY() - 8, std::min (a.y, b.y) - 20 - std::abs (a.x - b.x) * 0.18f), b.x, b.y);
        g.setColour (Col::text.withAlpha (0.75f * juce::jlimit (0.0f, 1.0f, 1 - trail[k].age))); g.strokePath (p, juce::PathStrokeType (1.6f));
        if (k == 0) g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre (b));
    }

    if (hover >= 0 && hover < n)
    {
        const auto t = describe (hover); const float w = std::max (56.0f, (float) t.length() * 8.0f + 12);
        auto box = juce::Rectangle<float> (w, 22).withCentre ({ cell (hover).getCentreX(), 24 }); box.setX (juce::jlimit (4.0f, (float) getWidth() - w - 4, box.getX()));
        g.setColour (juce::Colour (0xff3a3549)); g.fillRoundedRectangle (box, 5); g.setColour (Col::text); g.setFont (font (14.0f)); g.drawText (t, box, juce::Justification::centred);
    }
}

void StepView::write (int l, int step, float v)
{
    auto* prm = proc.apvts.getParameter (AarpyProcessor::stepId (l, step));
    if (prm == nullptr) return;
    if (std::find (held.begin(), held.end(), prm) == held.end()) { prm->beginChangeGesture(); held.push_back (prm); }
    const float n = prm->convertTo0to1 (juce::jlimit (lanes()[(size_t) l].min, lanes()[(size_t) l].max, v));
    if (std::abs (n - prm->getValue()) > 1.0e-6f) prm->setValueNotifyingHost (n);
}
void StepView::endEdit() { for (auto* p : held) p->endChangeGesture(); held.clear(); lastStep = -1; }

void StepView::edit (juce::Point<float> pos)
{
    const auto c0 = cell (0); const int n = shownSteps(), step = juce::jlimit (0, n - 1, (int) std::floor ((pos.x - c0.getX()) / c0.getWidth()));
    const int l = ranging ? (int) LRange : lane; const auto& L = lanes()[(size_t) l];
    float t = juce::jlimit (0.0f, 1.0f, (c0.getBottom() - pos.y) / c0.getHeight()), v = L.min + t * (L.max - L.min);
    if (erasing) v = L.def;
    else if (l == LGlide || l == LReverse) v = paintV;
    else if (l == LRatchet) v = (float) juce::jlimit (1, 8, (int) std::ceil (t * 8));
    else if (l == LRange) v = std::max (0.0f, v - laneValue (LVal, step));
    else if (L.min < 0 && std::abs (v) < 6) v = 0;
    if (lastStep < 0) { lastStep = step; lastV = v; }
    const int d = step > lastStep ? 1 : -1, span = std::abs (step - lastStep);
    for (int k = 0; k <= span; ++k) { const float f = span == 0 ? 1.0f : (float) k / (float) span; write (l, lastStep + k * d, l == LRange || L.max < 9 ? v : lastV + (v - lastV) * f); }
    lastStep = step; lastV = v; hover = step; repaint();
}
void StepView::mouseDown (const juce::MouseEvent& e)
{
    endEdit(); erasing = e.mods.isPopupMenu() || e.mods.isAltDown(); ranging = lane == LVal && e.mods.isCommandDown() && ! erasing;
    if (lane == LGlide || lane == LReverse) { const auto c0 = cell (0); paintV = laneValue (lane, juce::jlimit (0, shownSteps() - 1, (int) ((e.position.x - c0.getX()) / c0.getWidth()))) > 0.5f ? 0.0f : 1.0f; }
    edit (e.position);
}
void StepView::mouseDrag (const juce::MouseEvent& e) { edit (e.position); }
void StepView::mouseUp (const juce::MouseEvent&) { endEdit(); }
void StepView::mouseMove (const juce::MouseEvent& e) { const auto c0 = cell (0); hover = juce::jlimit (0, shownSteps() - 1, (int) ((e.position.x - c0.getX()) / c0.getWidth())); }

// ============================================================ window bar

void WindowBar::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); const float w = r.getWidth() / kMaxSteps;
    const auto p = proc.currentParams(); const int f = p.seq.first, l = p.seq.last;
    g.setColour (Col::well); g.fillRoundedRectangle (r, 5);
    const auto b = juce::Rectangle<float> (w * (float) f, 0, w * (float) (l - f + 1), r.getHeight()).reduced (1);
    g.setColour (juce::Colour (0xff4a4460)); g.fillRoundedRectangle (b, 5);
    g.setColour (Col::text); g.fillRoundedRectangle (b.withWidth (4).translated (4, 0).reduced (0, 5), 2); g.fillRoundedRectangle (b.withLeft (b.getRight() - 4).translated (-4, 0).reduced (0, 5), 2);
    g.setFont (font (13.0f)); g.drawFittedText ("Steps " + juce::String (f + 1) + " to " + juce::String (l + 1), (b.getWidth() > 130 ? b : r).toNearestInt(), juce::Justification::centred, 1);
}
void WindowBar::set (const char* id, int v) { auto* prm = proc.apvts.getParameter (id); const float n = prm->convertTo0to1 ((float) v); if (std::abs (n - prm->getValue()) > 1.0e-6f) prm->setValueNotifyingHost (n); }
void WindowBar::finish() { if (active) { proc.apvts.getParameter ("first")->endChangeGesture(); proc.apvts.getParameter ("last")->endChangeGesture(); active = false; } }
void WindowBar::mouseDown (const juce::MouseEvent& e)
{
    finish(); active = true; proc.apvts.getParameter ("first")->beginChangeGesture(); proc.apvts.getParameter ("last")->beginChangeGesture();
    const auto p = proc.currentParams(); f0 = p.seq.first + 1; l0 = p.seq.last + 1; const float w = (float) getWidth() / kMaxSteps, x = e.position.x;
    const float df = std::abs (x - w * (float) (f0 - 1)), dl = std::abs (x - w * (float) l0), reach = std::max (14.0f, std::min (w * 0.8f, w * (float) (l0 - f0 + 1) * 0.35f));
    mode = std::min (df, dl) < reach ? (df < dl ? 1 : 2) : x < w * (float) (f0 - 1) ? 1 : x > w * (float) l0 ? 2 : 3;
    grab = (int) (x / w); mouseDrag (e);
}
void WindowBar::mouseDrag (const juce::MouseEvent& e)
{
    const float w = (float) getWidth() / kMaxSteps;
    if (mode == 1) set ("first", juce::jlimit (1, l0, juce::roundToInt (e.position.x / w) + 1));
    else if (mode == 2) set ("last", juce::jlimit (f0, kMaxSteps, juce::roundToInt (e.position.x / w)));
    else { const int d = juce::jlimit (1 - f0, kMaxSteps - l0, (int) std::floor (e.position.x / w) - grab); set ("first", f0 + d); set ("last", l0 + d); }
    if (auto* p = getParentComponent()) p->repaint();
}

// ============================================================ content

Control* Content::add (const juce::String& id, const juce::String& title, Control::Kind k, juce::Colour c) { auto* x = controls.add (new Control (proc, id, title, k, c)); addAndMakeVisible (x); return x; }

Content::Content (AarpyProcessor& p) : steps (p), window (p), proc (p)
{
    setLookAndFeel (&lnf);
    using K = Control::Kind;
    struct Item { const char* id; const char* title; K k; int col, row, span; };
    auto panel = [this] (const char* title, juce::Rectangle<int> r, juce::Colour c, std::initializer_list<Item> items) {
        panels.push_back ({ title, r, c });
        for (auto& i : items) add (i.id, i.title, i.k, c)->setBounds (r.getX() + 8 + i.col * 74, r.getY() + 28 + i.row * 90, 74 * i.span, 88);
    };
    const int y1 = 436, y2 = 654, h = 210;
    panel ("TIMING", { 16, y1, 312, h }, Col::sun, { { "rate", "Rate", K::Menu, 0, 0, 1 }, { "order", "Order", K::Menu, 1, 0, 2 }, { "trig", "Restart Now", K::Toggle, 3, 0, 1 },
        { "swing", "Swing", K::Knob, 0, 1, 1 }, { "skip", "Skip", K::Knob, 1, 1, 1 }, { "reset", "Restart Every", K::Menu, 2, 1, 2 } });
    panel ("FEEDBACK", { 336, y1, 460, h }, Col::coral, { { "rateFb", "Rate", K::Knob, 0, 0, 1 }, { "rateBal", "Balance", K::Knob, 1, 0, 1 }, { "slowest", "Slowest", K::Knob, 2, 0, 1 }, { "fastest", "Fastest", K::Knob, 3, 0, 1 }, { "grid", "Stay on Grid", K::Toggle, 4, 0, 1 },
        { "skipFb", "Skip", K::Knob, 0, 1, 1 }, { "stepFb", "Ricochet", K::Knob, 1, 1, 1 }, { "bounces", "Bounces", K::Knob, 2, 1, 1 }, { "follow", "Sound Steers", K::Menu, 3, 1, 2 }, { "followAmt", "Steer Amount", K::Knob, 5, 1, 1 } });
    panel ("CHANGE", { 804, y1, 460, h }, Col::mint, { { "mutate", "Mutate", K::Knob, 0, 0, 1 }, { "variation", "Variation", K::Knob, 1, 0, 1 }, { "evolve", "Evolve", K::Toggle, 2, 0, 1 }, { "climb", "Climb", K::Knob, 4, 0, 1 }, { "climbLen", "Climb Loops", K::Knob, 5, 0, 1 },
        { "velLen", "Level Length", K::Knob, 0, 1, 1 }, { "fltLen", "Filter Length", K::Knob, 1, 1, 1 }, { "panLen", "Pan Length", K::Knob, 2, 1, 1 } });
    panel ("SOUND", { 16, y2, 616, h }, Col::violet, { { "source", "Source", K::Row, 0, 0, 3 }, { "low", "Low", K::Knob, 3, 0, 1 }, { "high", "High", K::Knob, 4, 0, 1 }, { "scale", "Scale", K::Menu, 5, 0, 2 }, { "tune", "Tune", K::Knob, 7, 0, 1 },
        { "gate", "Gate", K::Knob, 0, 1, 1 }, { "attack", "Attack", K::Knob, 1, 1, 1 }, { "release", "Release", K::Knob, 2, 1, 1 }, { "roll", "Roll Pitch", K::Knob, 3, 1, 1 }, { "width", "Width", K::Knob, 4, 1, 1 }, { "retrig", "Follow Attacks", K::Toggle, 5, 1, 2 } });
    panel ("TONE", { 640, y2, 624, h }, Col::sky, { { "drive", "Drive", K::Knob, 0, 0, 1 }, { "cutoff", "Cutoff", K::Knob, 1, 0, 1 }, { "reso", "Resonance", K::Knob, 2, 0, 1 }, { "filtFol", "Value to Filter", K::Knob, 3, 0, 1 }, { "smooth", "Smooth", K::Knob, 4, 0, 1 }, { "jitter", "Jitter", K::Knob, 5, 0, 1 },
        { "dlyMix", "Echo", K::Knob, 0, 1, 1 }, { "dlyTime", "Echo Time", K::Menu, 1, 1, 1 }, { "dlyFb", "Echo Repeats", K::Knob, 2, 1, 1 }, { "mix", "Mix", K::Knob, 6, 1, 1 }, { "out", "Output", K::Knob, 7, 1, 1 } });

    for (int i = 0; i < kLanes; ++i)
    {
        auto* b = laneTabs.add (new juce::TextButton (juce::String (lanes()[(size_t) i].name).toUpperCase()));
        b->setColour (juce::TextButton::buttonOnColourId, Col::sun); b->setHelpText (lanes()[(size_t) i].help); b->onClick = [this, i] { selectLane (i); };
        addAndMakeVisible (b);
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &logo, &prev, &next, &presetBtn, &help, &bypass, &keep, &random, &clear, &shapes, &undoBtn, &redoBtn, &steps, &window, &inMeter, &outMeter }) addAndMakeVisible (c);
    bypass.setClickingTogglesState (true); bypass.setColour (juce::TextButton::buttonOnColourId, Col::coral);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", bypass);
    help.setClickingTogglesState (true); help.setColour (juce::TextButton::buttonOnColourId, Col::sun);
    logo.onClick = [this] { showSettingsMenu(); }; presetBtn.onClick = [this] { showPresetMenu(); };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    help.onClick = [this] { setHelp (help.getToggleState()); };
    keep.onClick = [this] { proc.keepVariation(); }; random.onClick = [this] { randomLane(); }; clear.onClick = [this] { clearLane(); }; shapes.onClick = [this] { showShapeMenu(); };
    undoBtn.onClick = [this] { proc.undo(); }; redoBtn.onClick = [this] { proc.redo(); };
    const std::pair<juce::Component*, const char*> h1[] = { { &logo, "logo" }, { &prev, "preset" }, { &next, "preset" }, { &presetBtn, "preset" }, { &help, "help" }, { &bypass, "bypass" }, { &keep, "keep" }, { &random, "random" }, { &clear, "clear" }, { &shapes, "shapes" }, { &undoBtn, "undo" }, { &redoBtn, "redo" }, { &window, "window" } };
    for (auto& x : h1) x.first->setHelpText (helpFor (x.second));
    inMeter.label = "IN"; outMeter.label = "OUT";
    addMouseListener (this, true); // any press marks the next change as the user's, for undo
    selectLane (0);
    setHelp (GlobalSettings::get().getBool ("helpOn", true));
    setSize (W, H);
    startTimerHz (30);
}
Content::~Content() { stopTimer(); removeMouseListener (this); tips.reset(); setLookAndFeel (nullptr); }

void Content::resized()
{
    auto top = juce::Rectangle<int> (16, 10, W - 32, 34);
    logo.setBounds (top.removeFromLeft (92)); top.removeFromLeft (16);
    prev.setBounds (top.removeFromLeft (32)); top.removeFromLeft (4); presetBtn.setBounds (top.removeFromLeft (330)); top.removeFromLeft (4); next.setBounds (top.removeFromLeft (32));
    top.removeFromLeft (16); undoBtn.setBounds (top.removeFromLeft (38)); top.removeFromLeft (4); redoBtn.setBounds (top.removeFromLeft (38));
    help.setBounds (top.removeFromRight (34)); top.removeFromRight (8); bypass.setBounds (top.removeFromRight (90)); top.removeFromRight (20);
    auto m = top.removeFromRight (240); inMeter.setBounds (m.removeFromTop (17)); outMeter.setBounds (m);
    auto tabs = juce::Rectangle<int> (16, 54, W - 32, 30);
    for (auto* b : laneTabs) { b->setBounds (tabs.removeFromLeft (88)); tabs.removeFromLeft (4); }
    shapes.setBounds (tabs.removeFromRight (104)); tabs.removeFromRight (4); clear.setBounds (tabs.removeFromRight (84)); tabs.removeFromRight (4); random.setBounds (tabs.removeFromRight (100));
    steps.setBounds (16, 90, W - 32, 308);
    window.setBounds (16, 404, W - 32, 24);
    keep.setBounds (804 + 8 + 3 * 74 + 6, 436 + 28 + 32, 62, 28);
}

void Content::paint (juce::Graphics& g)
{
    g.fillAll (Col::bg);
    for (auto& p : panels)
    {
        g.setColour (Col::panel); g.fillRoundedRectangle (p.r.toFloat(), 8);
        g.setColour (p.c); g.setFont (font (14.0f, true)); g.drawText (p.title, p.r.reduced (14, 7).removeFromTop (18), juce::Justification::centredLeft);
    }
}
void Content::paintOverChildren (juce::Graphics& g)
{
    if (! dragHover) return;
    g.setColour (Col::bg.withAlpha (0.8f)); g.fillAll();
    juce::Path p, d; p.addRoundedRectangle (getLocalBounds().toFloat().reduced (20), 12); const float dash[] = { 12, 8 }; juce::PathStrokeType (3).createDashedStroke (d, p, dash, 2);
    g.setColour (Col::sun); g.fillPath (d); g.setFont (font (28.0f, true)); g.drawText ("Drop preset files to import them", getLocalBounds(), juce::Justification::centred);
}

void Content::selectLane (int i)
{
    steps.setLane (i); for (int k = 0; k < laneTabs.size(); ++k) laneTabs[k]->setToggleState (k == i, juce::dontSendNotification);
    steps.setHelpText (juce::String (lanes()[(size_t) i].help) + " Drag to draw, right-click to reset a step." + (i == 0 ? " Hold Ctrl and drag to set its random range." : ""));
    steps.setTooltip (tips != nullptr ? steps.getHelpText() : juce::String());
}

void Content::setHelp (bool on)
{
    help.setToggleState (on, juce::dontSendNotification);
    if (GlobalSettings::get().getBool ("helpOn", true) != on) GlobalSettings::get().set ("helpOn", on);
    if (on && tips == nullptr) { tips = std::make_unique<juce::TooltipWindow> (this, 600); tips->setLookAndFeel (&lnf); }
    if (! on) tips.reset();
    std::function<void (juce::Component*)> apply = [&] (juce::Component* c) {
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (c); tc != nullptr && c->getHelpText().isNotEmpty()) tc->setTooltip (on ? c->getHelpText() : juce::String());
        for (auto* ch : c->getChildren()) apply (ch); };
    for (auto* c : getChildren()) apply (c);
}

std::vector<juce::Button*> Content::getButtons() { std::vector<juce::Button*> v { &logo, &prev, &next, &presetBtn, &help, &bypass, &keep, &random, &clear, &shapes, &undoBtn, &redoBtn }; for (auto* b : laneTabs) v.push_back (b); return v; }
Control* Content::find (const juce::String& id) { for (auto* c : controls) if (c->paramID == id) return c; return nullptr; }

void Content::timerCallback()
{
    steps.tick(); window.repaint();
    auto feed = [] (Meter& m, std::atomic<float>& src) { m.v = std::max (src.exchange (0), m.v * 0.86f); m.repaint(); };
    feed (inMeter, proc.inPeak); feed (outMeter, proc.outPeak);
    undoBtn.setEnabled (proc.canUndo()); redoBtn.setEnabled (proc.canRedo()); keep.setEnabled (proc.getParam ("evolve") > 0.5f);
    const auto t = juce::Time::getMillisecondCounter() < flashUntil ? flashText : proc.getPresetName();
    if (presetBtn.getButtonText() != t) presetBtn.setButtonText (t);
}

// ------------------------------------------------------------ lane tools

void Content::randomLane()
{
    proc.noteUserActivity(); auto& r = juce::Random::getSystemRandom(); const int l = steps.getLane(); const auto& L = lanes()[(size_t) l]; const auto p = proc.currentParams();
    for (int i = p.seq.first; i <= p.seq.last; ++i)
    {
        float v = L.min + r.nextFloat() * (L.max - L.min);
        if (l == LRange) v = r.nextFloat() < 0.5f ? 0 : v * 0.5f; else if (l == LVel) v = 40 + r.nextFloat() * 60; else if (l == LChance) v = r.nextFloat() < 0.6f ? 100 : 30 + r.nextFloat() * 60;
        else if (l == LRatchet) v = r.nextFloat() < 0.75f ? 1.0f : (float) (2 + r.nextInt (3)); else if (l == LGlide || l == LReverse) v = r.nextFloat() < 0.25f ? 1.0f : 0.0f;
        proc.setParam (AarpyProcessor::stepId (l, i), v);
    }
}
void Content::clearLane()
{
    proc.noteUserActivity(); const int l = steps.getLane();
    for (int i = 0; i < kMaxSteps; ++i) proc.setParam (AarpyProcessor::stepId (l, i), l == LVal ? defaultValues()[i & 15] : lanes()[(size_t) l].def);
}

void Content::showShapeMenu()
{
    juce::PopupMenu m; m.addSectionHeader ("Direction (Value lane)");
    const char* s[] = { "Up", "Down", "Up and down", "Zigzag", "Outside in", "Flat" }; for (int i = 0; i < 6; ++i) m.addItem (1 + i, s[i]);
    juce::PopupMenu e; for (int k = 2; k <= 13; ++k) e.addItem (100 + k, juce::String (k) + " hits"); e.addItem (100, "All steps on");
    m.addSeparator(); m.addSubMenu ("Spread hits evenly (Level lane)", e);
    m.addSectionHeader ("Move everything"); m.addItem (20, "Shift left"); m.addItem (21, "Shift right"); m.addItem (22, "Flip left to right"); m.addItem (23, "Copy steps 1-16 to 17-32");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&shapes), [sp = juce::Component::SafePointer<Content> (this)] (int r) { if (sp != nullptr && r > 0) sp->applyShape (r); });
}
void Content::applyShape (int r)
{
    proc.noteUserActivity(); const auto p = proc.currentParams(); const int f = p.seq.first, n = p.seq.last - f + 1;
    auto id = [] (int l, int s) { return AarpyProcessor::stepId (l, s); };
    if (r >= 1 && r <= 6)
        for (int i = 0; i < n; ++i)
        {
            const float t = n > 1 ? (float) i / (float) (n - 1) : 0; const float k = n > 1 ? (float) (i / 2) / (float) (n - 1) : 0;
            const float v = r == 1 ? t : r == 2 ? 1 - t : r == 3 ? 1 - std::abs (2 * t - 1) : r == 4 ? (i & 1 ? std::min (1.0f, t + 0.35f) : std::max (0.0f, t - 0.15f)) : r == 5 ? (i & 1 ? 1 - k : k) : 0;
            proc.setParam (id (LVal, f + i), v * 100);
        }
    else if (r >= 100) { const int k = std::min (n, r - 100); for (int i = 0; i < n; ++i) proc.setParam (id (LVel, f + i), r == 100 || (i * k) % n < k ? 100.0f : 0.0f); }
    else
        for (int l = 0; l < kLanes; ++l)
        {
            std::array<float, kMaxSteps> v {}; for (int i = 0; i < kMaxSteps; ++i) v[(size_t) i] = proc.getParam (id (l, i));
            if (r == 23) { for (int i = 0; i < 16; ++i) proc.setParam (id (l, i + 16), v[(size_t) i]); continue; }
            for (int i = 0; i < n; ++i) { const int src = r == 20 ? (i + 1) % n : r == 21 ? (i + n - 1) % n : n - 1 - i; proc.setParam (id (l, f + i), v[(size_t) (f + src)]); }
        }
}

// ------------------------------------------------------------ menus and presets

void Content::flash (const juce::String& t) { flashText = t; flashUntil = juce::Time::getMillisecondCounter() + 3500; }

void Content::showSettingsMenu()
{
    juce::PopupMenu m; m.addItem (1, "Help tips on hover", true, tips != nullptr); m.addSeparator(); m.addItem (2, "Save current size as default"); m.addItem (3, "Reset size");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&logo), [sp = juce::Component::SafePointer<Content> (this)] (int r) { if (sp != nullptr) sp->handleSettings (r); });
}
void Content::handleSettings (int r)
{
    if (r == 1) setHelp (tips == nullptr);
    else if (r == 2) { if (auto* ed = findParentComponentOfClass<AarpyEditor>()) GlobalSettings::get().set ("defaultScale", ed->getScale()); }
    else if (r == 3) { GlobalSettings::get().set ("defaultScale", 0.85); if (onSizeRequest) onSizeRequest(); }
}
void Content::refreshUserPresets()
{
    userPresets.clear(); const auto dir = GlobalSettings::presetFolder();
    if (dir.isDirectory()) for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.aarpypreset")) userPresets.add (f);
    std::sort (userPresets.begin(), userPresets.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
}
void Content::showPresetMenu()
{
    refreshUserPresets(); juce::PopupMenu m; const auto& fp = factoryPresets(); juce::StringArray styles; for (auto& p : fp) styles.addIfNotAlreadyThere (p.style);
    const auto cur = proc.getPresetName();
    for (auto& st : styles) { juce::PopupMenu sub; for (int i = 0; i < (int) fp.size(); ++i) if (st == fp[(size_t) i].style) sub.addItem (1000 + i, fp[(size_t) i].name, true, cur == fp[(size_t) i].name); m.addSubMenu (st, sub); }
    juce::PopupMenu user; for (int i = 0; i < userPresets.size(); ++i) { const auto n = userPresets[i].getFileNameWithoutExtension(); user.addItem (2000 + i, n, true, cur == n); }
    if (userPresets.isEmpty()) user.addItem (-1, "(none saved yet)", false);
    m.addSubMenu ("User", user); m.addSeparator();
    m.addItem (3001, "Save preset..."); m.addItem (3002, "Import presets..."); m.addItem (3003, "Export current preset..."); m.addItem (3004, "Show presets folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn), [sp = juce::Component::SafePointer<Content> (this)] (int r) { if (sp != nullptr) sp->handlePreset (r); });
}
void Content::handlePreset (int r)
{
    if (r >= 1000 && r < 2000) { proc.loadFactoryPreset (r - 1000); presetIndex = r - 1000; }
    else if (r >= 2000 && r < 3000 && r - 2000 < userPresets.size()) { proc.loadUserPreset (userPresets[r - 2000]); presetIndex = (int) factoryPresets().size() + r - 2000; }
    else if (r == 3001) askSavePreset();
    else if (r == 3002) chooseImport();
    else if (r == 3003) chooseExport();
    else if (r == 3004 && fileDialogsEnabled) { GlobalSettings::presetFolder().createDirectory(); GlobalSettings::presetFolder().startAsProcess(); }
}
void Content::stepPreset (int d)
{
    refreshUserPresets(); const int nf = (int) factoryPresets().size(), total = nf + userPresets.size();
    presetIndex = ((presetIndex + d) % total + total) % total;
    if (presetIndex < nf) proc.loadFactoryPreset (presetIndex); else proc.loadUserPreset (userPresets[presetIndex - nf]);
}
void Content::askSavePreset()
{
    saveDialog = std::make_unique<juce::AlertWindow> ("Save preset", "Name for this preset:", juce::MessageBoxIconType::NoIcon, this);
    saveDialog->setLookAndFeel (&lnf); saveDialog->addTextEditor ("name", proc.getPresetName());
    saveDialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); saveDialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<Content> (this)] (int r) { if (sp != nullptr) sp->finishSave (r); }), false);
}
void Content::finishSave (int r)
{
    if (saveDialog == nullptr) return;
    if (r == 1) flash (proc.saveUserPreset (saveDialog->getTextEditorContents ("name")) ? "Saved" : "Could not save");
    saveDialog.reset();
}
void Content::chooseImport()
{
    if (! fileDialogsEnabled) return;
    chooser = std::make_unique<juce::FileChooser> ("Import presets", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.aarpypreset");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [sp = juce::Component::SafePointer<Content> (this)] (const juce::FileChooser& c) { if (sp != nullptr) sp->importChosen (c); });
}
void Content::importChosen (const juce::FileChooser& c) { if (! c.getResults().isEmpty()) importFiles (c.getResults()); }
void Content::chooseExport()
{
    if (! fileDialogsEnabled) return;
    chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (proc.getPresetName()) + AarpyProcessor::kExt), "*.aarpypreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [sp = juce::Component::SafePointer<Content> (this)] (const juce::FileChooser& c) { if (sp != nullptr) sp->exportChosen (c); });
}
void Content::exportChosen (const juce::FileChooser& c) { if (c.getResult() != juce::File()) flash (proc.exportPreset (c.getResult()) ? "Exported" : "Could not export"); }
bool Content::isInterestedInFileDrag (const juce::StringArray& f) { for (auto& s : f) if (juce::File (s).hasFileExtension ("aarpypreset")) return true; return false; }
void Content::filesDropped (const juce::StringArray& f, int, int) { dragHover = false; repaint(); juce::Array<juce::File> a; for (auto& s : f) a.add (juce::File (s)); importFiles (a); }
void Content::importFiles (const juce::Array<juce::File>& f)
{
    juce::StringArray bad; const int n = proc.importPresets (f, &bad);
    flash (bad.isEmpty() ? "Imported " + juce::String (n) : "Imported " + juce::String (n) + ", refused " + bad.joinIntoString (", "));
}

// ============================================================ editor

AarpyEditor::AarpyEditor (AarpyProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    using C = aarpy::ui::Content;
    float s = proc.uiScale.load(); // read before anything can resize us
    if (! (s > 0.3f && s < 3.0f)) s = (float) GlobalSettings::get().getDouble ("defaultScale", 0.85);
    scale = juce::jlimit (0.55f, 2.0f, s);
    content = std::make_unique<C> (p); addAndMakeVisible (*content);
    content->onSizeRequest = [this] { const float ns = (float) GlobalSettings::get().getDouble ("defaultScale", 0.85); setSize (juce::roundToInt (C::W * ns), juce::roundToInt (C::H * ns)); };
    constrainer.setFixedAspectRatio ((double) C::W / C::H);
    constrainer.setSizeLimits (juce::roundToInt (C::W * 0.55f), juce::roundToInt (C::H * 0.55f), C::W * 2, C::H * 2);
    setConstrainer (&constrainer); setResizable (true, true);
    setSize (juce::roundToInt (C::W * scale), juce::roundToInt (C::H * scale));
    setWantsKeyboardFocus (true); initialising = false; resized();
}
void AarpyEditor::resized()
{
    using C = aarpy::ui::Content;
    if (content == nullptr) return;
    const float s = (float) getWidth() / (float) C::W;
    content->setBounds (0, 0, C::W, C::H); content->setTransform (juce::AffineTransform::scale (s));
    if (! initialising) { scale = s; proc.uiScale.store (s); }
}
bool AarpyEditor::keyPressed (const juce::KeyPress& k)
{
    if (! k.getModifiers().isCommandDown()) return false;
    const int c = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) k.getKeyCode());
    if (c == 'Y' || (c == 'Z' && k.getModifiers().isShiftDown())) { proc.redo(); return true; }
    if (c == 'Z') { proc.undo(); return true; }
    return false;
}
