#pragma once

#include <BinaryData.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <memory>

namespace orbitalis::ui
{
using namespace juce;

struct Theme
{
    const char* name;
    Colour top, bottom, edge, ink, cap, base, accent, mod, lcd, digits;
    bool isDark;
};

inline Colour rgb (unsigned x) { return Colour (0xff000000u | x); }

inline const Theme themes[] {
    { "Titanium",   rgb(0x30353f), rgb(0x1f232a), rgb(0x434a57), rgb(0xe4e9ef), rgb(0x39404d), rgb(0x151920), rgb(0xf59e0b), rgb(0x38bdf8), rgb(0x0f1217), rgb(0xffffff), true  },
    { "Silver CNC", rgb(0xe7ebf0), rgb(0xc6ccd6), rgb(0xffffff), rgb(0x232933), rgb(0x404753), rgb(0x171a21), rgb(0x0284c7), rgb(0x38bdf8), rgb(0x10141b), rgb(0x7ddaff), false },
    { "Graphite",   rgb(0x19191c), rgb(0x141416), rgb(0x343438), rgb(0xd8d8d6), rgb(0x29292c), rgb(0x080809), rgb(0xf59e0b), rgb(0x10b981), rgb(0x0b0b0d), rgb(0xfcd34d), true  },
    { "Champagne",  rgb(0xe1ddd3), rgb(0xc1bcb0), rgb(0xfffaeb), rgb(0x282420), rgb(0x38342f), rgb(0x171513), rgb(0xd97706), rgb(0xfbbf24), rgb(0x151311), rgb(0xfde68a), false }
};

inline Font font (float h, bool mono = false)
{
    return Font (FontOptions (mono ? "Menlo" : "Helvetica Neue", h, mono ? Font::plain : Font::bold));
}

inline void text (Graphics& g, String s, int x, int y, int w, int h, Colour colour,
                  float size = 12, bool mono = false, int align = Justification::centred)
{
    g.setColour (colour);
    g.setFont (font (size, mono));
    g.drawFittedText (s, x, y, w, h, align, 1, 0.65f);
}

inline void metal (Graphics& g, Rectangle<int> b, const Theme& t)
{
    g.setGradientFill (ColourGradient (t.top, 0.0f, float (b.getY()), t.bottom, 0.0f, float (b.getBottom()), false));
    g.fillRect (b);
    g.setColour (Colours::white.withAlpha (0.023f));
    for (int i = b.getY() + 2; i < b.getBottom(); i += 3)
        g.drawHorizontalLine (i, float (b.getX()), float (b.getRight()));
    g.setColour (t.edge);
    g.drawRect (b);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawHorizontalLine (b.getBottom() - 1, float (b.getX()), float (b.getRight()));
}

inline void well (Graphics& g, Rectangle<int> b, const Theme& t)
{
    g.setColour (t.edge);
    g.fillRect (b.translated (0, 1));
    g.setColour (Colours::black);
    g.fillRect (b);
    g.setColour (t.lcd);
    g.fillRect (b.reduced (1));
}

inline std::unique_ptr<Drawable> loadG14Logo (const Theme& t)
{
    auto logo = Drawable::createFromImageData (BinaryData::G14Studio_svg, BinaryData::G14Studio_svgSize);
    if (logo != nullptr && t.isDark)
        logo->replaceColour (Colour (0xff29292cu), t.ink);
    return logo;
}

inline void drawGearIcon (Graphics& g, Rectangle<float> area, Colour colour)
{
    const auto c = area.getCentre();
    const float rOuter = jmin (area.getWidth(), area.getHeight()) * 0.42f;
    const float rInner = rOuter * 0.72f;
    const float rHole  = rOuter * 0.34f;
    constexpr int teeth = 8;

    Path gear;
    for (int i = 0; i < teeth * 4; ++i)
    {
        const float angle = float (i) * MathConstants<float>::twoPi / float (teeth * 4);
        const int phase = i % 4;
        const float r = (phase == 0 || phase == 1) ? rOuter : rInner;
        const Point<float> pt (c.x + r * std::cos (angle), c.y + r * std::sin (angle));
        if (i == 0) gear.startNewSubPath (pt);
        else        gear.lineTo (pt);
    }
    gear.closeSubPath();
    gear.setUsingNonZeroWinding (false);
    gear.addEllipse (c.x - rHole, c.y - rHole, rHole * 2.0f, rHole * 2.0f);

    g.setColour (colour);
    g.fillPath (gear);
}

struct Encoder final : Slider
{
    String caption, unit, midiBadge;
    int decimals = 2;
    float modulation = 0.0f;
    bool learningMidi = false;
    std::function<void()> onRightClick;
    std::unique_ptr<SliderParameterAttachment> binding;
    std::unique_ptr<TextEditor> inlineEditor;

