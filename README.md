# OOZ3

An open-source wavetable and layered synthesizer plugin (VST3), built with [JUCE](https://juce.com).

> Status: in development (v0.3.0).

## Features

- **Two wavetable oscillators** (sine / triangle / saw / square morph, band-limited mipmaps) with up to 16-voice unison, plus a sub oscillator and noise
- **Sample oscillator**: load or drag in a WAV / AIFF / FLAC / OGG file, with root key, tuning, start point and looping
- **Layers**: Osc A, Osc B and the sample each have their own key range, velocity range and pan
- **Filter**: 8 types (SVF and ladder), drive, envelope amount and key tracking
- **Modulation**: 3 envelopes, 2 LFOs (6 shapes, free or tempo-synced, retrigger), and an 8-slot mod matrix with 9 sources and 18 destinations
- **Arpeggiator**: 5 modes, tempo-synced rates, 1-4 octaves, gate length; follows the host transport
- **Effects**: distortion (2x oversampled, 3 curves), chorus, tempo-synced ping-pong delay, reverb
- **Presets**: 21 factory presets, plus saving your own to `Documents/OOZ3/Presets`
- Resizable "Toxic Ooze" interface (75-200%)

## Building (Windows)

Requirements: Visual Studio 2022 (or Build Tools) with the C++ workload, CMake 3.25+, Git.

```
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

The VST3 is written to `build/OOZ3_artefacts/Release/VST3/OOZ3.vst3`.

Offline DSP tests: build the `OOZ3Tests` target and run `build/OOZ3Tests_artefacts/Release/OOZ3Tests.exe`.

## License

AGPL-3.0 (see `LICENSE`).
