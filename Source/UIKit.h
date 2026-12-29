#pragma once
#include "PluginProcessor.h"

// Small custom-drawn widget kit for the RackMorph UI.
namespace ui
{
using juce::Colour;
using juce::Graphics;

namespace col
{
    inline const Colour bg { 0xff09090b }, surface { 0xff18181b }, surface2 { 0xff111113 }, border { 0xff2e2e34 },
                        text { 0xffe4e4e7 }, dim { 0xff71717a }, amber { 0xfff59e0b }, red { 0xffef4444 }, green { 0xff10b981 };
}

inline juce::Font sans (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font mono (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
}
inline float textWidth (const juce::Font& f, const juce::String& s)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.f, 0.f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

// ------------------------------------------------------------------ formatting ---
inline juce::String fmtHz (double v)
{
    return v >= 1000.0 ? juce::String (v / 1000.0, v >= 10000.0 ? 1 : 2) + "k" : juce::String (juce::roundToInt (v));
}
inline juce::String fmtParam (int p, double v)
{
    const auto& i = rm::info (p);
    if (p == rm::Pan)
    {
        const int a = juce::roundToInt (std::abs (v) * 100.0);
        return a == 0 ? juce::String ("C") : juce::String (v < 0 ? "L" : "R") + juce::String (a);
    }
    if ((p == rm::HpfFreq && v <= 20.05) || (p == rm::LpfFreq && v >= 19995.0)) return "Off";
    const juce::String u (i.unit);
    if (u == "Hz") return fmtHz (v);
    if (u == "dB") return (v > 0.05 ? "+" : "") + juce::String (v, 1) + "dB";
    if (u == "%")  return juce::String (juce::roundToInt (v)) + "%";
    return juce::String (v, 2);
}

// ------------------------------------------------------------------ look & feel ---
class RMLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RMLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, col::surface2);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::outlineColourId, col::border);
        setColour (juce::ComboBox::arrowColourId, col::dim);
        setColour (juce::PopupMenu::backgroundColourId, col::surface);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3f3f46));
        setColour (juce::PopupMenu::highlightedTextColourId, col::text);
        setColour (juce::TextEditor::backgroundColourId, col::surface2);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::border);
        setColour (juce::TextEditor::focusedOutlineColourId, col::dim);
        setColour (juce::CaretComponent::caretColourId, col::text);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return mono (10.f); }
    juce::Font getPopupMenuFont() override { return sans (12.f); }

    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s); return; }
        const float cx = (float) x + (float) w * 0.5f, top = (float) y + 3.f, bottom = (float) y + (float) h - 3.f;
        const auto accent = s.findColour (juce::Slider::trackColourId).withAlpha (s.isEnabled() ? 1.f : 0.4f);
        g.setColour (col::bg);
        g.fillRoundedRectangle (cx - 3.f, top, 6.f, bottom - top, 3.f);
        g.setColour (col::border);
        g.drawRoundedRectangle (cx - 3.f, top, 6.f, bottom - top, 3.f, 1.f);
        g.setColour (accent);
        g.fillRoundedRectangle (cx - 2.f, sliderPos, 4.f, juce::jmax (0.f, bottom - sliderPos), 2.f);
        // tick marks
        g.setColour (col::border.brighter (0.2f));
        for (int i = 0; i <= 4; ++i) g.drawHorizontalLine ((int) (top + (bottom - top) * (float) i / 4.f), cx + 6.f, cx + 10.f);
        // cap
        const juce::Rectangle<float> cap (cx - 9.f, sliderPos - 4.f, 18.f, 8.f);
        g.setColour (juce::Colour (0xff3f3f46)); g.fillRoundedRectangle (cap, 2.f);
        g.setColour (col::text.withAlpha (0.9f)); g.drawRoundedRectangle (cap, 2.f, 1.f);
        g.fillRect (cap.getX() + 3.f, cap.getCentreY() - 0.5f, cap.getWidth() - 6.f, 1.f);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float thick = juce::jmax (2.f, r * 0.17f), ar = r - thick * 0.5f;
        const bool bip = (bool) s.getProperties()["bipolar"];
        const float ang = a0 + pos * (a1 - a0);
        const float angStart = bip ? a0 + 0.5f * (a1 - a0) : a0;
        const bool en = s.isEnabled();

        juce::Path track; track.addCentredArc (c.x, c.y, ar, ar, 0.f, a0, a1, true);
        g.setColour (col::border.brighter (0.1f));
        g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        juce::Path val; val.addCentredArc (c.x, c.y, ar, ar, 0.f, juce::jmin (angStart, ang), juce::jmax (angStart, ang), true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (en ? 1.f : 0.4f));
        g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        const float br = r - thick - 1.5f;
        if (br > 2.f)
        {
            g.setColour (juce::Colour (0xff27272a));
            g.fillEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f);
            g.setColour (col::bg);
            g.drawEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f, 1.f);
            const juce::Point<float> dir (std::sin (ang), -std::cos (ang));
            g.setColour (col::text);
            g.drawLine (juce::Line<float> (c + dir * (br * 0.3f), c + dir * (br * 0.92f)), juce::jmax (1.2f, r * 0.08f));
        }
    }
};

