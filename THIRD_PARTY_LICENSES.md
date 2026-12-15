# Third-party licenses

| Component | Inventory |
| --- | --- |
| JUCE 8.0.12 | Dual-licensed under AGPLv3 and commercial terms. [Upstream project and license](https://github.com/juce-framework/JUCE/tree/8.0.12) |
| Steinberg VST3 SDK bundled in JUCE | JUCE 8.0.12 includes the MIT-licensed VST3 SDK series introduced in JUCE 8.0.11. [JUCE change list](https://github.com/juce-framework/JUCE/blob/8.0.12/CHANGE_LIST.md) |
| LV2 support and related libraries | Bundled via JUCE. Notice coverage follows the bundled source directories. [JUCE LV2 SDK directory](https://github.com/juce-framework/JUCE/tree/8.0.12/modules/juce_audio_processors_headless/format_types/LV2_SDK) |
| Neural Amp Modeler Core v0.5.4 | MIT. Cyfrin Tone uses the classic WaveNet and A2 engines and the LSTM engine with a local build-time real-time adaptation. [Pinned NAM source](https://github.com/sdatkinson/NeuralAmpModelerCore/tree/v0.5.4) |
| Eigen | MPL-2.0 for the headers used by the NAM build. [Eigen licensing](https://libeigen.gitlab.io/eigen/docs-nightly/TopicLicensing.html) |
| nlohmann/json | MIT. [Upstream license](https://github.com/nlohmann/json/blob/v3.11.3/LICENSE.MIT) |
| Signalsmith Linear 0.6.6 | MIT. Chordline uses the vendored FFT header. [Pinned upstream source](https://github.com/Signalsmith-Audio/linear/tree/0.6.6) · [Included license](third-party/signalsmith-linear/LICENSE.txt) |
| Lucide 0.468.0 | Four ISC-licensed SVG icons for Recorder. [Pinned upstream source](https://github.com/lucide-icons/lucide/tree/0.468.0) · [Included license](third-party/lucide/LICENSE.txt) |
| Blender | Build-time rendering software. Original geometry, materials and artwork are generated from the project script. [Blender licensing](https://www.blender.org/about/license/) |
| FreePats FSBS Electric Guitar Direct | CC0 1.0. The example and regression fixture arrange several direct samples from the bridge pickup edition. [Original sample library and license](https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html#fsbs-electric-guitar-direct) |
| pluginval 1.0.4 | Development tool only. [Upstream license](https://github.com/Tracktion/pluginval/blob/v1.0.4/LICENSE.md) |

The factory cabinet response is synthesized in this codebase. No third-party model capture is bundled. The host supplies system fonts. Release distribution requires a project license decision and verification of all required notices, including the full license texts.

Performance video, camera microphone capture, and MP3 export use the user's FFmpeg executable as an external runtime dependency. Packaging an FFmpeg binary with Cyfrin Tone would require verifying the license of that binary's configuration, including enabled codecs and libraries. [FFmpeg licensing](https://ffmpeg.org/legal.html)