    Encoder()
    {
        setSliderStyle (RotaryHorizontalVerticalDrag);
        setTextBoxStyle (NoTextBox, false, 0, 0);
        setRotaryParameters (1.25f * MathConstants<float>::pi, 2.75f * MathConstants<float>::pi, true);
        setScrollWheelEnabled (true);
    }

    Rectangle<int> readoutWellBounds() const noexcept
    {
        const int w = getWidth();
        const int h = getHeight();
        const bool compact = h < 92;
        const int wellH = compact ? 16 : 19;
        const int wellY = h - wellH - 1;
        const int wellW = jmin (w - 4, compact ? 76 : 82);
        return { (w - wellW) / 2, wellY, wellW, wellH };
    }

    void openInlineNumericEditor()
    {
        if (inlineEditor != nullptr)
            return;

        auto ed = std::make_unique<TextEditor>();
        ed->setJustification (Justification::centred);
        ed->setFont (font (getHeight() < 92 ? 11.0f : 12.0f, true));
        ed->setInputRestrictions (16, "0123456789.-+");
        ed->setBorder (BorderSize<int> (1));
        ed->setIndents (2, 1);

        const double cur = std::abs (getValue()) < 0.5 * std::pow (10.0, -decimals) ? 0.0 : getValue();
        ed->setText (String (cur, decimals), false);
        ed->setBounds (readoutWellBounds());

        auto committed = std::make_shared<bool> (false);
        auto finish = [safe = Component::SafePointer<Encoder> (this), committed] (bool applyValue)
        {
            if (*committed || ! safe || safe->inlineEditor == nullptr)
                return;
            *committed = true;
            const auto raw = safe->inlineEditor->getText().trim();
            MessageManager::callAsync ([safe, raw, applyValue]
            {
                if (! safe)
                    return;
                safe->inlineEditor.reset();
                safe->repaint();
                if (applyValue && raw.isNotEmpty())
                {
                    const double parsed = raw.getDoubleValue();
                    if (std::isfinite (parsed))
                    {
                        const double clamped = jlimit (safe->getMinimum(), safe->getMaximum(), parsed);
                        if (safe->onDragStart) safe->onDragStart();
                        safe->setValue (clamped, sendNotificationSync);
                        if (safe->onDragEnd) safe->onDragEnd();
                    }
                }
            });
        };

        ed->onReturnKey = [finish] { finish (true); };
        ed->onFocusLost = [finish] { finish (true); };
        ed->onEscapeKey = [finish] { finish (false); };

        inlineEditor = std::move (ed);
        addAndMakeVisible (*inlineEditor);
        inlineEditor->grabKeyboardFocus();
        inlineEditor->selectAll();
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick)
        {
            onRightClick();
            return;
        }
        Slider::mouseDown (e);
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (readoutWellBounds().expanded (2, 2).contains (e.getPosition()))
        {
            openInlineNumericEditor();
            return;
        }
        Slider::mouseDoubleClick (e);
    }

    void bind (RangedAudioParameter& p)
    {
        binding.reset();
        binding = std::make_unique<SliderParameterAttachment> (p, *this);
        setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()));
        setName (p.getName (64));
    }

    void setModulation (float value)
    {
        if (std::abs (value - modulation) > 0.003f)
        {
            modulation = value;
            repaint();
        }
    }

    void setMidiStatus (const String& badge, bool learning)
    {
        if (midiBadge != badge || learningMidi != learning)
        {
            midiBadge = badge;
            learningMidi = learning;
            repaint();
        }
    }
};

struct Skin final : LookAndFeel_V4
{
    Theme t = themes[0];

    void apply (int index)
    {
        t = themes[jlimit (0, 3, index)];
        setColour (PopupMenu::backgroundColourId, t.lcd);
        setColour (PopupMenu::textColourId, t.digits);
        setColour (PopupMenu::highlightedBackgroundColourId, t.accent);
        setColour (PopupMenu::highlightedTextColourId, t.accent.contrasting());
        setColour (AlertWindow::backgroundColourId, t.bottom);
        setColour (AlertWindow::textColourId, t.ink);
        setColour (AlertWindow::outlineColourId, t.edge);
        setColour (TextEditor::backgroundColourId, t.lcd);
        setColour (TextEditor::textColourId, t.digits);
        setColour (TextEditor::outlineColourId, t.edge);
    }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        auto box = b.getLocalBounds();