// ------------------------------------------------------------------------ Knob ---
class Knob : public juce::Component
{
public:
    enum Layout { Vertical, Compact };
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    Knob (const juce::String& labelText, Layout l = Vertical) : label (labelText), layout (l)
    {
        addAndMakeVisible (slider);
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (180);
        slider.onValueChange = [this]
        {
            repaint();
            if (onChange) onChange ((float) slider.getValue());
        };
    }

    // For per-slot parameters (not host-automatable)
    void setupSlotParam (int p)
    {
        const auto& i = rm::info (p);
        juce::NormalisableRange<double> r (i.mn, i.mx);
        if (i.kind == rm::LogFreq) r.setSkewForCentre (std::sqrt ((double) i.mn * i.mx));
        slider.setNormalisableRange (r);
        slider.setDoubleClickReturnValue (true, i.def);
        slider.getProperties().set ("bipolar", i.mn < 0.f || p == rm::Width);
        format = [p] (double v) { return fmtParam (p, v); };
    }

    void attach (juce::AudioProcessorValueTreeState& a, const juce::String& id, bool bipolar = false)
    {
        att = std::make_unique<SliderAttachment> (a, id, slider);
        if (auto* prm = a.getParameter (id))
            slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        slider.getProperties().set ("bipolar", bipolar);
    }

    void setValue (double v) { slider.setValue (v, juce::dontSendNotification); repaint(); }
    void setAccent (Colour c) { slider.setColour (juce::Slider::rotarySliderFillColourId, c); repaint(); }
    void setLabel (const juce::String& s) { label = s; repaint(); }

    void resized() override
    {
        auto b = getLocalBounds();
        if (layout == Vertical)
        {
            const int d = juce::jmin (b.getWidth(), b.getHeight() - 22);
            slider.setBounds (b.getX() + (b.getWidth() - d) / 2, b.getY(), d, d);
        }
        else
        {
            const int d = juce::jmin (b.getHeight(), 30);
            slider.setBounds (b.getX(), b.getY() + (b.getHeight() - d) / 2, d, d);
        }
    }

    void paint (Graphics& g) override
    {
        const auto txt = format ? format (slider.getValue()) : juce::String (slider.getValue(), 2);
        const float a = isEnabled() ? 1.f : 0.5f;
        auto b = getLocalBounds();
        if (layout == Vertical)
        {
            const int d = slider.getHeight();
            g.setColour (col::text.withAlpha (a));
            g.setFont (mono (9.f));
            g.drawText (txt, b.getX(), d, b.getWidth(), 11, juce::Justification::centred, false);
            g.setColour (col::dim.withAlpha (a));
            g.setFont (sans (8.5f, true));
            g.drawText (label.toUpperCase(), b.getX(), d + 10, b.getWidth(), 11, juce::Justification::centred, false);
        }
        else
        {
            const int x = slider.getRight() + 3;
            g.setColour (col::dim);
            g.setFont (sans (8.5f, true));
            g.drawText (label.toUpperCase(), x, b.getCentreY() - 11, b.getRight() - x, 11, juce::Justification::centredLeft, false);
            g.setColour (col::text);
            g.setFont (mono (9.5f));
            g.drawText (txt, x, b.getCentreY(), b.getRight() - x, 11, juce::Justification::centredLeft, false);
        }
    }

