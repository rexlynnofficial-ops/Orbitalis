#pragma once

#include <cstddef>

#include <array>

namespace orbitalis
{
    // Output layout follows the host/track, not an internal selector. The host
    // negotiates one of these bus layouts and we pan into exactly that layout.
    //
    // Channel order is JUCE's AudioChannelSet order (ascending ChannelType), which
    // is also the order of the AudioBuffer handed to processBlock by the VST3
    // wrapper. That order is not always the same as the order in the
    // AudioChannelSet::create* initializer lists: e.g. in 7.1.4/7.1.6/9.1.6 the
    // top front/rear channels come before the rear surrounds, and top side comes
    // last, because those channel types have higher enum values.
    enum class OutputFormat : int
    {
        stereo = 0,
        lcr,
        quad,
        surround51,
        surround512,
        surround514,
        surround71,
        surround712,
        surround714,
        surround716,
        surround91,
        surround912,
        surround914,
        surround916
    };

    constexpr int numOutputFormats = 14;
    constexpr int maxOutputChannels = 16;
    constexpr int defaultOutputFormatIndex = 3; // 5.1, used only as initial fallback

    struct OutputSpeaker
    {
        int channel = 0;                 // buffer channel index, 0-based
        const char* label = "";          // short label shown in the UI
        float azimuthDegrees = 0.0f;     // 0 = front, +90 = right, CW
        float elevationDegrees = 0.0f;   // 0 = bed, positive = height
        bool isHeight = false;
        bool isLfe = false;
    };

    struct OutputFormatInfo
    {
        const char* name = "";
        int speakerCount = 0;
        std::array<OutputSpeaker, maxOutputChannels> speakers {};
    };