        if (b.getProperties().contains ("dot"))
        {
            const auto& swatch = themes[int (b.getProperties()["dot"])];
            auto r = box.toFloat().withSizeKeepingCentre (18.0f, 18.0f);
            g.setColour (b.getToggleState() ? t.accent : t.base);
            g.fillEllipse (r);
            g.setColour (swatch.top);
            g.fillEllipse (r.reduced (2.0f));
            g.setColour (swatch.accent);
            g.fillEllipse (r.reduced (over ? 4.0f : 5.0f));
            return;
        }

        if (b.getProperties().contains ("swatch"))
        {
            const auto c = Colour (static_cast<uint32> (static_cast<int64> (b.getProperties()["swatch"])));
            auto r = box.toFloat().reduced (1.5f);
            g.setColour (c);
            g.fillRoundedRectangle (r, 4.0f);
            if (b.getToggleState())
            {
                g.setColour (Colours::white);
                g.drawRoundedRectangle (r, 4.0f, 2.0f);
            }
            else if (over)
            {
                g.setColour (Colours::white.withAlpha (0.6f));
                g.drawRoundedRectangle (r, 4.0f, 1.2f);
            }
            else
            {
                g.setColour (Colours::black.withAlpha (0.5f));
                g.drawRoundedRectangle (r, 4.0f, 1.0f);
            }
            return;
        }

        if (b.getProperties().contains ("action") && ! down)
        {
            metal (g, box.reduced (1), t);
            g.setColour (t.base);
            g.drawRect (box);
        }
        else
        {
            well (g, box, t);
        }

        if (b.getToggleState() || over || down)
        {
            g.setColour (t.accent.withAlpha (b.getToggleState() ? 0.92f : 0.25f));
            g.fillRect (box.reduced (2));
            g.setColour (t.accent);
            g.drawRect (box);
        }

