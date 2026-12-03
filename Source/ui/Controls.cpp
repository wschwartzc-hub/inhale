#include "Controls.h"

namespace inhale::ui
{
// ---------------------------------------------------------------------------------------- Knob
Knob::Knob (juce::AudioProcessorValueTreeState& state, const char* paramId, Caption c, Style s)
    : caption (std::move (c)), st (std::move (s))
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::degreesToRadians (st.a0 + 360.0f), juce::degreesToRadians (st.a1 + 360.0f), true);
    setMouseDragSensitivity (220);
    setVelocityBasedMode (false);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, *this);
    if (auto* p = state.getParameter (paramId))
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    setPopupDisplayEnabled (false, false, nullptr);
}

void Knob::place (float cx, float cy)
{
    const float halfW = st.scaleR + 30.0f, top = st.scaleR + 18.0f + (st.scaleTitle ? 20.0f : 0.0f);
    setBounds (juce::roundToInt (cx - halfW), juce::roundToInt (cy - top), juce::roundToInt (2 * halfW),
               juce::roundToInt (top + st.captionDy + 14.0f));
    centre = { cx - (float) getX(), cy - (float) getY() };
}

void Knob::paint (juce::Graphics& g)
{
    const float cx = centre.x, cy = centre.y;
    const float a = dim ? 0.32f : 1.0f;
    const int n = st.scale.isEmpty() ? 11 : st.scale.size();
    for (int i = 0; i < n; ++i)
    {
        const float ang = st.a0 + (st.a1 - st.a0) * (float) i / (float) (n - 1);
        const auto p = pol (cx, cy, st.scaleR, ang);
        const auto s = st.scale.isEmpty() ? juce::String (i) : st.scale[i];
        text (g, s, p.x, p.y, st.scaleSize, col::ink.withMultipliedAlpha (a), Anchor::middle, st.scaleTracking, st.scaleMedium, true);
    }
    if (st.scaleTitle)
        text (g, st.scaleTitle(), cx, cy + st.scaleTitleDy, 12.0f, col::ink.withMultipliedAlpha (a), Anchor::middle, 1.6f, true, true);

    const auto range = getNormalisableRange();
    const float prop = (float) range.convertTo0to1 (getValue());
    knob (g, cx, cy, st.R, st.a0 + (st.a1 - st.a0) * prop, st.lobes);
    label (g, caption(), cx, cy + st.captionDy, dim ? 0.45f : 1.0f, Anchor::middle, st.captionSize);
}

// ------------------------------------------------------------------------------------ Selector
Selector::Selector (juce::AudioProcessorValueTreeState& state, const char* paramId, Labels l, Caption c, Style s)
    : labels (std::move (l)), caption (std::move (c)), st (s)
{
    param = state.getParameter (paramId);
    att = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        index = juce::roundToInt (v);
        repaint();
    });
    att->sendInitialUpdate();
}

void Selector::place (float cx, float cy)
{
    setBounds (juce::roundToInt (cx - st.boxW / 2), juce::roundToInt (cy - st.boxTop),
               juce::roundToInt (st.boxW), juce::roundToInt (st.boxTop + st.boxBottom));
    centre = { cx - (float) getX(), cy - (float) getY() };
}

float Selector::angleOf (int i, int n) const
{
    return n <= 1 ? 0.0f : st.a0 + (st.a1 - st.a0) * (float) i / (float) (n - 1);
}

void Selector::paint (juce::Graphics& g)
{
    const auto labs = labels();
    const int n = labs.size();
    const float cx = centre.x, cy = centre.y;
    for (int i = 0; i < n; ++i)
    {
        const float a = angleOf (i, n), s = std::sin (juce::degreesToRadians (a));
        Anchor anchor;
        juce::Point<float> p;
        float nudge = 0.0f;
        if (st.three)
        {
            anchor = s < -0.3f ? Anchor::end : s > 0.3f ? Anchor::start : Anchor::middle;
            p = pol (cx, cy, anchor == Anchor::middle ? st.r + 6.0f : st.r, a);
        }
        else
        {
            anchor = s < -0.1f ? Anchor::end : s > 0.1f ? Anchor::start : Anchor::middle;
            p = pol (cx, cy, anchor == Anchor::middle ? st.r + 4.0f : st.r, a);
            nudge = std::abs (s) < 0.3f ? (s < 0 ? -4.0f : s > 0 ? 4.0f : 0.0f) : 0.0f;
        }
        const float alpha = dim ? (i == index ? 0.7f : 0.42f) : 1.0f;
        const auto c = (i == index ? col::inkHi : col::ink).withMultipliedAlpha (alpha);
        text (g, labs[i], p.x + nudge, p.y, st.size, c, anchor, st.tracking, true, true);
    }
    lever (g, cx, cy, angleOf (index, n), st.L, st.w);
    if (caption) label (g, caption(), cx, cy + st.captionDy, dim ? 0.45f : 1.0f);
}

void Selector::choose (int i)
{
    const int n = labels().size();
    i = juce::jlimit (0, n - 1, i);
    if (i == index) return;
    if (onChoose) { onChoose (i); return; }
    att->setValueAsCompleteGesture ((float) i);
}

