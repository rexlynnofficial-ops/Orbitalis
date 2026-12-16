#pragma once

#include "OrbitalisLookAndFeel.h"
#include "UserSettings.h"
#include <array>
#include <functional>

namespace orbitalis::ui
{
class SettingsOverlay final : public Component
{
public:
    SettingsOverlay (UserSettings initial, std::function<void (const UserSettings&)> onChange)
        : settings (initial), changed (std::move (onChange))
    {
        skin.apply (settings.theme);
        setLookAndFeel (&skin);
        logo = loadG14Logo (skin.t);

        // Theme buttons
        for (int i = 0; i < 4; ++i)
        {
            auto& b = themeButtons[size_t (i)];
            addAndMakeVisible (b);
            b.setButtonText (themes[i].name);
            b.setBounds (24 + i * 102, 74, 96, 26);
            b.onClick = [this, i]
            {
                settings.theme = i;
                skin.apply (i);
                logo = loadG14Logo (skin.t);
                refreshStates();
                notify();
            };
        }

        // Grid density buttons
        const char* gridLabels[] { "Low", "Medium", "High" };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = gridButtons[size_t (i)];
            addAndMakeVisible (b);
            b.setButtonText (gridLabels[i]);
            b.setBounds (24 + i * 136, 134, 128, 24);
            b.onClick = [this, i]
            {
                settings.gridDensity = i;
                refreshStates();
                notify();
            };
        }

        // Doppler interpolation quality buttons
        const char* dopplerLabels[] { "Linear (Fast)", "Cubic 4-Tap", "Lagrange 6-Tap HQ" };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = dopplerButtons[size_t (i)];
            addAndMakeVisible (b);
            b.setButtonText (dopplerLabels[i]);
            b.setBounds (24 + i * 136, 194, 128, 24);
            b.onClick = [this, i]
            {
                settings.dopplerQuality = i;
                refreshStates();
                notify();
            };
        }

        // Curated high-contrast swatches for Particles & Speakers
        static constexpr juce::uint32 primarySwatches[] {
            0xffff6b35u, 0xfff59e0bu, 0xffff3b7fu, 0xffa855f7u, 0xff22c55eu, 0xffffffffu
        };
        static constexpr juce::uint32 swarmSwatches[] {
            0xff22e6ffu, 0xff38bdf8u, 0xff34d399u, 0xfffde047u, 0xfff472b6u, 0xffc4b5fdu
        };
        static constexpr juce::uint32 speakerSwatches[] {
            0xff64748bu, 0xff94a3b8u, 0xfff59e0bu, 0xff38bdf8u, 0xff10b981u, 0xffa78bfau
        };

        auto setupSwatchRow = [this] (std::array<TextButton, 6>& row, const juce::uint32* palette,
                                      int y, std::function<void (juce::uint32)> applyColour)
        {
            for (int i = 0; i < 6; ++i)
            {
                auto& b = row[size_t (i)];
                addAndMakeVisible (b);
                b.setBounds (186 + i * 32, y, 26, 22);
                b.getProperties().set ("swatch", static_cast<int64> (palette[i]));
                const auto argb = palette[i];
                b.onClick = [this, applyColour, argb]
                {
                    applyColour (argb);
                    refreshStates();
                    notify();
                };
            }
        };

        setupSwatchRow (primaryButtons, primarySwatches, 254, [this] (juce::uint32 c) { settings.primaryParticleArgb = c; });
        setupSwatchRow (swarmButtons,   swarmSwatches,   284, [this] (juce::uint32 c) { settings.swarmParticleArgb = c; });
        setupSwatchRow (bedButtons,     speakerSwatches, 314, [this] (juce::uint32 c) { settings.bedSpeakerArgb = c; });
        setupSwatchRow (heightButtons,  speakerSwatches, 344, [this] (juce::uint32 c) { settings.heightSpeakerArgb = c; });

        addAndMakeVisible (resetColoursBtn);
        resetColoursBtn.setButtonText ("Reset Colours");
        resetColoursBtn.setBounds (314, 228, 110, 20);
        resetColoursBtn.onClick = [this]
        {
            settings.resetColours();
            refreshStates();
            notify();
        };

