# Development

## Recorder development

Use an independent Release build tree when another checkout supplied the cached JUCE or NAM path. Build the standalone app and the recorder test targets after changes to capture, playback, editing or export. On Linux include [project-crash](TESTING.md#interrupted-capture-and-metadata-replacement) for journal, checkpoint and manifest changes. Its rename interception is confined to the test executable. Run the [V2 regression](TESTING.md#multitrack-v2-regression) and use fresh output folders for retained fixtures. The Linux quota test temporarily changes the test process file size limit. Leave the full-volume and process-interruption exercises on disposable storage.

## Toolchain

Use CMake 3.22+, a C++20 compiler and Ninja. Install Eigen 3.4+ and nlohmann/json 3.11+ for the NAM backend. The first Linux build used Ubuntu 24.04, GCC 13.3, CMake 3.28 and Ninja 1.11.

On Ubuntu:

```sh
sudo apt-get install ninja-build libasound2-dev libfreetype6-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
  libxrender-dev libeigen3-dev nlohmann-json3-dev
```

On macOS, install Xcode command-line tools and use Homebrew for Ninja, Eigen and nlohmann/json. On Windows, build from an x64 Visual Studio 2022 Developer PowerShell with Ninja and use vcpkg for Eigen and nlohmann/json. Set `CMAKE_TOOLCHAIN_FILE` to vcpkg's CMake toolchain on the first Windows configure.

The desktop build pins JUCE 8.0.12 and NAM Core v0.5.4 with archive hashes. Supply `-DCYFRIN_JUCE_SOURCE=/path/to/JUCE` and `-DCYFRIN_NAM_SOURCE=/path/to/NAM` to use local sources. Set `CMAKE_PREFIX_PATH` when the Eigen or JSON packages are installed outside the system prefix. Use `-DCYFRIN_ENABLE_NAM=OFF` for a JUCE desktop build without the capture importer.

Build an unsigned Linux archive with `cpack --config build/desktop/CPackConfig.cmake -C Release -B out/packages`. CPack selects DragNDrop on macOS and ZIP on Windows. The macOS and Windows package definitions require native validation.

## Add a new rack effect

1. Implement the processor under the appropriate family in `src/features/effects`. Prepare delay lines, convolution partitions, and scratch memory before processing. Specify input units and smoothing in the parameter definition or DSP contract as appropriate.
2. Register the controls in `src/core/parameters` and the primary and duplicate slots in `src/core/graph/Rack.h`. Preserve existing stable host IDs, slot identities, parameter order, and the historical preset layout limits. Update state version handling in `Processor.cpp` when a new layout must be distinguished.
3. Add the processor to each `Engine` bank and wire preparation, configuration, and sample processing. Check effect-preset serialization, routing latency, tail behavior, and both slots where those concerns apply.
4. Register the device in `src/ui/hardware/StudioDevices.h` and map its artwork and controls in the hardware manifest. Add new source files and assets to the appropriate CMake target. [Hardware asset pipeline](HARDWARE_ASSET_PIPELINE.md)
5. Exercise the signal behavior in the portable DSP suite and use the desktop suite for host parameter IDs and rig recall. State the units for test inputs and tolerances. [DSP design](DSP_DESIGN.md) · [Verification](TESTING.md)

## Commenting conventions

Use short inline comments for invariants, timing, ownership, compatibility, or the reason for a non-obvious operation. For public interfaces with constraints, use Doxygen-compatible comments and add tags such as `@param`, `@pre`, or `@throws` where callers need the contract. Describe thread ownership explicitly when an interface spans the audio callback, message thread, or a worker. Keep detailed algorithm derivations and development workflows in the corresponding design documents. [Architecture](ARCHITECTURE.md)

## Verification

```sh
cmake --preset core && cmake --build --preset core && ctest --preset core
cmake --preset sanitized && cmake --build --preset sanitized && ctest --preset sanitized
python3 tools/blender/validate_assets.py
```

See [testing](TESTING.md) for host checks and [the hardware pipeline](HARDWARE_ASSET_PIPELINE.md) for rendering. [JUCE Linux dependencies](https://github.com/juce-framework/JUCE/blob/8.0.12/docs/Linux%20Dependencies.md)

The desktop `recording-project` test exercises project persistence, offline export, and the standalone audio callback with deterministic stereo input. Run it after changing arrangement playback or sharing a Recorder capture tap. [Multitrack verification](TESTING.md#multitrack-project-verification)