    juce::Slider slider;
    std::function<void (float)> onChange;
    std::function<juce::String (double)> format;

private:
    juce::String label;
    Layout layout;
    std::unique_ptr<SliderAttachment> att;
};

// ----------------------------------------------------------------- FlatButton ---
class FlatButton : public juce::Button
{
public:
    enum Icon { None, Speaker };
    explicit FlatButton (const juce::String& offTxt, const juce::String& onTxt = {}) : juce::Button (offTxt), textOff (offTxt), textOn (onTxt)
    {
        setClickingTogglesState (false);
    }
    void makeToggle() { setClickingTogglesState (true); }

    juce::String textOff, textOn;
    Colour fillOn { 0x33f59e0b }, fillOff { 0xff111113 }, textColOn { 0xfff59e0b }, textColOff { 0xffa1a1aa };
    float fontSize = 9.f;
    Icon icon = None;

    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = getToggleState();
        Colour fill = on ? fillOn : fillOff;
        if (over) fill = fill.brighter (0.15f);
        if (down) fill = fill.brighter (0.25f);
        g.setColour (fill);
        g.fillRoundedRectangle (b, 3.f);
        g.setColour (on ? textColOn.withAlpha (0.6f) : col::border);
        g.drawRoundedRectangle (b, 3.f, 1.f);

        const Colour tc = (on ? textColOn : textColOff).withMultipliedAlpha (isEnabled() ? 1.f : 0.4f);
        g.setColour (tc);
        if (icon == Speaker)
        {
            auto c = b.getCentre();
            juce::Path p;
            p.addRectangle (c.x - 5.f, c.y - 2.f, 3.f, 4.f);
            p.addTriangle (c.x - 2.f, c.y - 2.f, c.x + 2.f, c.y - 5.f, c.x + 2.f, c.y + 5.f);
            p.addTriangle (c.x - 2.f, c.y + 2.f, c.x + 2.f, c.y - 5.f, c.x + 2.f, c.y + 5.f);
            g.fillPath (p);
            juce::Path arc; arc.addCentredArc (c.x + 2.f, c.y, 3.5f, 3.5f, 0.f, 0.5f, 2.64f, true);
            g.strokePath (arc, juce::PathStrokeType (1.f));
            return;
        }
        g.setFont (sans (fontSize, true));
        g.drawText (on && textOn.isNotEmpty() ? textOn : textOff, getLocalBounds(), juce::Justification::centred, false);
    }
};

inline void styleBypass (FlatButton& b)   // ON / BYP
{
    b.textOff = "ON"; b.textOn = "BYP"; b.makeToggle();
    b.fillOn = Colour (0x33f59e0b); b.textColOn = col::amber; b.textColOff = col::green;
}
inline void styleLock (FlatButton& b)
{
    b.textOff = "LOCK"; b.textOn = "LOCK"; b.makeToggle();
    b.fillOn = Colour (0x3338bdf8); b.textColOn = Colour (0xff7dd3fc); b.textColOff = col::dim; b.fontSize = 8.f;
}

// ------------------------------------------------------------------ QSelector ---
// Compact Q control: click cycles through stepped values, vertical drag adjusts continuously.
class QSelector : public juce::Component
{
public:
    explicit QSelector (const juce::String& n) : name (n) {}
    std::function<void (float)> onChange;
    void setAccent (Colour c) { accent = c; repaint(); }
    void setValue (float v) { value = v; repaint(); }

    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (col::surface2); g.fillRoundedRectangle (b, 3.f);
        g.setColour (col::border);   g.drawRoundedRectangle (b, 3.f, 1.f);
        g.setFont (sans (8.5f, true)); g.setColour (col::dim);
        g.drawText (name, getLocalBounds().withTrimmedLeft (6), juce::Justification::centredLeft, false);
        g.setFont (mono (10.f)); g.setColour (accent);
        g.drawText (juce::String (value, 2), getLocalBounds().withTrimmedRight (6), juce::Justification::centredRight, false);
    }
    void mouseDown (const juce::MouseEvent&) override { dragStartValue = value; dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (std::abs (e.getDistanceFromDragStartY()) < 3 && ! dragged) return;
        dragged = true;
        const float v = juce::jlimit (0.5f, 4.f, dragStartValue * std::pow (2.f, -(float) e.getDistanceFromDragStartY() / 60.f));
        set (v);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragged) return;
        static const float steps[] = { 0.5f, 0.7f, 1.f, 1.4f, 2.f, 2.8f, 4.f };
        float next = steps[0];
        for (float s : steps) if (s > value + 0.02f) { next = s; break; }
        set (next);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (1.f); }

