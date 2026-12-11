# Development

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

## Verification

```sh
cmake --preset core && cmake --build --preset core && ctest --preset core
cmake --preset sanitized && cmake --build --preset sanitized && ctest --preset sanitized
python3 tools/blender/validate_assets.py
```

See [testing](TESTING.md) for host checks and [the hardware pipeline](HARDWARE_ASSET_PIPELINE.md) for rendering. [JUCE Linux dependencies](https://github.com/juce-framework/JUCE/blob/8.0.12/docs/Linux%20Dependencies.md)