        if (b.getProperties().contains ("gear"))
        {
            auto iconColour = b.getToggleState() ? t.accent.contrasting()
                                                 : (over ? t.accent : t.digits);
            drawGearIcon (g, box.toFloat().reduced (4.0f), iconColour);
        }
    }

    void drawButtonText (Graphics& g, TextButton& b, bool, bool down) override
    {
        if (b.getProperties().contains ("gear") || b.getProperties().contains ("swatch")
            || b.getProperties().contains ("dot"))
            return;

        const bool action  = b.getProperties().contains ("action");
        const bool display = b.getProperties().contains ("display");
        auto colour = action && ! down ? t.ink : t.digits;
        if (b.getProperties().contains ("tint"))
            colour = Colour (static_cast<uint32> (static_cast<int64> (b.getProperties()["tint"])));
        if (b.getToggleState())
            colour = t.accent.contrasting();
        const float fontSize = action ? 12.8f : (display ? 12.2f : 11.2f);
        text (g, b.getButtonText(), 2, down ? 1 : 0, b.getWidth() - 4, b.getHeight(),
              colour.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f), fontSize, display);
    }

    void drawRotarySlider (Graphics& g, int, int, int, int, float value,
                           float start, float end, Slider& slider) override
    {
        auto& e = static_cast<Encoder&> (slider);
        const int w = e.getWidth();
        const int h = e.getHeight();
        const bool compact = h < 92;

        const int captionH = compact ? 13 : 15;
        const int wellH    = compact ? 16 : 19;
        const int wellY    = h - wellH - 1;

        text (g, e.caption.toUpperCase(), 1, 0, w - 2, captionH, t.ink, compact ? 10.2f : 11.0f);

        const float dialTop = float (captionH) + 1.0f;
        const float dialBottom = float (wellY) - 2.0f;
        const float dialH = jmax (16.0f, dialBottom - dialTop);
        const float x = float (w) * 0.5f;
        const float y = dialTop + dialH * 0.5f;
        const float r = jmin (compact ? 25.0f : 36.0f, x - 3.0f, dialH * 0.5f);

        auto at = [=] (float a, float d) { return Point<float> (x + d * std::sin (a), y - d * std::cos (a)); };
        auto ring = [&] (float d, float a, float b, float thickness, Colour colour)
        {
            if (d <= 2.0f) return;
            Path p;
            p.addCentredArc (x, y, d, d, 0.0f, jmin (a, b), jmax (a, b), true);
            g.setColour (colour);
            g.strokePath (p, PathStrokeType (thickness));
        };

        const float angle = start + (end - start) * value;
        const bool bipolar = e.getMinimum() < 0.0 && e.getMaximum() > 0.0;
        const float zero = bipolar ? start + (end - start) * float (e.valueToProportionOfLength (0.0)) : start;

        const int ticks = compact ? 16 : 20;
        for (int i = 0; i <= ticks; ++i)
        {
            const float a = start + (end - start) * float (i) / float (ticks);
            const bool major = (i % (ticks / 4)) == 0;
            g.setColour ((i == ticks / 2 && bipolar) ? t.accent : t.ink.withAlpha (major ? 0.85f : 0.36f));
            g.drawLine ({ at (a, r - 0.5f), at (a, r - (major ? (compact ? 3.5f : 4.8f) : 2.2f)) },
                        major ? 1.4f : 0.9f);
        }

        const float trackR = r - (compact ? 5.5f : 7.5f);
        ring (trackR, start, end, compact ? 3.0f : 3.8f, rgb (0x090b0e));
        ring (trackR, zero, angle, compact ? 2.0f : 2.4f, t.accent);
        if (e.modulation > 0.003f)
            ring (r, start, start + (end - start) * e.modulation, 1.6f, t.mod);

        const float capR = jmax (6.0f, trackR - (compact ? 2.5f : 3.2f));
        const auto cap = Rectangle<float> (0.0f, 0.0f, 2.0f * capR, 2.0f * capR).withCentre ({ x, y });
        for (int i = 2; i > 0; --i)
        {
            g.setColour (Colours::black.withAlpha (0.2f));
            g.fillEllipse (cap.translated (0.0f, 1.5f).expanded (float (i)));
        }
        g.setGradientFill (ColourGradient (t.cap.brighter (0.18f), x, cap.getY(), t.base, x, cap.getBottom(), false));
        g.fillEllipse (cap);
        g.setColour (Colours::black);
        g.drawEllipse (cap, 1.0f);
        g.setColour (Colours::white.withAlpha (0.13f));
        g.drawEllipse (cap.reduced (1.2f), 0.75f);

        g.setColour (Colours::black);
        g.drawLine ({ at (angle, capR - 1.5f), at (angle, capR * 0.34f) }, compact ? 3.2f : 3.8f);
        g.setColour (t.accent);
        g.drawLine ({ at (angle, capR - 1.5f), at (angle, capR * 0.34f) }, compact ? 1.9f : 2.3f);

        const int wellW = jmin (w - 4, compact ? 76 : 82);
        well (g, { (w - wellW) / 2, wellY, wellW, wellH }, t);
        const double readout = std::abs (e.getValue()) < 0.5 * std::pow (10.0, -e.decimals) ? 0.0 : e.getValue();
        text (g, String (readout, e.decimals) + e.unit, 2, wellY, w - 4, wellH,
              t.digits, compact ? 11.0f : 12.0f, true);

        // Subtle MIDI Learn / CC Badge overlay
        if (e.learningMidi)
        {
            const Rectangle<float> pill (float (w) * 0.5f - 24.0f, float (captionH) + 2.0f, 48.0f, 14.0f);
            g.setColour (rgb (0xef4444).withAlpha (0.94f));
            g.fillRoundedRectangle (pill, 4.0f);
            text (g, "LEARN", roundToInt (pill.getX()), roundToInt (pill.getY()),
                  roundToInt (pill.getWidth()), roundToInt (pill.getHeight()), Colours::white, 9.2f, true);
        }
        else if (e.midiBadge.isNotEmpty())
        {
            const Rectangle<float> pill (float (w - 30), float (captionH) + 1.0f, 28.0f, 12.0f);
            g.setColour (rgb (0x0f1722).withAlpha (0.86f));
            g.fillRoundedRectangle (pill, 3.0f);
            g.setColour (t.mod.withAlpha (0.75f));
            g.drawRoundedRectangle (pill, 3.0f, 0.8f);
            text (g, e.midiBadge, roundToInt (pill.getX()), roundToInt (pill.getY()),
                  roundToInt (pill.getWidth()), roundToInt (pill.getHeight()), t.mod, 8.2f, true);
        }
    }
};
}