private:
    void set (float v) { value = v; repaint(); if (onChange) onChange (v); }
    juce::String name; float value = 1.f, dragStartValue = 1.f; bool dragged = false; Colour accent { 0xfff97316 };
};

// ------------------------------------------------------------------- HzSelector ---
// Compact frequency box with an "off" position: vertical drag from Off through 20 .. 500 Hz, double-click for Off.
class HzSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit HzSelector (const juce::String& n) : name (n) {}
    std::function<void (float)> onChange;
    void setAccent (Colour c) { accent = c; repaint(); }
    void setValue (float v) { value = v; repaint(); }

    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (col::surface2); g.fillRoundedRectangle (b, 3.f);
        g.setColour (col::border);   g.drawRoundedRectangle (b, 3.f, 1.f);
        g.setFont (sans (8.f, true)); g.setColour (col::dim);
        g.drawText (name, getLocalBounds().withTrimmedLeft (4), juce::Justification::centredLeft, false);
        const bool off = value < 1.f;
        g.setFont (mono (9.f)); g.setColour (off ? col::dim : accent);
        g.drawText (off ? juce::String ("Off") : juce::String (juce::roundToInt (juce::jmax (20.f, value))),
                    getLocalBounds().withTrimmedRight (4), juce::Justification::centredRight, false);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        start = value < 1.f ? 0.f : kOffZone + (1.f - kOffZone) * std::log (juce::jmax (20.f, value) / 20.f) / std::log (25.f);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStartY() == 0) return;
        const float t = juce::jlimit (0.f, 1.f, start - (float) e.getDistanceFromDragStartY() / 150.f);
        set (t < kOffZone ? 0.f : 20.f * std::pow (25.f, (t - kOffZone) / (1.f - kOffZone)));
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (0.f); }

private:
    static constexpr float kOffZone = 0.05f;
    void set (float v) { value = v; repaint(); if (onChange) onChange (v); }
    juce::String name; float value = 0.f, start = 0.f; Colour accent { 0xfff97316 };
};

// ----------------------------------------------------------------------- Fader ---
// Vertical level fader with read-out, label and (optionally) a "send tap" chip underneath.
// Tap points follow the channel strip's signal flow: 0 input, 1 post-filter, 2 post-EQ, 3 pre-fader, 4 post-fader.
class Fader : public juce::Component
{
public:
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    Fader (const juce::String& labelText, bool withTap) : label (labelText), hasTap (withTap), soloBtn ("S"), muteBtn ("M")
    {
        for (auto* b : { &soloBtn, &muteBtn }) { b->makeToggle(); b->fontSize = 8.f; addAndMakeVisible (*b); }
        soloBtn.fillOn = Colour (0x55facc15); soloBtn.textColOn = Colour (0xfffacc15);
        muteBtn.fillOn = Colour (0x55ef4444); muteBtn.textColOn = Colour (0xfff87171);
        addAndMakeVisible (slider);
        slider.setSliderStyle (juce::Slider::LinearVertical);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setSliderSnapsToMousePosition (false);
        slider.onValueChange = [this] { repaint(); if (onChange) onChange ((float) slider.getValue()); };
    }

