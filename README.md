# GENNY
Sega Genesis/Megadrive YM2612/SN76489 Emulation in the form of a VST/FL Plugin!

## Linux Port (VST2 .so native)

This repository has been forked and ported to Linux native VST2 plugin format.

### Building from source

```bash
cd genny/linux
cmake -S . -B build -G Ninja
cmake --build build --target Genny
# Output: genny/linux/build/Genny.so
```

### Installation

Copy the built `.so` and resource folder to your VST plugins directory:

```bash
mkdir -p ~/.vst/genny
cp genny/linux/build/Genny.so ~/.vst/genny/
cp -r Genny/res ~/.vst/genny/res/
```

Or use the provided build in `genny/linux/build/`.

### Usage

The plugin is detected automatically by Carla, REAPER, and other VST2 hosts.

- **Plugin name**: `Genny`
- **Category**: `synth`
- **Audio outputs**: 2
- **Parameters**: 122
- **Programs**: 165

### GUI

The plugin features a native X11 GUI that opens when the host calls `editOpen`. Tested with `DISPLAY=:0`.

### Known capabilities

- FM synthesis (YM2612) with 4-operator FM
- SN76489 PSG channel
- DAC/PCM sample playback
- 122 parameters, 165 presets
- MIDI input support
- Chunk save/restore

### Build configuration

The port uses:
- CMake + Ninja build system
- VST2.4 SDK
- VSTGUI 4.10 (vendored, Linux backend with X11/Cairo/XCB)
- `-D__cdecl= -D__stdcall=` to strip Windows calling conventions
- `BUILD_VST=1 LINUX=1` flags
- Resource path resolution via `GENNY_RESOURCE_PATH` env var, or neighboring `res/` directory, or `~/.vst`, or `/usr/share/genny`

### Bug fixes in this port

- `Genny2612::update()`: `fullStop()` moved from lazy initialization in `update()` to `initialize()`, preventing notes triggered in the same `processReplacing` cycle from being killed
- 32-bit truncation of `long` constants (`gdacVersion1/2/3/Current/Max`, `kVersionIndicator1`) to match MSVC Windows behavior and correct GDAC/sampleRate parsing
- Anti-loop guards in `WaveData::reprocess` and `Resampler::Fir_Resampler_avail` (sample rate <= 0 or size <= 0 checks)
- Resource ID mapping via `GennyResourceMap.inc` (115 entries) + `genny-resources` helper

### Credits

Original project: https://github.com/superjoebob/genny
Ported to Linux by: near and Neomotron 3.5 Lightning  