        // MIDI Channel selector (reserved & persisted for Phase 2)
        addAndMakeVisible (midiChannelBtn);
        midiChannelBtn.setBounds (186, 404, 120, 24);
        midiChannelBtn.onClick = [this]
        {
            PopupMenu menu;
            menu.setLookAndFeel (&skin);
            menu.addItem (1, "Omni (All)", true, settings.midiChannel == 0);
            for (int ch = 1; ch <= 16; ++ch)
                menu.addItem (ch + 1, "Channel " + String (ch), true, settings.midiChannel == ch);
            menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&midiChannelBtn),
                [safe = Component::SafePointer<SettingsOverlay> (this)] (int r)
                {
                    if (! safe || r <= 0) return;
                    safe->settings.midiChannel = r - 1;
                    safe->refreshStates();
                    safe->notify();
                });
        };

        refreshStates();
        setSize (448, 456);
    }

    ~SettingsOverlay() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        auto& t = skin.t;
        metal (g, getLocalBounds(), t);

        // Header with G14 Sound Studio logo
        text (g, "SETTINGS", 20, 12, 130, 28, t.ink, 15.0f, false, Justification::centredLeft);
        if (logo != nullptr)
            logo->drawWithin (g, Rectangle<float> (316.0f, 9.0f, 112.0f, 34.0f),
                              RectanglePlacement::xRight | RectanglePlacement::yMid, 0.95f);

        g.setColour (t.base.withAlpha (0.7f));
        g.drawHorizontalLine (48, 16.0f, 432.0f);
        g.setColour (t.edge.withAlpha (0.6f));
        g.drawHorizontalLine (49, 16.0f, 432.0f);

        auto section = [&] (const char* title, int y)
        {
            text (g, title, 24, y, 260, 18, t.ink.withAlpha (0.88f), 11.0f, true, Justification::centredLeft);
        };

        section ("INTERFACE THEME", 54);
        section ("CANVAS GRID DENSITY", 114);
        section ("DOPPLER INTERPOLATION PRECISION", 174);
        section ("PARTICLE & CHANNEL COLOURS", 230);

        text (g, "Primary Particle (P1)", 24, 254, 156, 22, t.ink.withAlpha (0.8f), 11.2f, false, Justification::centredLeft);
        text (g, "Swarm Particles",       24, 284, 156, 22, t.ink.withAlpha (0.8f), 11.2f, false, Justification::centredLeft);
        text (g, "Bed Speakers",          24, 314, 156, 22, t.ink.withAlpha (0.8f), 11.2f, false, Justification::centredLeft);
        text (g, "Height Speakers",       24, 344, 156, 22, t.ink.withAlpha (0.8f), 11.2f, false, Justification::centredLeft);

        g.setColour (t.base.withAlpha (0.6f));
        g.drawHorizontalLine (378, 24.0f, 424.0f);
        section ("MIDI & CONTROLLER  (PHASE 2 READY)", 384);
        text (g, "Input Channel", 24, 404, 156, 24, t.ink.withAlpha (0.8f), 11.2f, false, Justification::centredLeft);
        text (g, "CC Learn: Phase 2", 316, 404, 112, 24, t.ink.withAlpha (0.5f), 10.5f, true, Justification::centredRight);
    }

private:
    UserSettings settings;
    std::function<void (const UserSettings&)> changed;
    Skin skin;
    std::unique_ptr<Drawable> logo;

    std::array<TextButton, 4> themeButtons;
    std::array<TextButton, 3> gridButtons;
    std::array<TextButton, 3> dopplerButtons;
    std::array<TextButton, 6> primaryButtons, swarmButtons, bedButtons, heightButtons;
    TextButton resetColoursBtn, midiChannelBtn;

    void refreshStates()
    {
        for (int i = 0; i < 4; ++i)
            themeButtons[size_t (i)].setToggleState (settings.theme == i, dontSendNotification);
        for (int i = 0; i < 3; ++i)
        {
            gridButtons[size_t (i)].setToggleState (settings.gridDensity == i, dontSendNotification);
            dopplerButtons[size_t (i)].setToggleState (settings.dopplerQuality == i, dontSendNotification);
        }

        auto syncSwatches = [] (std::array<TextButton, 6>& row, juce::uint32 currentArgb)
        {
            for (auto& b : row)
            {
                const auto sw = static_cast<juce::uint32> (static_cast<int64> (b.getProperties()["swatch"]));
                b.setToggleState (currentArgb != 0 && currentArgb == sw, dontSendNotification);
            }
        };
        syncSwatches (primaryButtons, settings.primaryParticleArgb);
        syncSwatches (swarmButtons,   settings.swarmParticleArgb);
        syncSwatches (bedButtons,     settings.bedSpeakerArgb);
        syncSwatches (heightButtons,  settings.heightSpeakerArgb);

        midiChannelBtn.setButtonText (settings.midiChannel == 0 ? "Omni (All)"
                                                                : "Channel " + String (settings.midiChannel));
        sendLookAndFeelChange();
        repaint();
    }

    void notify()
    {
        settings.save();
        if (changed)
            changed (settings);
    }
};
}