    void setupSlotParam (int p)
    {
        const auto& i = rm::info (p);
        juce::NormalisableRange<double> r (i.mn, i.mx);
        if (p == rm::Level) r.setSkewForCentre (-12.0);   // 0 dB sits three quarters of the way up
        slider.setNormalisableRange (r);
        slider.setDoubleClickReturnValue (true, i.def);
        if (p == rm::Level)   // no unit: the column is narrow
            format = [] (double v) { return v <= rm::kFaderOffDb + 0.05 ? juce::String ("-inf") : (v > 0.05 ? "+" : "") + juce::String (v, 1); };
        else
            format = [p] (double v) { return fmtParam (p, v); };
    }
    // solo / mute are global host parameters (monitoring), not per-slot values
    void attachSoloMute (juce::AudioProcessorValueTreeState& a, const juce::String& soloId, const juce::String& muteId)
    {
        soloAtt = std::make_unique<BA> (a, soloId, soloBtn);
        muteAtt = std::make_unique<BA> (a, muteId, muteBtn);
    }

    void setValue (double v) { slider.setValue (v, juce::dontSendNotification); repaint(); }
    void setTap (int t) { tap = juce::jlimit (0, 4, t); repaint(); }
    void setAccent (Colour c) { slider.setColour (juce::Slider::trackColourId, c); repaint(); }

    static const char* tapShort (int t) { static const char* n[] = { "IN", "FLT", "EQ", "PRE", "POST" }; return n[juce::jlimit (0, 4, t)]; }
    static Colour tapColour (int t)
    {
        static const Colour c[] = { Colour (0xffa1a1aa), Colour (0xff38bdf8), Colour (0xffa3e635), Colour (0xffc084fc), Colour (0xfffb923c) };
        return c[juce::jlimit (0, 4, t)];
    }

    juce::Rectangle<int> chipRect() const { return { 2, getHeight() - 15, getWidth() - 4, 14 }; }

    void resized() override
    {
        const int reserved = 50;   // same slider height with or without the tap chip, so all faders line up
        const int bw = 15, gap = 2, bx = (getWidth() - (2 * bw + gap)) / 2;
        muteBtn.setBounds (bx, 0, bw, 13);
        soloBtn.setBounds (bx + bw + gap, 0, bw, 13);
        slider.setBounds (0, 16, getWidth(), juce::jmax (20, getHeight() - reserved - 16));
    }

    void paint (Graphics& g) override
    {
        const float a = isEnabled() ? 1.f : 0.5f;
        const int y0 = slider.getBottom() + 1;
        g.setColour (col::text.withAlpha (a)); g.setFont (mono (8.5f));
        g.drawText (format ? format (slider.getValue()) : juce::String (slider.getValue(), 1), 0, y0, getWidth(), 11, juce::Justification::centred, false);
        g.setColour (col::dim.withAlpha (a)); g.setFont (sans (8.f, true));
        g.drawText (label.toUpperCase(), 0, y0 + 10, getWidth(), 10, juce::Justification::centred, false);
        if (hasTap)
        {
            auto r = chipRect().toFloat();
            const auto c = tapColour (tap);
            g.setColour (c.withAlpha (0.16f * a)); g.fillRoundedRectangle (r, 3.f);
            g.setColour (c.withAlpha (0.7f * a));  g.drawRoundedRectangle (r, 3.f, 1.f);
            g.setColour (c.withAlpha (a)); g.setFont (mono (8.f, true));
            g.drawText (tapShort (tap), r.toNearestInt(), juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! hasTap || ! chipRect().contains (e.getPosition())) return;
        juce::PopupMenu m;
        m.addSectionHeader (label + " bus listens at:");
        static const char* names[] = { "Input (before the strip)", "Post-Filter", "Post-EQ", "Pre-Fader", "Post-Fader (default)" };
        for (int i = 0; i < 5; ++i) m.addItem (i + 1, names[i], true, i == tap);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (chipRect())),
                         [this] (int r) { if (r > 0) { setTap (r - 1); if (onTap) onTap (tap); } });
    }

    juce::Slider slider;
    FlatButton soloBtn, muteBtn;
    std::function<void (float)> onChange;
    std::function<void (int)> onTap;
    std::function<juce::String (double)> format;

private:
    juce::String label;
    bool hasTap;
    int tap = 4;
    std::unique_ptr<BA> soloAtt, muteAtt;
};} // namespace ui
