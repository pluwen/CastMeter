# CastMeter

[![CI](https://github.com/pluwen/castmeter/actions/workflows/ci.yml/badge.svg)](https://github.com/pluwen/castmeter/actions/workflows/ci.yml)

English | [简体中文](README.zh-CN.md)

A loudness meter plugin (EBU R128 / LUFS): a pure measurement tool — audio passes through untouched.
Built for OBS (VST3 filter), compatible with mainstream DAWs such as Reaper, and also available as a
Standalone app. Made for live streaming, podcasting, and mix monitoring.

<p align="center">
  <img src="docs/images/screenshot-main.png" alt="CastMeter main window (Standalone, dark theme)" width="800">
</p>

## Features

- **EBU R128 / ITU-R BS.1770 measurement**: M (Momentary) / S (Short-term) / I (Integrated)
  loudness, plus TruePeak / SamplePeak
- **Dynamics metrics**: LRA (Loudness Range, EBU Tech 3342), PLR, PSR, Crest, integration time
- **Visualization**: M/S history curves (1–30 min, hover readout), M/S and L/R bar meters,
  target line (±1 LU amber band), banded colors (over-target warning)
- **Streaming-friendly**: target presets (-14 / -16 / -23 LUFS), scale range switching (-50 / -60),
  reset button (optional auto-reset on playback; off by default in OBS), data survives window closing
- **UI**: dark/light theme, 中文/English switch, HiDPI, window size saved with the host project
- **Standalone extras**: output mute (prevents feedback howling, inside the settings dialog),
  always-on-top, first-launch guide, device/window memory
- **Settings dialog**: infrequent settings — language, theme, scale, PSR/Crest rows, auto-reset —
  consolidated into one dialog
- **Formats**: VST3 plugin + Standalone app; Windows / macOS

## Platform status

| Platform | VST3 | Standalone | Tests |
| --- | --- | --- | --- |
| Windows 10/11 (MSVC v143) | ✅ | ✅ | ✅ 29 cases / 3521 assertions |
| macOS 11+ (Apple Clang) | ✅ | ✅ | ✅ |

## Quick start

CMake Presets are recommended (they pick the right generator and options per platform):

```sh
cmake --preset windows-release       # or macos-release
cmake --build --preset windows-release
ctest --preset windows-release       # 29 cases / 3521 assertions
```

Manual commands (same as CI, works on both platforms):

```sh
cmake -S . -B build -DCASTMETER_COPY_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

> Windows note: the build path must be pure ASCII (checked automatically at configure time);
> see [docs/BUILD.md](docs/BUILD.md) for details.

Build outputs:

- VST3: `build/CastMeter_artefacts/Release/VST3/CastMeter.vst3`
- Standalone: `build/CastMeter_artefacts/Release/Standalone/` (`CastMeter.app` on macOS,
  `CastMeter.exe` on Windows)

Dependencies (fetched automatically via FetchContent, no manual install needed):

| Dependency | Version |
| --- | --- |
| JUCE | 9.0.7 |
| libebur128 | v1.2.6 |
| Catch2 | v3.16.1 (tests only) |

## Documentation

> Docs are currently written in Chinese.

| Doc | Contents |
| --- | --- |
| [docs/BUILD.md](docs/BUILD.md) | Build guide: toolchain setup, Windows/macOS steps, build options, known issues |
| [docs/USAGE.md](docs/USAGE.md) | Usage: metric meanings, parameter reference, OBS/Reaper setup, virtual audio cable routing, FAQ |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Architecture: module layout, threading model and data flow, key mechanisms, test coverage |

## Design goals

- Zero allocation, zero locks on the audio thread: the measurement core resets via a
  double-buffered slot swap; snapshots travel through a lock-free SPSC queue
- Static runtime linking (no VC Redist needed on Windows; macOS deployment target 11.0)
- UI CPU usage < 2% @30fps: curve decimation + preallocated vertex arrays, only repaints itself

## License

- This project's code is released under the [MIT License](LICENSE), Copyright (c) 2026 pluwen
- ⚠️ Note: the JUCE framework is **dual-licensed under AGPLv3 / commercial terms**. Plugins built
  and distributed with JUCE must comply with its licensing (AGPLv3 generally applies to open-source
  use; closed-source/commercial use requires a JUCE commercial license, see juce.com)
- libebur128 (MIT) and Catch2 (BSL-1.0): keep their respective license notices when
  redistributing the source
