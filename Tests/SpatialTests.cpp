#include "SpatialPanner.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace orbitalis;

int main()
{
    SpatialPanner panner;
    SpatialPanner::Gains gains {};
    constexpr float rad = 0.01745329252f;
    for (int f = 0; f < numOutputFormats; ++f)
    {
        const auto& layout = getOutputFormatInfo (f);
        const auto check = [&] (bool ok, const char* what)
        {
            if (! ok)
            {
                std::cerr << layout.name << " failed " << what << '\n';
                std::exit (1);
            }
        };
        panner.configure (f);
        int tops = 0;
        int lfe = -1;
        std::array<bool, maxOutputChannels> seen {};
        for (int i = 0; i < layout.speakerCount; ++i)
        {
            const auto& s = layout.speakers[i];
            check (s.channel >= 0 && s.channel < layout.speakerCount && ! seen[s.channel], "channel map");
            seen[s.channel] = true;
            tops += s.isHeight;
            if (s.isLfe)
            {
                lfe = s.channel;
                continue;
            }
            panner.render (std::sin (rad * s.azimuthDegrees), std::tan (rad * s.elevationDegrees),
                           std::cos (rad * s.azimuthDegrees), gains);
            check (std::abs (gains[s.channel] - 1.0f) < 1e-5f, s.label);
        }
        for (int elevation : { -30, 0, 20, 45, 60, 89 })
        {
            SpatialPanner::Gains previous {};
            for (int a = -1800; a <= 1800; ++a)
            {
                const float angle = a * rad / 10;
                panner.render (std::sin (angle), std::tan (rad * elevation), std::cos (angle), gains);
                float power = 0;
                for (int i = 0; i < maxOutputChannels; ++i)
                {
                    const float g = gains[i];
                    check (std::isfinite (g) && g >= -1e-6f, "finite gain");
                    if (i == lfe || i >= layout.speakerCount)
                        check (g == 0, "unused output");
                    if (a > -1800)
                        check (std::abs (g - previous[i]) < 0.02f, "azimuth continuity");
                    power += g * g;
                }
                check (std::abs (power - 1) < 1e-5f, "power");
                previous = gains;
            }
        }
        // Exercise the float immediately below the first ring boundary.
        if (tops == 2)
        {
            for (float z : {-1.f,1.f})
            {
                panner.render(0,1,z,gains);
                float bed=0, top=0;
                for(int i=0;i<layout.speakerCount;++i)
                {
                    const auto& s=layout.speakers[i];
                    (s.isHeight?top:bed)+=gains[s.channel]*gains[s.channel];
                }
                check(std::abs(bed-0.5f)<1e-5f && std::abs(top-0.5f)<1e-5f,"front/rear anchor");
            }
            panner.render (1, 1, 1e-7f, gains);
            float power = 0;
            for (float gain : gains)
                power += gain * gain;
            check (std::abs (power - 1) < 1e-5f, "wrapped sector boundary");
        }
        if (tops > 0)
            for (float z : { -1e-5f, 0.0f, 1e-5f })
            {
                panner.render (0, 1, z, gains);
                for (const auto& s : layout.speakers)
                    if (s.isHeight)
                        check (std::abs (gains[s.channel] - 1 / std::sqrt (tops)) < 2e-5f, "zenith");
            }
        std::cout << layout.name << " passed\n";
    }
}
