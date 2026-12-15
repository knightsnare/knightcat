# Knightcat

Knightcat is a tape echo plugin (VST3 / AU) by **Knightsnare**, inspired by the WEM Copicat IC300. It models the machine at circuit level: the record and playback stages, the tape and heads, and the wow, flutter and wandering speed of a real transport. On screen, the tape moves.

- Three playback heads (S, M, L): use them one at a time or together.
- INPUT, SWELL, FEEDBACK and OUTPUT. SPEED runs from half to double the original, and PITCH covers ±24 semitones.
- Every preset sets its own tape character (wow, flutter, hiss, age, dropouts and tone), from a clean studio deck to a worn 80s cassette.
- A reverb section with 57 reverbs (rooms, halls, plates, springs and more), each with TIME, SIZE and DRY/WET.
- 300 factory presets in three sections (COMBO, DELAY and TAPE FX), plus your own user presets.

All of the sound is Knightcat's own code. It contains no samples or impulse responses.

## Get Knightcat

**Ready-to-use installers.** Signed and notarised for Mac, plus Windows and Linux, are available for $5 at [knightsnare.com](https://knightsnare.com). Buying a copy is what keeps Knightcat developed.

**Build it yourself.** It's free under the licences below.

## Building

You need CMake 3.22+ and a C++17 compiler. JUCE 8.0.10 is downloaded automatically on the first build.

### macOS installer

Use the script from the repository root. You can skip the manual CMake steps below.

```sh
./make_installer.sh
```

The script builds the AU and VST3 plugins for both Apple Silicon and Intel, even if you've already built for just one architecture. Double-click the `.pkg` to install.

For local testing, the script creates an unsigned installer unless it finds both Developer ID certificates (Application and Installer). With both certificates, it signs the plugins and installer. For notarisation, set up the `knightsnare-notary` keychain profile as described at the top of the script.

### Manual build

These commands build the plugins and standalone app without packaging an installer.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The plugins end up in `build/Knightcat_artefacts/Release/`.

**Linux** also needs these packages:

```
sudo apt-get install libasound2-dev libfreetype6-dev libfontconfig1-dev libx11-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxcomposite-dev libxext-dev libgl1-mesa-dev
```

**Tests.** Configure with `-DKC_BUILD_TESTS=ON` and run `KnightcatDspTest`. It checks delay times, levels and runaway feedback, then runs a 20-second stress test.

**Presets.** `Source/Presets.h` is generated. Edit `tools/make_presets.py` and run it from the repository root.

## Contributing

Bug reports and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

**Code.** Knightcat is free software. You can redistribute it and/or modify it under the terms of the GNU Affero General Public License, version 3 or later. See [LICENSE](LICENSE). It's built with [JUCE](https://juce.com), used here under the AGPLv3, and the VST3 SDK (MIT).

**Artwork.** The panel, knobs, tape and everything else in `Resources/` is covered by a separate licence. You're free to change the look for your own use, but a new look can only be shared publicly once Knightsnare has approved it. See [ARTWORK-LICENSE.md](ARTWORK-LICENSE.md).

**Names and logo.** "Knightcat", "Knightsnare" and their logos are not covered by either licence. If you distribute a modified version, please give it a different name so people aren't confused about where it came from.

WEM and Copicat are trademarks of their respective owners. They're named only to describe the style of the sound, and Knightcat is not affiliated with them.

Copyright © 2026 Knightsnare