void Selector::mouseDown (const juce::MouseEvent& e)
{
    dragStartIndex = index;
    const auto d = e.position - centre;
    if (d.getDistanceFromOrigin() < st.w * 0.9f) return;   // sobre el cubo: solo arrastrar
    const float a = juce::radiansToDegrees (std::atan2 (d.x, -d.y));
    const int n = labels().size();
    int best = index;
    float bestDiff = 1.0e9f;
    for (int i = 0; i < n; ++i)
    {
        const float diff = std::abs (angleOf (i, n) - a);
        if (diff < bestDiff) { bestDiff = diff; best = i; }
    }
    const float step = n > 1 ? std::abs (st.a1 - st.a0) / (float) (n - 1) : 360.0f;
    if (bestDiff < juce::jmax (step * 0.75f, 12.0f)) choose (best);
}

void Selector::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    const int delta = juce::roundToInt ((float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 22.0f);
    choose (dragStartIndex + delta);
}

void Selector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheelAcc += (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (std::abs (wheelAcc) >= 0.12f)
    {
        choose (index + (wheelAcc > 0 ? 1 : -1));
        wheelAcc = 0.0f;
    }
}

// -------------------------------------------------------------------------------- ToggleSwitch
ToggleSwitch::ToggleSwitch (juce::AudioProcessorValueTreeState& state, const char* paramId, Caption t, Caption b)
    : top (std::move (t)), bottom (std::move (b))
{
    param = state.getParameter (paramId);
    att = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { on = v > 0.5f; repaint(); });
    att->sendInitialUpdate();
}

void ToggleSwitch::place (float cx, float cy)
{
    setBounds (juce::roundToInt (cx - 60), juce::roundToInt (cy - 72), 120, 144);
}

void ToggleSwitch::paint (juce::Graphics& g)
{
    const float cx = 60.0f, cy = 72.0f;
    const bool locked = forcedOn && forcedOn();
    const bool up = on || locked;
    text (g, top(), cx, cy - 56, 12.5f, up ? col::inkHi : col::ink, Anchor::middle, 1.4f, true, true);
    text (g, bottom(), cx, cy + 56, 12.5f, (up ? col::ink : col::inkHi).withMultipliedAlpha (locked ? 0.4f : 1.0f),
          Anchor::middle, 1.4f, true, true);
    toggle (g, cx, cy, up, 34.0f);
}

void ToggleSwitch::mouseDown (const juce::MouseEvent&)
{
    if (forcedOn && forcedOn()) return;
    att->setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

// ---------------------------------------------------------------------------------- PushButton
void PushButton::place (float cx, float cy)
{
    const float top = lamp ? -lampDy + 14.0f : radius + 12.0f;
    setBounds (juce::roundToInt (cx - radius - 14), juce::roundToInt (cy - top),
               juce::roundToInt (2 * radius + 28), juce::roundToInt (top + captionDy + 14.0f));
}

void PushButton::paint (juce::Graphics& g)
{
    const float cx = getWidth() * 0.5f;
    const float cy = lamp ? -lampDy + 14.0f : radius + 12.0f;
    if (lamp) jewel (g, cx, cy + lampDy, 6.5f, lamp());
    pushButton (g, cx, cy, radius, symbol ? symbol() : 0, pressed);
    label (g, caption(), cx, cy + captionDy);
}

bool PushButton::hitTest (int x, int y)
{
    const float cx = getWidth() * 0.5f;
    const float cy = lamp ? -lampDy + 14.0f : radius + 12.0f;
    return juce::Point<float> (cx, cy).getDistanceFrom ({ (float) x, (float) y }) <= radius + 6.0f;
}

void PushButton::mouseUp (const juce::MouseEvent& e)
{
    pressed = false;
    repaint();
    if (hitTest (e.x, e.y) && onClick) onClick();
}

// ----------------------------------------------------------------------------------- KeyButton
void KeyButton::paint (juce::Graphics& g)
{
    const bool en = isEnabledFn ? isEnabledFn() : true;
    auto r = getLocalBounds().toFloat().reduced (0.5f, 0.5f).withTrimmedRight (1.5f).withTrimmedBottom (2.0f);
    if (down) r = r.translated (0.0f, 0.8f);
    key (g, r, lab(), size, tracking, grip, isLitFn ? isLitFn() : false, en);
}

void KeyButton::mouseDown (const juce::MouseEvent&)
{
    down = true;
    dragging = false;
    repaint();
}

void KeyButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && onDragOut && e.getDistanceFromDragStart() > 5 && (! isEnabledFn || isEnabledFn()))
    {
        dragging = true;
        down = false;
        repaint();
        onDragOut();
    }
}

void KeyButton::mouseUp (const juce::MouseEvent& e)
{
    const bool wasDragging = dragging;
    down = dragging = false;
    repaint();
    if (! wasDragging && getLocalBounds().contains (e.getPosition()) && onClick && (! isEnabledFn || isEnabledFn()))
        onClick();
}
} // namespace inhale::ui
