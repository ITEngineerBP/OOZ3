# OOZ3

A wavetable and layered synthesizer plugin (VST3, plus AU on macOS), written in C++ with [JUCE](https://juce.com). It's tuned for hip hop and trap production: 808s with real slides, layered sample + synth sounds, and a 293-preset factory library.

> Status: v0.3.0. Windows and macOS builds, validated with pluginval at strictness 10.

![OOZ3 main screen](docs/main.png)

## Features

**Sound engine**
- Two wavetable oscillators with 12 wavetables, morphing position, and up to 16-voice unison. Plus a sub oscillator, noise, and FM from Osc B to Osc A.
- A sample oscillator (WAV / AIFF / FLAC / OGG, drag and drop) with root key, tuning, start point and looping.
- Layers: Osc A, Osc B and the sample each get their own key zone, velocity range and pan.
- Filter: 8 types (state-variable and ladder) with drive, envelope amount and key tracking.
- Poly, Mono and Legato voice modes, with glide, an 808-style "slide on overlap" option and a pitch-bend range.

**Modulation**
- 3 envelopes and 2 LFOs (6 shapes, free or tempo-synced).
- An 8-slot modulation matrix. You can also drag a source chip onto any knob to route it.
- An arpeggiator (5 modes, tempo-synced, 1–4 octaves) that follows the host transport.

**Effects and output**
- Distortion (2x oversampled), chorus, tempo-synced ping-pong delay, and reverb.
- A built-in safety limiter. Live spectrum, oscilloscope and meters.

**Presets and browsing**
- 293 factory presets in 16 categories (808, keys, pads, plucks, bells, strings and more), level-matched.
- A sound browser with categories, search and click-to-audition. Save your own presets to `Documents/OOZ3/Presets`.
- A resizable interface (75–200%).

![Sound browser](docs/browser.png)

## Engineering notes

- **Automated tests:** `OOZ3Tests` drives the synth, arpeggiator and effects at extreme settings and renders every factory preset offline. It fails on NaN/Inf output, silence or runaway peaks. It also checks glide and legato pitch, click-free note release and voice stealing, key zones, and that nothing is left ringing after all-notes-off. `OOZ3Snapshot` renders the UI to PNG at several sizes for visual review.
- **Host compatibility:** validated with [pluginval](https://github.com/Tracktion/pluginval) at strictness level 10, including randomised parameter soak runs. Saved state round-trips exactly, and old preset names are migrated so existing projects keep loading.
- **CI/CD:** a GitHub Actions workflow builds a universal (arm64 + x86_64) macOS VST3 + AU. It also builds a `.pkg` installer, test-installs it on the runner, validates the installed plugins with pluginval and `auval`, and publishes a release on `mac-*` tags.

## Building

**Windows:** Visual Studio 2022 (C++ workload), CMake 3.25+, Git.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The plugin is written to `build/OOZ3_artefacts/Release/VST3/OOZ3.vst3`. A standalone app is also built.

**macOS:** run `scripts/build-mac.sh` (Xcode command-line tools, CMake). It produces a universal VST3 + AU and an installer in `dist/`.

**Factory samples:** the one-shot library used by 11 presets comes from third-party drum kits, so it isn't in this repo. Builds and tests work without it, and those presets play their synth layers only. To use your own library, put one-shots in `Samples/<Category>/` before building.

**Tests:** build the `OOZ3Tests` target and run `build/OOZ3Tests_artefacts/Release/OOZ3Tests.exe`.

## How it was built

I designed and directed this project, and wrote it with Claude Code as an AI pair programmer. I set the features, sound design targets and UI direction, tested every build in FL Studio, and decided what shipped.

## License

AGPL-3.0 (see [LICENSE](LICENSE)). JUCE is used under its AGPLv3 option.
