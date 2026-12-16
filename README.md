# Orbitalis

JUCE / C++17 spatial motion VST3 for stereo and surround layouts through 9.1.6.
The hardware UI revision is 1.1. The plug-in identity remains ORBL/ORB1, version 1.0.0.

## Core tests

Use CMake 3.22 or newer and a C++17 compiler.

```sh
cmake -S . -B build/core -DORBITALIS_CORE_ONLY=ON
cmake --build build/core --parallel
ctest --test-dir build/core --output-on-failure
```

## macOS ARM64 integration

Supply a local JUCE checkout. Disable system installation for development builds.

```sh
cmake -S . -B build/dev -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DJUCE_PATH=/path/to/JUCE -DORBITALIS_HOST_TEST=ON -DORBITALIS_INSTALL_RELEASE=OFF
cmake --build build/dev --config Release --parallel
ctest --test-dir build/dev -C Release --output-on-failure
```

## Collaboration

Branch from main and open a pull request. Include a reproduction, host, sample rate, layout, and test results for audio changes. Preserve parameter IDs and state compatibility. Keep build artifacts and local SDKs out of Git.

## Open listening issue

Stereo headphones, Init Orbit, one voice, no modifiers. Listen near 350 degrees. At 48 kHz, 240 frames per block and 1 kHz input the offline summed channel power stayed within 0.000005 dB. Compare perceived loudness with the recorded stereo output in Live before changing the panning law. The current stereo speaker anchors are at ±30 degrees.