    // Speaker positions. The left/right convention is +X = right, +Z = front:
    // 330 = front-left, 30 = front-right. Heights use 45 degrees.
    inline const std::array<OutputFormatInfo, numOutputFormats>& outputFormats() noexcept
    {
        static const std::array<OutputFormatInfo, numOutputFormats> formats {{
            // Stereo
            { "Stereo", 2, {{
                { 0, "L", 330.0f, 0.0f, false, false },
                { 1, "R",  30.0f, 0.0f, false, false }
            }} },

            // LCR: buffer order L, R, C
            { "LCR", 3, {{
                { 0, "L", 330.0f, 0.0f, false, false },
                { 1, "R",  30.0f, 0.0f, false, false },
                { 2, "C",   0.0f, 0.0f, false, false }
            }} },

            // Quad: buffer order L, R, Ls, Rs
            { "Quad", 4, {{
                { 0, "L",  330.0f, 0.0f, false, false },
                { 1, "R",   30.0f, 0.0f, false, false },
                { 2, "Ls", 250.0f, 0.0f, false, false },
                { 3, "Rs", 110.0f, 0.0f, false, false }
            }} },

            // 5.1: buffer order L, R, C, LFE, Ls, Rs
            { "5.1", 6, {{
                { 0, "L",  330.0f, 0.0f, false, false },
                { 1, "R",   30.0f, 0.0f, false, false },
                { 2, "C",    0.0f, 0.0f, false, false },
                { 3, "LFE",  0.0f, 0.0f, false, true  },
                { 4, "Ls", 250.0f, 0.0f, false, false },
                { 5, "Rs", 110.0f, 0.0f, false, false }
            }} },

            // 5.1.2: L, R, C, LFE, Ls, Rs, Tsl, Tsr
            { "5.1.2", 8, {{
                { 0, "L",  330.0f, 0.0f, false, false },
                { 1, "R",   30.0f, 0.0f, false, false },
                { 2, "C",    0.0f, 0.0f, false, false },
                { 3, "LFE",  0.0f, 0.0f, false, true  },
                { 4, "Ls", 250.0f, 0.0f, false, false },
                { 5, "Rs", 110.0f, 0.0f, false, false },
                { 6, "Tsl", 270.0f, 45.0f, true, false },
                { 7, "Tsr",  90.0f, 45.0f, true, false }
            }} },

            // 5.1.4: L, R, C, LFE, Ls, Rs, Tfl, Tfr, Trl, Trr
            { "5.1.4", 10, {{
                { 0, "L",   330.0f, 0.0f, false, false },
                { 1, "R",    30.0f, 0.0f, false, false },
                { 2, "C",     0.0f, 0.0f, false, false },
                { 3, "LFE",   0.0f, 0.0f, false, true  },
                { 4, "Ls",  250.0f, 0.0f, false, false },
                { 5, "Rs",  110.0f, 0.0f, false, false },
                { 6, "Tfl", 315.0f, 45.0f, true, false },
                { 7, "Tfr",  45.0f, 45.0f, true, false },
                { 8, "Trl", 225.0f, 45.0f, true, false },
                { 9, "Trr", 135.0f, 45.0f, true, false }
            }} },

            // 7.1: L, R, C, LFE, Lss, Rss, Lsr, Rsr
            { "7.1", 8, {{
                { 0, "L",   330.0f, 0.0f, false, false },
                { 1, "R",    30.0f, 0.0f, false, false },
                { 2, "C",     0.0f, 0.0f, false, false },
                { 3, "LFE",   0.0f, 0.0f, false, true  },
                { 4, "Lss", 270.0f, 0.0f, false, false },
                { 5, "Rss",  90.0f, 0.0f, false, false },
                { 6, "Lsr", 225.0f, 0.0f, false, false },
                { 7, "Rsr", 135.0f, 0.0f, false, false }
            }} },

            // 7.1.2: L, R, C, LFE, Lss, Rss, Lsr, Rsr, Tsl, Tsr
            { "7.1.2", 10, {{
                { 0, "L",   330.0f, 0.0f, false, false },
                { 1, "R",    30.0f, 0.0f, false, false },
                { 2, "C",     0.0f, 0.0f, false, false },
                { 3, "LFE",   0.0f, 0.0f, false, true  },
                { 4, "Lss", 270.0f, 0.0f, false, false },
                { 5, "Rss",  90.0f, 0.0f, false, false },
                { 6, "Lsr", 225.0f, 0.0f, false, false },
                { 7, "Rsr", 135.0f, 0.0f, false, false },
                { 8, "Tsl", 270.0f, 45.0f, true, false },
                { 9, "Tsr",  90.0f, 45.0f, true, false }
            }} },

            // 7.1.4: enum order is L, R, C, LFE, Lss, Rss, Tfl, Tfr, Trl, Trr, Lsr, Rsr
            { "7.1.4", 12, {{
                { 0,  "L",   330.0f, 0.0f, false, false },
                { 1,  "R",    30.0f, 0.0f, false, false },
                { 2,  "C",     0.0f, 0.0f, false, false },
                { 3,  "LFE",   0.0f, 0.0f, false, true  },
                { 4,  "Lss", 270.0f, 0.0f, false, false },
                { 5,  "Rss",  90.0f, 0.0f, false, false },
                { 6,  "Tfl", 315.0f, 45.0f, true, false },
                { 7,  "Tfr",  45.0f, 45.0f, true, false },
                { 8,  "Trl", 225.0f, 45.0f, true, false },
                { 9,  "Trr", 135.0f, 45.0f, true, false },
                { 10, "Lsr", 225.0f, 0.0f, false, false },
                { 11, "Rsr", 135.0f, 0.0f, false, false }
            }} },

            // 7.1.6: enum order is L, R, C, LFE, Lss, Rss, Tfl, Tfr, Trl, Trr, Lsr, Rsr, Tsl, Tsr
            { "7.1.6", 14, {{
                { 0,  "L",   330.0f, 0.0f, false, false },
                { 1,  "R",    30.0f, 0.0f, false, false },
                { 2,  "C",     0.0f, 0.0f, false, false },
                { 3,  "LFE",   0.0f, 0.0f, false, true  },
                { 4,  "Lss", 270.0f, 0.0f, false, false },
                { 5,  "Rss",  90.0f, 0.0f, false, false },
                { 6,  "Tfl", 315.0f, 45.0f, true, false },
                { 7,  "Tfr",  45.0f, 45.0f, true, false },
                { 8,  "Trl", 225.0f, 45.0f, true, false },
                { 9,  "Trr", 135.0f, 45.0f, true, false },
                { 10, "Lsr", 225.0f, 0.0f, false, false },
                { 11, "Rsr", 135.0f, 0.0f, false, false },
                { 12, "Tsl", 270.0f, 45.0f, true, false },
                { 13, "Tsr",  90.0f, 45.0f, true, false }
            }} },

            // 9.1 (Dolby bed): L, R, C, LFE, Lss, Rss, Lsr, Rsr, Lw, Rw
            { "9.1", 10, {{
                { 0, "L",   330.0f, 0.0f, false, false },
                { 1, "R",    30.0f, 0.0f, false, false },
                { 2, "C",     0.0f, 0.0f, false, false },
                { 3, "LFE",   0.0f, 0.0f, false, true  },
                { 4, "Lss", 270.0f, 0.0f, false, false },
                { 5, "Rss",  90.0f, 0.0f, false, false },
                { 6, "Lsr", 225.0f, 0.0f, false, false },
                { 7, "Rsr", 135.0f, 0.0f, false, false },
                { 8, "Lw",  300.0f, 0.0f, false, false },
                { 9, "Rw",   60.0f, 0.0f, false, false }
            }} },

            // 9.1.2: L, R, C, LFE, Lss, Rss, Lsr, Rsr, Lw, Rw, Tsl, Tsr
            { "9.1.2", 12, {{
                { 0,  "L",   330.0f, 0.0f, false, false },
                { 1,  "R",    30.0f, 0.0f, false, false },
                { 2,  "C",     0.0f, 0.0f, false, false },
                { 3,  "LFE",   0.0f, 0.0f, false, true  },
                { 4,  "Lss", 270.0f, 0.0f, false, false },
                { 5,  "Rss",  90.0f, 0.0f, false, false },
                { 6,  "Lsr", 225.0f, 0.0f, false, false },
                { 7,  "Rsr", 135.0f, 0.0f, false, false },
                { 8,  "Lw",  300.0f, 0.0f, false, false },
                { 9,  "Rw",   60.0f, 0.0f, false, false },
                { 10, "Tsl", 270.0f, 45.0f, true, false },
                { 11, "Tsr",  90.0f, 45.0f, true, false }
            }} },

            // 9.1.4: enum order is L, R, C, LFE, Lss, Rss, Tfl, Tfr, Trl, Trr, Lsr, Rsr, Lw, Rw
            { "9.1.4", 14, {{
                { 0,  "L",   330.0f, 0.0f, false, false },
                { 1,  "R",    30.0f, 0.0f, false, false },
                { 2,  "C",     0.0f, 0.0f, false, false },
                { 3,  "LFE",   0.0f, 0.0f, false, true  },
                { 4,  "Lss", 270.0f, 0.0f, false, false },
                { 5,  "Rss",  90.0f, 0.0f, false, false },
                { 6,  "Tfl", 315.0f, 45.0f, true, false },
                { 7,  "Tfr",  45.0f, 45.0f, true, false },
                { 8,  "Trl", 225.0f, 45.0f, true, false },
                { 9,  "Trr", 135.0f, 45.0f, true, false },
                { 10, "Lsr", 225.0f, 0.0f, false, false },
                { 11, "Rsr", 135.0f, 0.0f, false, false },
                { 12, "Lw",  300.0f, 0.0f, false, false },
                { 13, "Rw",   60.0f, 0.0f, false, false }
            }} },

            // 9.1.6: enum order is L, R, C, LFE, Lss, Rss, Tfl, Tfr, Trl, Trr, Lsr, Rsr, Lw, Rw, Tsl, Tsr
            { "9.1.6", 16, {{
                { 0,  "L",   330.0f, 0.0f, false, false },
                { 1,  "R",    30.0f, 0.0f, false, false },
                { 2,  "C",     0.0f, 0.0f, false, false },
                { 3,  "LFE",   0.0f, 0.0f, false, true  },
                { 4,  "Lss", 270.0f, 0.0f, false, false },
                { 5,  "Rss",  90.0f, 0.0f, false, false },
                { 6,  "Tfl", 315.0f, 45.0f, true, false },
                { 7,  "Tfr",  45.0f, 45.0f, true, false },
                { 8,  "Trl", 225.0f, 45.0f, true, false },
                { 9,  "Trr", 135.0f, 45.0f, true, false },
                { 10, "Lsr", 225.0f, 0.0f, false, false },
                { 11, "Rsr", 135.0f, 0.0f, false, false },
                { 12, "Lw",  300.0f, 0.0f, false, false },
                { 13, "Rw",   60.0f, 0.0f, false, false },
                { 14, "Tsl", 270.0f, 45.0f, true, false },
                { 15, "Tsr",  90.0f, 45.0f, true, false }
            }} }
        }};

        return formats;
    }

    inline int clampOutputFormatIndex (int index) noexcept
    {
        return index < 0 ? 0 : (index >= numOutputFormats ? numOutputFormats - 1 : index);
    }

    inline const OutputFormatInfo& getOutputFormatInfo (int index) noexcept
    {
        return outputFormats()[(std::size_t) clampOutputFormatIndex (index)];
    }

}
