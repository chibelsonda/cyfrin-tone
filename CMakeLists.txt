cmake_minimum_required(VERSION 3.22)
project(CyfrinTone VERSION 0.1.0 LANGUAGES C CXX)

option(CYFRIN_BUILD_DESKTOP "Build native JUCE standalone and plug-in formats" ON)
option(CYFRIN_ENABLE_NAM "Enable bounded LSTM, WaveNet, and A2 support through Neural Amp Modeler Core" ${CYFRIN_BUILD_DESKTOP})
set(CYFRIN_NAM_SOURCE "" CACHE PATH "Local checkout of Neural Amp Modeler Core v0.5.4")
option(CYFRIN_ENABLE_JACK "Enable the optional JACK backend on Linux when headers are available" ON)
option(CYFRIN_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
set(CYFRIN_JUCE_SOURCE "" CACHE PATH "Local checkout of JUCE 8.0.12")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CYFRIN_SANITIZE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_link_options(-no-pie)
    endif()
endif()

add_library(cyfrin_core STATIC
    src/core/dsp/Convolver.cpp
    src/features/cabinets/CabinetModel.cpp
    src/core/dsp/DelayLine.cpp
    src/core/dsp/GranularPitchShift.cpp
    src/core/dsp/MonophonicPitchTracker.cpp
    src/core/dsp/SpectralFrames.cpp
    src/core/dsp/OctaveUp.cpp
    src/core/dsp/ReverseWindow.cpp
    src/core/dsp/DspPrimitives.cpp
    src/core/dsp/PeakingFilter.cpp
    src/core/dsp/PeakingStage.cpp
    src/core/dsp/ButterworthFilter.cpp
    src/core/dsp/ResonantStage.cpp
    src/core/dsp/WahResonator.cpp
    src/core/dsp/OversampledWaveshaper.cpp
    src/features/presets/EffectPreset.cpp
    src/features/looper/PerformanceLooper.cpp
    src/features/amplifiers/ValveAmplifier.cpp
    src/features/amplifiers/VintageCleanAmplifier.cpp
    src/features/amplifiers/BlackPanelAmplifier.cpp
    src/features/amplifiers/TweedAmplifier.cpp
    src/features/amplifiers/ModernGainAmplifier.cpp
    src/features/amplifiers/RedvaleAmplifier.cpp
    src/features/amplifiers/ClassAAmplifier.cpp
    src/features/amplifiers/VintageCrunchAmplifier.cpp
    src/features/amplifiers/ClassicRockAmplifier.cpp
    src/features/amplifiers/HotRoddedLeadAmplifier.cpp
    src/features/amplifiers/BoutiqueBluesAmplifier.cpp
    src/features/amplifiers/BoutiqueMelodicLeadAmplifier.cpp
    src/features/amplifiers/ProgressiveMetalAmplifier.cpp
    src/features/amplifiers/JazzCleanAmplifier.cpp
    src/features/amplifiers/AcousticPreamplifier.cpp
    src/features/amplifiers/BassAmplifier.cpp
    src/features/amplifiers/CircuitAmplifier.cpp
    src/features/cabinets/Cabinet.cpp
    src/features/effects/delay/StereoEcho.cpp
    src/features/effects/delay/DigitalDelay.cpp
    src/features/effects/delay/BucketBrigadeDelay.cpp
    src/features/effects/delay/TapeEcho.cpp
    src/features/effects/delay/PingPongDelay.cpp
    src/features/effects/delay/ReverseDelay.cpp
    src/features/effects/delay/MultiTapDelay.cpp
    src/features/effects/delay/DuckingDelay.cpp
    src/features/effects/delay/ModulatedDelay.cpp
    src/features/effects/delay/ShimmerDelay.cpp
    src/features/effects/drive/EmberDistortion.cpp
    src/features/effects/drive/TransparentOverdrive.cpp
    src/features/effects/drive/BluesOverdrive.cpp
    src/features/effects/drive/MidBoostOverdrive.cpp
    src/features/effects/drive/BritishDistortion.cpp
    src/features/effects/drive/HardClipDistortion.cpp
    src/features/effects/drive/ModernDistortion.cpp
    src/features/effects/drive/MetalDistortion.cpp
    src/features/effects/drive/SiliconFuzz.cpp
    src/features/effects/drive/GermaniumFuzz.cpp
    src/features/effects/drive/OctaveFuzz.cpp
    src/features/effects/drive/TubeSaturation.cpp
    src/features/effects/drive/TapeSaturation.cpp
    src/features/effects/drive/CleanCrunchDrive.cpp
    src/features/effects/drive/RedvaleDrive.cpp
    src/features/effects/dynamics/Compressor.cpp
    src/features/effects/dynamics/OpticalCompressor.cpp
    src/features/effects/dynamics/FetCompressor.cpp
    src/features/effects/dynamics/GuitarSustainer.cpp
    src/features/effects/dynamics/NoiseSuppressor.cpp
    src/features/effects/dynamics/VolumePedal.cpp
    src/features/effects/dynamics/Expander.cpp
    src/features/effects/dynamics/Limiter.cpp
    src/features/effects/dynamics/CleanBoost.cpp
    src/features/effects/dynamics/NoiseGate.cpp
    src/features/effects/dynamics/GateDynamics.cpp
    src/features/effects/dynamics/DetectorGate.cpp
    src/features/effects/dynamics/SoftGate.cpp
    src/features/effects/dynamics/AdaptiveGate.cpp
    src/features/effects/dynamics/QuietSpectrum.cpp
    src/features/effects/dynamics/Swell.cpp
    src/features/effects/filters/Equalizer.cpp
    src/features/effects/filters/GraphicEqualizer.cpp
    src/features/effects/filters/ToneStackEqualizer.cpp
    src/features/effects/pitch/Octaver.cpp
    src/features/effects/pitch/PitchShifter.cpp
    src/features/effects/pitch/Detune.cpp
    src/features/effects/pitch/Harmonizer.cpp
    src/features/effects/pitch/ExpressionPitch.cpp
    src/features/effects/pitch/SpectralPitchShift.cpp
    src/features/effects/pitch/PolyphonicPitch.cpp
    src/features/effects/pitch/Freeze.cpp
    src/features/effects/pitch/FeedbackSimulator.cpp
    src/features/effects/pitch/GuitarSynth.cpp
    src/features/effects/utility/StereoWidth.cpp
    src/features/effects/utility/PhaseInverter.cpp
    src/features/effects/utility/StereoBalance.cpp
    src/features/effects/utility/BranchMixer.cpp
    src/features/effects/utility/AbyRouter.cpp
    src/features/effects/filters/HighPassFilter.cpp
    src/features/effects/filters/LowPassFilter.cpp
    src/features/effects/filters/Wah.cpp
    src/features/effects/filters/AutoWah.cpp
    src/features/effects/filters/EnvelopeFilter.cpp
    src/features/effects/filters/ResonantFilter.cpp
    src/features/effects/filters/AcousticSimulator.cpp
    src/features/effects/filters/TenBandEqualizer.cpp
    src/features/effects/modulation/StereoChorus.cpp
    src/features/effects/modulation/AnalogChorus.cpp
    src/features/effects/modulation/DimensionChorus.cpp
    src/features/effects/modulation/RedvaleChorus.cpp
    src/features/effects/modulation/ThroughZeroFlanger.cpp
    src/features/effects/modulation/StereoFlanger.cpp
    src/features/effects/modulation/FourStagePhaser.cpp
    src/features/effects/modulation/MultiStagePhaser.cpp
    src/features/effects/modulation/StereoTremolo.cpp
    src/features/effects/modulation/HarmonicTremolo.cpp
    src/features/effects/modulation/StereoVibrato.cpp
    src/features/effects/modulation/RotarySpeaker.cpp
    src/features/effects/modulation/OpticalVibe.cpp
    src/features/effects/modulation/StereoAutoPan.cpp
    src/features/effects/reverb/Hall.cpp
    src/features/effects/reverb/Room.cpp
    src/features/effects/reverb/Plate.cpp
    src/features/effects/reverb/Spring.cpp
    src/features/effects/reverb/DiffusedReverbTank.cpp
    src/features/effects/reverb/Chamber.cpp
    src/features/effects/reverb/StereoRoomReflections.cpp
    src/features/effects/reverb/Cathedral.cpp
    src/features/effects/reverb/Ambient.cpp
    src/features/effects/reverb/ShimmerReverb.cpp
    src/features/effects/reverb/ReverseReverb.cpp
    src/features/effects/reverb/ConvolutionReverb.cpp
    src/core/audio/Engine.cpp
    src/core/audio/EnginePaths.cpp
    src/core/audio/EngineConvolution.cpp
    src/core/audio/EngineSpillover.cpp
    src/core/audio/TimeEffects.cpp
    src/core/audio/OfflinePresetRender.cpp
    src/features/neural-modeling/NamFile.cpp
    src/features/neural-modeling/NamModel.cpp
    src/features/neural-modeling/NamRateConverter.cpp
    src/features/neural-modeling/NamA2File.cpp
    src/features/neural-modeling/NamCaptureCheck.cpp
    src/features/neural-modeling/NamCaptureAlignment.cpp
    src/features/neural-modeling/NamTrainingEvaluation.cpp
    src/features/neural-modeling/NamReampTransport.cpp
    src/features/neural-modeling/NamReampCheck.cpp
    src/features/neural-modeling/NamWaveNetFile.cpp
    src/features/analyzer/ToneReference.cpp
    src/features/analyzer/ToneHarmonics.cpp
    src/features/analyzer/ToneDelayAnalysis.cpp
    src/features/analyzer/ToneReverbAnalysis.cpp
    src/features/analyzer/SpectralComparison.cpp
    src/features/analyzer/DryPassage.cpp
    src/features/analyzer/ToneCalibration.cpp
    src/features/analyzer/ToneComparison.cpp
    src/features/analyzer/ToneRigRanking.cpp
    src/core/parameters/Preset.cpp
    src/features/presets/ArtistLeadPresets.cpp
    src/features/presets/MelodicLeadPreset.cpp
    src/features/presets/NoiseControlPresets.cpp
    src/core/graph/SignalRouting.cpp
    src/core/graph/PathGraph.cpp
    src/core/graph/RoutingTemplates.cpp
    src/core/serialization/Wave.cpp)
target_include_directories(cyfrin_core PUBLIC src)
target_include_directories(cyfrin_core SYSTEM PRIVATE third-party/signalsmith-linear/include)
set_target_properties(cyfrin_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(cyfrin_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(cyfrin_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_executable(cyfrin-render
    tools/audio-analysis/Render.cpp
    tools/audio-analysis/GainStageAudit.cpp
    tools/audio-analysis/ToneCalibrationReport.cpp
    tools/audio-analysis/ToneReferenceCommand.cpp
    tools/audio-analysis/ToneComparisonExport.cpp)
target_link_libraries(cyfrin-render PRIVATE cyfrin_core)
include(CTest)
if(BUILD_TESTING)
    find_package(Threads REQUIRED)
    add_executable(cyfrin-nam-capture-check-tests tests/neural-modeling/NamCaptureCheckTests.cpp)
    target_include_directories(cyfrin-nam-capture-check-tests PRIVATE tests/dsp)
    target_link_libraries(cyfrin-nam-capture-check-tests PRIVATE cyfrin_core)
    add_test(NAME nam-capture-check COMMAND cyfrin-nam-capture-check-tests)
    add_executable(cyfrin-nam-reamp-transport-tests tests/neural-modeling/NamReampTransportTests.cpp)
    target_include_directories(cyfrin-nam-reamp-transport-tests PRIVATE tests/dsp)
    target_link_libraries(cyfrin-nam-reamp-transport-tests PRIVATE cyfrin_core)
    add_test(NAME nam-reamp-transport COMMAND cyfrin-nam-reamp-transport-tests)
    add_executable(cyfrin-tone-reference-tests tests/analyzer/ToneReferenceTests.cpp)
    target_link_libraries(cyfrin-tone-reference-tests PRIVATE cyfrin_core)
    add_test(NAME tone-reference COMMAND cyfrin-tone-reference-tests)
    add_test(NAME tone-reference-cli
        COMMAND cyfrin-render --analyze-reference "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                --range 1 2.5)
    set_tests_properties(tone-reference-cli PROPERTIES PASS_REGULAR_EXPRESSION "Range 1[.]000 to 2[.]500 s [(]72000 frames[)]")

    add_executable(cyfrin-tone-harmonics-tests tests/analyzer/ToneHarmonicsTests.cpp)
    target_link_libraries(cyfrin-tone-harmonics-tests PRIVATE cyfrin_core)
    add_test(NAME tone-harmonics COMMAND cyfrin-tone-harmonics-tests)

    add_executable(cyfrin-tone-delay-tests tests/analyzer/ToneDelayAnalysisTests.cpp)
    target_link_libraries(cyfrin-tone-delay-tests PRIVATE cyfrin_core)
    add_test(NAME tone-delay COMMAND cyfrin-tone-delay-tests)
    add_test(NAME tone-delay-cli
        COMMAND "${CMAKE_COMMAND}" "-Drenderer=$<TARGET_FILE:cyfrin-render>"
                "-Ddry=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/analyzer/ToneDelayAnalysisCli.cmake")

    add_executable(cyfrin-tone-reverb-tests tests/analyzer/ToneReverbAnalysisTests.cpp)
    target_link_libraries(cyfrin-tone-reverb-tests PRIVATE cyfrin_core)
    add_test(NAME tone-reverb COMMAND cyfrin-tone-reverb-tests)
    add_test(NAME tone-reverb-cli
        COMMAND "${CMAKE_COMMAND}" "-Drenderer=$<TARGET_FILE:cyfrin-render>"
                "-Ddry=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/analyzer/ToneReverbAnalysisCli.cmake")

    add_executable(cyfrin-tone-calibration-tests tests/analyzer/ToneCalibrationTests.cpp)
    target_link_libraries(cyfrin-tone-calibration-tests PRIVATE cyfrin_core)
    add_test(NAME tone-calibration
        COMMAND cyfrin-tone-calibration-tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav")
    add_test(NAME tone-calibration-cli
        COMMAND cyfrin-render --calibrate
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                melodic-lead --range 1 1.9 --di-range 1 1.9)
    set_tests_properties(tone-calibration-cli PROPERTIES PASS_REGULAR_EXPRESSION "Base rig Melodic Lead [(]melodic-lead[)]")

    add_executable(cyfrin-tone-comparison-tests tests/analyzer/ToneComparisonTests.cpp)
    target_link_libraries(cyfrin-tone-comparison-tests PRIVATE cyfrin_core)
    add_test(NAME tone-comparison COMMAND cyfrin-tone-comparison-tests)
    add_test(NAME tone-comparison-cli
        COMMAND "${CMAKE_COMMAND}" "-Drenderer=$<TARGET_FILE:cyfrin-render>"
                "-Ddry=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/analyzer/ToneComparisonCli.cmake")

    add_executable(cyfrin-tone-rig-ranking-tests tests/analyzer/ToneRigRankingTests.cpp)
    target_link_libraries(cyfrin-tone-rig-ranking-tests PRIVATE cyfrin_core)
    add_test(NAME tone-rig-ranking
        COMMAND cyfrin-tone-rig-ranking-tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav")
    add_test(NAME tone-rig-ranking-cli
        COMMAND "${CMAKE_COMMAND}" "-Drenderer=$<TARGET_FILE:cyfrin-render>"
                "-Ddry=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/analyzer/ToneRigRankingCli.cmake")

    add_executable(cyfrin-dsp-tests
        tests/dsp/DspTests.cpp
        tests/dsp/core/EngineTests.cpp
        tests/dsp/effects/DelayTests.cpp
        tests/dsp/effects/DigitalDelayTests.cpp
        tests/dsp/effects/SpecialDelayTests.cpp
        tests/dsp/effects/ReverbTests.cpp
        tests/dsp/effects/FilterTests.cpp
        tests/dsp/effects/ToneStackEqualizerTests.cpp
        tests/dsp/effects/OctaverTests.cpp
        tests/dsp/effects/PitchShifterTests.cpp
        tests/dsp/effects/DetuneTests.cpp
        tests/dsp/effects/HarmonizerTests.cpp
        tests/dsp/effects/ExpressionPitchTests.cpp
        tests/dsp/effects/PolyphonicPitchTests.cpp
        tests/dsp/effects/FreezeTests.cpp
        tests/dsp/effects/SwellTests.cpp
        tests/dsp/effects/FeedbackSimulatorTests.cpp
        tests/dsp/effects/GuitarSynthTests.cpp
        tests/dsp/effects/StereoWidthTests.cpp
        tests/dsp/effects/PhaseInverterTests.cpp
        tests/dsp/effects/StereoBalanceTests.cpp
        tests/dsp/core/BranchMixerTests.cpp
        tests/dsp/core/AbyRouterTests.cpp
        tests/dsp/core/CleanBlendTests.cpp
        tests/dsp/effects/DriveTests.cpp
        tests/dsp/effects/DriveAliasingTests.cpp
        tests/dsp/effects/FuzzAndSaturationTests.cpp
        tests/dsp/effects/DynamicsTests.cpp
        tests/dsp/effects/NoiseControlTests.cpp
        tests/dsp/effects/TailTests.cpp
        tests/dsp/effects/SerialTailTests.cpp
        tests/dsp/effects/BranchTailTests.cpp
        tests/dsp/effects/ConvolutionTailTests.cpp
        tests/dsp/effects/ChorusAndFlangerTests.cpp
        tests/dsp/effects/PhaserTests.cpp
        tests/dsp/effects/OtherModulationTests.cpp
        tests/dsp/cabinets/CabinetTests.cpp
        tests/dsp/cabinets/MicrophoneTests.cpp
        tests/dsp/cabinets/RoomAmbienceTests.cpp
        tests/dsp/core/NeuralModelTests.cpp
        tests/dsp/core/NamRateConversionTests.cpp
        tests/dsp/core/SignalRoutingTests.cpp
        tests/dsp/amplifiers/AmplifierTests.cpp
        tests/dsp/core/EffectPresetTests.cpp)
    target_include_directories(cyfrin-dsp-tests PRIVATE tests/dsp)
    target_link_libraries(cyfrin-dsp-tests PRIVATE cyfrin_core Threads::Threads)
    add_test(NAME dsp COMMAND cyfrin-dsp-tests)
    add_executable(cyfrin-path-tests tests/dsp/core/PathGraphTests.cpp)
    target_link_libraries(cyfrin-path-tests PRIVATE cyfrin_core)
    add_test(NAME routing-paths COMMAND cyfrin-path-tests)
    add_executable(cyfrin-routing-benchmark EXCLUDE_FROM_ALL tests/dsp/core/RoutingBenchmark.cpp)
    target_link_libraries(cyfrin-routing-benchmark PRIVATE cyfrin_core)
    add_executable(cyfrin-amp-response-tests tests/dsp/AmpResponseTests.cpp)
    target_link_libraries(cyfrin-amp-response-tests PRIVATE cyfrin_core)
    add_test(NAME amp-playing-response COMMAND cyfrin-amp-response-tests)
endif()

target_compile_definitions(cyfrin_core PRIVATE CYFRIN_ENABLE_NAM=$<BOOL:${CYFRIN_ENABLE_NAM}>)
if(CYFRIN_ENABLE_NAM)
    find_package(Eigen3 3.4 REQUIRED NO_MODULE)
    find_package(nlohmann_json 3.11 REQUIRED)
    get_target_property(json_includes nlohmann_json::nlohmann_json INTERFACE_INCLUDE_DIRECTORIES)
    find_path(CYFRIN_NAM_JSON_INCLUDE json.hpp HINTS ${json_includes} PATH_SUFFIXES nlohmann REQUIRED)
    if(NOT CYFRIN_NAM_SOURCE)
        include(FetchContent)
        FetchContent_Declare(nam
            URL https://codeload.github.com/sdatkinson/NeuralAmpModelerCore/tar.gz/refs/tags/v0.5.4
            URL_HASH SHA256=3fd9d82851660fab3f12f3baceb94ec5ed017ff5a85ca6e66a9f6b0a81332c3f
            SOURCE_SUBDIR cyfrin-overlay
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        FetchContent_MakeAvailable(nam)
        set(CYFRIN_NAM_SOURCE "${nam_SOURCE_DIR}")
    endif()
    include(cmake/PrepareNam.cmake)
    cyfrin_prepare_nam("${CYFRIN_NAM_SOURCE}" nam_realtime)
    add_library(cyfrin_nam STATIC
        "${nam_realtime}/NAM/activations.cpp"
        "${nam_realtime}/NAM/conv1d.cpp"
        "${nam_realtime}/NAM/dsp.cpp"
        "${nam_realtime}/NAM/get_dsp.cpp"
        "${nam_realtime}/NAM/lstm.cpp"
        "${nam_realtime}/NAM/ring_buffer.cpp"
        "${nam_realtime}/NAM/wavenet/a2_fast.cpp"
        "${nam_realtime}/NAM/wavenet/model.cpp"
        "${nam_realtime}/NAM/wavenet/slimmable.cpp")
    set_target_properties(cyfrin_nam PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(cyfrin_nam SYSTEM PUBLIC "${nam_realtime}" "${CYFRIN_NAM_JSON_INCLUDE}")
    target_compile_definitions(cyfrin_nam PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST $<$<CONFIG:Debug>:EIGEN_RUNTIME_NO_MALLOC>)
    target_link_libraries(cyfrin_nam PUBLIC Eigen3::Eigen nlohmann_json::nlohmann_json)
    target_link_libraries(cyfrin_core PRIVATE cyfrin_nam)
    if(BUILD_TESTING)
        add_executable(cyfrin-nam-training-evaluation-tests tests/neural-modeling/NamTrainingEvaluationTests.cpp)
        target_include_directories(cyfrin-nam-training-evaluation-tests PRIVATE tests/dsp)
        target_link_libraries(cyfrin-nam-training-evaluation-tests PRIVATE cyfrin_core)
        add_test(NAME nam-training-evaluation COMMAND cyfrin-nam-training-evaluation-tests)
        add_executable(cyfrin-nam-wavenet-tests tests/dsp/core/NamWaveNetTests.cpp)
        target_include_directories(cyfrin-nam-wavenet-tests PRIVATE tests/dsp)
        target_link_libraries(cyfrin-nam-wavenet-tests PRIVATE cyfrin_core)
        add_test(NAME nam-wavenet COMMAND cyfrin-nam-wavenet-tests)
        add_executable(cyfrin-nam-a2-tests tests/dsp/core/NamA2Tests.cpp)
        target_include_directories(cyfrin-nam-a2-tests PRIVATE tests/dsp)
        target_link_libraries(cyfrin-nam-a2-tests PRIVATE cyfrin_core cyfrin_nam)
        if(EXISTS "${CYFRIN_NAM_SOURCE}/example_models/A2.nam")
            add_test(NAME nam-a2 COMMAND cyfrin-nam-a2-tests "${CYFRIN_NAM_SOURCE}/example_models/A2.nam")
        else()
            add_test(NAME nam-a2 COMMAND cyfrin-nam-a2-tests)
        endif()
    endif()
endif()

if(CYFRIN_BUILD_DESKTOP)
    if(CYFRIN_JUCE_SOURCE)
        add_subdirectory("${CYFRIN_JUCE_SOURCE}" "${CMAKE_BINARY_DIR}/juce")
    else()
        include(FetchContent)
        FetchContent_Declare(juce
            URL https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/8.0.12
            URL_HASH SHA256=dec1a8baee5aaec4502b717a421b850e257ab7e9c2efd03766185ec1957cf102
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
        FetchContent_MakeAvailable(juce)
    endif()

    include(cmake/PatchJuceAlsa.cmake)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        cyfrin_patch_juce_alsa()
    elseif(WIN32)
        include(cmake/PatchJuceWindows.cmake)
        cyfrin_patch_juce_windows_audio()
    endif()

    set(formats Standalone VST3)
    if(APPLE)
        list(APPEND formats AU)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND formats LV2)
    endif()
    set(cyfrin_app_icon "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/cyfrin_tone.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${cyfrin_app_icon}")
    juce_add_plugin(CyfrinTone
        COMPANY_NAME "Cyfrin"
        BUNDLE_ID com.cyfrin.tone
        PLUGIN_MANUFACTURER_CODE Cyfr
        PLUGIN_CODE CTne
        PRODUCT_NAME "Cyfrin Tone"
        ICON_BIG "${cyfrin_app_icon}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "Cyfrin Tone uses your selected audio interface and optional microphone inputs for monitoring and recording."
        CAMERA_PERMISSION_ENABLED TRUE
        CAMERA_PERMISSION_TEXT "Cyfrin Tone uses the camera to preview and record guitar performances."
        LV2URI "urn:cyfrin:tone"
        FORMATS ${formats})
    juce_add_binary_data(CyfrinNamTrainer HEADER_NAME CyfrinNamTrainerData.h NAMESPACE CyfrinNamTrainerData SOURCES
        tools/model-training/run_nam_training.py)
    juce_add_binary_data(CyfrinIcons HEADER_NAME CyfrinIconData.h NAMESPACE CyfrinIconData SOURCES
        "${cyfrin_app_icon}"
        third-party/lucide/settings.svg third-party/lucide/video.svg
        third-party/lucide/video_off.svg third-party/lucide/folder_open.svg)
    set_target_properties(CyfrinIcons PROPERTIES POSITION_INDEPENDENT_CODE ON)
    # Generated transparent layers are split by function. Only the current Studio
    # collection is embedded, excluding the superseded photographic pedal panels.
    file(GLOB studio_layers CONFIGURE_DEPENDS assets/hardware/studio/layers/*.png)
    juce_add_binary_data(CyfrinHardware SOURCES
        assets/hardware/amp_panel.png
        assets/hardware/harbor_amp_panel_power_strip.png
        assets/hardware/sterling_amp_panel.png
        assets/hardware/fieldnote_amp_panel.png
        assets/hardware/ironwake_amp_panel.png
        assets/hardware/redvale_amp_panel.png assets/hardware/redvale_cabinet.png
        assets/hardware/crownline_amp_panel.png
        assets/hardware/rookwell_amp_panel.png
        assets/hardware/northwick_amp_panel.png
        assets/hardware/northwick_amp_panel_lit.png assets/hardware/amp_rack.png
        assets/hardware/loxley_amp_panel.png assets/hardware/loxley_amp_panel_lit.png
        assets/hardware/juniper_amp_panel.png
        assets/hardware/orison_amp_panel.png
        assets/hardware/strata_amp_panel.png
        assets/hardware/marlow_amp_panel.png
        assets/hardware/alder_preamp_panel.png
        assets/hardware/trestle_amp_panel.png
        assets/hardware/amp_toggle_on.png assets/hardware/amp_toggle_off.png
        assets/hardware/cabinet.png assets/hardware/cabinet_floor.png
        assets/hardware/bedrock_cabinet.png
        assets/hardware/bramble_cabinet.png
        assets/hardware/anvil_cabinet.png
        assets/hardware/windrow_cabinet.png
        assets/hardware/kindling_cabinet.png
        assets/hardware/lark_cabinet.png
        assets/hardware/crossbeam_cabinet.png
        assets/hardware/coil_d1_crossbeam.png
        assets/hardware/coil_d1_on_axis_crossbeam.png
        assets/hardware/coil_d1_25cm_crossbeam.png
        assets/hardware/coil_d1_25cm_edge_crossbeam.png
        assets/hardware/weft_r1_crossbeam.png
        assets/hardware/folio_c1_crossbeam.png
        assets/hardware/room_41_crossbeam.png
        assets/hardware/knob.png assets/hardware/manifest.json
        ${studio_layers}
        assets/hardware/redvale_input_cable.png
        assets/hardware/redvale_toggle_collar.png
        assets/hardware/studio/masters/walnut.png)
    set_target_properties(CyfrinHardware PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_sources(CyfrinTone PRIVATE
        apps/plugin/Processor.cpp
        apps/plugin/ProcessorLiveScenes.cpp
        apps/plugin/ProcessorLivePresets.cpp
        apps/plugin/ProcessorToneCalibration.cpp
        src/features/analyzer/StudioToneCalibration.cpp
        src/features/analyzer/ToneComparisonPlayback.cpp
        src/features/analyzer/ToneComparisonResampling.cpp
        src/features/analyzer/Oscilloscope.cpp
        src/features/analyzer/SpectrumAnalysis.cpp
        src/features/analyzer/SignalCapture.cpp
        src/features/looper/LoopExport.cpp
        src/features/looper/LooperFootswitch.cpp
        src/features/midi/MidiSwitches.cpp
        src/features/midi/MidiPresetPrograms.cpp
        src/features/presets/PresetFavorites.cpp
        src/features/presets/PresetFiles.cpp
        src/features/presets/RigAssetPreparation.cpp
        src/features/presets/LivePresetPreload.cpp
        src/features/presets/PresetMetadata.cpp
        src/features/presets/LiveScenes.cpp
        src/features/presets/RecentPresets.cpp
        src/features/presets/SetlistLibrary.cpp
        src/features/presets/UserPresets.cpp
        src/features/neural-modeling/NamLibrary.cpp
        src/features/neural-modeling/NamReampDevice.cpp
        src/features/neural-modeling/NamReampFiles.cpp
        src/features/neural-modeling/NamTraining.cpp
        src/features/recorder/ReampLibrary.cpp
        src/features/recorder/PerformanceVideo.cpp
        src/features/recorder/Recorder.cpp
        src/features/recorder/RecordingProject.cpp
        src/features/recorder/ProjectExportBatch.cpp
        src/features/recorder/ProjectRigTrack.cpp
        src/features/recorder/ProjectRecording.cpp
        src/features/recorder/ProjectPlayback.cpp
        src/features/recorder/ProjectMasterEffects.cpp
        src/features/recorder/PortableProject.cpp
        src/features/recorder/PortableRigAssets.cpp
        src/features/recorder/RecordingWaveform.cpp
        src/features/recorder/TakeAudioFiles.cpp
        src/features/recorder/TakeExport.cpp
        src/features/recorder/TakeLibrary.cpp
        src/features/recorder/TakeReamp.cpp
        src/features/practice/Metronome.cpp
        src/features/practice/PracticeSession.cpp
        src/features/practice/PracticeSessionFile.cpp
        src/features/tuner/PitchTuner.cpp
        src/infrastructure/devices/AudioFilePlayer.cpp
        src/infrastructure/devices/AudioFileWriter.cpp
        src/infrastructure/devices/LoopingFileSource.cpp
        src/infrastructure/devices/PitchPreservingSource.cpp
        src/ui/screens/Editor.cpp
        src/ui/components/neural-modeling/NamCaptureSetup.cpp
        src/ui/components/neural-modeling/NamCaptureReport.cpp
        src/ui/components/neural-modeling/NamReampPanel.cpp
        src/ui/components/neural-modeling/NamReampJobs.cpp
        src/ui/components/neural-modeling/NamTrainingPanel.cpp
        src/ui/components/neural-modeling/NamLibraryView.cpp
        src/ui/hardware/CabinetPanel.cpp
        src/ui/hardware/CabinetMicPositionEditor.cpp
        src/ui/components/gear/GearBrowser.cpp
        src/ui/components/analyzer/EqResponse.cpp
        src/ui/components/gear/GearTile.cpp
        src/ui/components/looper/LooperView.cpp
        src/ui/hardware/HardwareStage.cpp
        src/ui/hardware/PedalArtwork.cpp
        src/ui/hardware/PedalHardwareDetails.cpp
        src/ui/components/studio/MonitorView.cpp
        src/ui/components/analyzer/OscilloscopeView.cpp
        src/ui/components/practice/PracticeView.cpp
        src/ui/components/live/LiveView.cpp
        src/ui/components/live/LiveViewPresets.cpp
        src/ui/components/live/LiveSetlistControls.cpp
        src/ui/components/live/LivePerformanceButton.cpp
        src/ui/components/live/LiveScenesPanel.cpp
        src/ui/components/recorder/RecorderView.cpp
        src/ui/components/recorder/RecordingProjectView.cpp
        src/ui/components/recorder/ProjectExportDialog.cpp
        src/ui/components/tuner/TunerView.cpp
        src/ui/components/tone-match/ToneMatchView.cpp
        src/ui/components/tone-match/ToneMatchJobs.cpp
        src/ui/components/tone-match/ToneMatchReview.cpp
        src/ui/components/tone-match/ToneMatchRanking.cpp
        src/ui/components/analyzer/ComparisonAudition.cpp
        src/ui/components/tone-match/ToneMatchSourceView.cpp
        src/ui/components/tone-match/ToneMatchSourceJobs.cpp
        src/ui/components/tone-match/ToneMatchPlots.cpp
        src/ui/components/presets/PresetLibrary.cpp
        src/ui/components/presets/PresetLibraryActions.cpp
        src/ui/components/presets/PresetLibraryRows.cpp
        src/ui/components/presets/PresetFilters.cpp
        src/ui/components/presets/PresetRow.cpp
        src/ui/components/signal-chain/SignalChain.cpp
        src/ui/components/signal-chain/SignalChainPaths.cpp
        src/ui/components/signal-chain/BranchMixerView.cpp
        src/ui/components/analyzer/SignalAnalysisView.cpp
        src/ui/components/analyzer/SpectrumView.cpp
        src/ui/controls/StudioControl.cpp
        src/ui/controls/AbyControls.cpp
        src/ui/controls/IconButton.cpp
        src/ui/controls/MidiSwitchMenu.cpp
        src/ui/controls/DelayTimingControls.cpp
        src/ui/controls/MetronomeControls.cpp
        src/ui/theme/StudioAlertWindow.cpp
        src/ui/theme/StudioTheme.cpp
        src/ui/components/studio/StudioToolbar.cpp)
    target_compile_definitions(CyfrinTone PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
    target_include_directories(CyfrinTone PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CYFRIN_ENABLE_JACK)
        find_path(CYFRIN_JACK_INCLUDE jack/jack.h)
        if(CYFRIN_JACK_INCLUDE)
            target_include_directories(CyfrinTone SYSTEM PRIVATE "${CYFRIN_JACK_INCLUDE}")
            target_compile_definitions(CyfrinTone PRIVATE JUCE_JACK=1)
        endif()
    endif()
    target_link_libraries(CyfrinTone PRIVATE
        cyfrin_core CyfrinHardware CyfrinIcons CyfrinNamTrainer juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography
        PUBLIC juce::juce_recommended_config_flags)
    if(BUILD_TESTING)
        add_executable(cyfrin-audio-peak-hold-tests
            apps/standalone/AudioPeakHold.cpp
            tests/standalone/AudioPeakHoldTests.cpp)
        target_include_directories(cyfrin-audio-peak-hold-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME audio-peak-hold COMMAND cyfrin-audio-peak-hold-tests)

        add_executable(cyfrin-input-gain-calibration-tests
            apps/standalone/InputGainCalibration.cpp
            tests/standalone/InputGainCalibrationTests.cpp)
        target_include_directories(cyfrin-input-gain-calibration-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME input-gain-calibration COMMAND cyfrin-input-gain-calibration-tests)

        add_executable(cyfrin-audio-loopback-tests
            apps/standalone/AudioLoopbackMeasurement.cpp
            tests/standalone/AudioLoopbackMeasurementTests.cpp)
        target_include_directories(cyfrin-audio-loopback-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        target_include_directories(cyfrin-audio-loopback-tests SYSTEM PRIVATE third-party/signalsmith-linear/include)
        add_test(NAME audio-loopback COMMAND cyfrin-audio-loopback-tests)

        add_executable(cyfrin-recorder-tests
            apps/standalone/AudioDeviceRecovery.cpp
            apps/standalone/InputNoiseMeasurement.cpp
            tests/standalone/AudioDeviceRecoveryTests.cpp
            tests/standalone/InputNoiseMeasurementTests.cpp
            tests/looper/LooperTests.cpp
            tests/presets/PresetFavoritesTests.cpp
            tests/presets/UserPresetsTests.cpp
            tests/presets/PresetMetadataTests.cpp
            tests/presets/RecentPresetsTests.cpp
            tests/presets/SetlistTests.cpp
            tests/presets/LiveNavigationMidiTests.cpp
            tests/presets/LiveScenesTests.cpp
            tests/presets/MelodicLeadTests.cpp
            tests/presets/ArtistLeadPresetTests.cpp
            tests/presets/NoiseControlRecallTests.cpp
            tests/presets/NamA2SizeRecallTests.cpp
            tests/ui/GearBrowserTests.cpp
            tests/presets/DetuneRecallTests.cpp
            tests/presets/HarmonizerRecallTests.cpp
            tests/presets/ExpressionPitchRecallTests.cpp
            tests/presets/PolyphonicPitchRecallTests.cpp
            tests/presets/FreezeRecallTests.cpp
            tests/presets/SwellRecallTests.cpp
            tests/presets/FeedbackSimulatorRecallTests.cpp
            tests/presets/GuitarSynthRecallTests.cpp
            tests/presets/StereoWidthRecallTests.cpp
            tests/presets/PhaseInverterRecallTests.cpp
            tests/presets/BranchMixerRecallTests.cpp
            tests/presets/AbyRecallTests.cpp
            tests/presets/StereoBalanceRecallTests.cpp
            tests/presets/DigitalDelayRecallTests.cpp
            tests/presets/OversamplingRecallTests.cpp
            tests/presets/CabinetRoomRecallTests.cpp
            tests/presets/CabinetMicPositionTests.cpp
            tests/presets/OctaverRecallTests.cpp
            tests/presets/PitchShifterRecallTests.cpp
            tests/presets/ToneStackEqualizerRecallTests.cpp
            tests/recorder/LiveTailReampTests.cpp
            tests/recorder/RecorderTests.cpp
            tests/practice/PracticeTests.cpp
            tests/analyzer/OscilloscopeTests.cpp
            tests/analyzer/SpectrumTests.cpp
            tests/analyzer/StudioToneCalibrationTests.cpp
            tests/analyzer/StudioToneRankingTests.cpp
            tests/neural-modeling/NamSavedComparisonTests.cpp
            tests/tuner/TunerTests.cpp)
        target_include_directories(cyfrin-recorder-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}" src
            $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(cyfrin-recorder-tests PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
        target_link_libraries(cyfrin-recorder-tests PRIVATE CyfrinTone)
        add_test(NAME recorder COMMAND cyfrin-recorder-tests)
        add_executable(cyfrin-routing-review tests/ui/RoutingReview.cpp)
        target_include_directories(cyfrin-routing-review PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" src
            $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(cyfrin-routing-review PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
        target_link_libraries(cyfrin-routing-review PRIVATE CyfrinTone)
        add_test(NAME routing-state-stems COMMAND cyfrin-routing-review)
        if(CYFRIN_ENABLE_NAM AND EXISTS "${CYFRIN_NAM_SOURCE}/example_models/lstm.nam")
            add_test(NAME routing-four-nam COMMAND cyfrin-routing-review --nam "${CYFRIN_NAM_SOURCE}/example_models/lstm.nam")
        endif()
        add_executable(cyfrin-recording-project-tests tests/recorder/RecordingProjectTests.cpp)
        target_include_directories(cyfrin-recording-project-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}" src
            $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(cyfrin-recording-project-tests PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
        target_link_libraries(cyfrin-recording-project-tests PRIVATE CyfrinTone)
        add_test(NAME recording-project COMMAND cyfrin-recording-project-tests)

        # Opt-in visual audit of real Studio components. Never opens an audio device.
        add_executable(cyfrin-hardware-review EXCLUDE_FROM_ALL tests/ui/HardwareReview.cpp)
        target_include_directories(cyfrin-hardware-review PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" src
            $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(cyfrin-hardware-review PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
        target_link_libraries(cyfrin-hardware-review PRIVATE CyfrinTone)
        if(CYFRIN_ENABLE_NAM AND EXISTS "${CYFRIN_NAM_SOURCE}/example_models/lstm.nam")
            add_test(NAME live-rig-seek COMMAND cyfrin-recording-project-tests --rig-seek
                "${CYFRIN_NAM_SOURCE}/example_models/lstm.nam"
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/impulse-responses/kindling-1x8.wav")
        endif()
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            # Never open a physical input in the unattended test suite.
            add_executable(cyfrin-duplex-check tests/recorder/DuplexCheck.cpp)
            target_include_directories(cyfrin-duplex-check PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}" src
                $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
            target_compile_definitions(cyfrin-duplex-check PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
            target_link_libraries(cyfrin-duplex-check PRIVATE CyfrinTone)

            # Count directly linked allocator calls in the routing and project tests (64-bit Linux ABI).
            if(CMAKE_SIZEOF_VOID_P EQUAL 8)
                target_sources(cyfrin-path-tests PRIVATE tests/recorder/CallbackHeapProbe.cpp)
                target_compile_definitions(cyfrin-path-tests PRIVATE CYFRIN_CALLBACK_HEAP_PROBE=1)
                target_sources(cyfrin-recording-project-tests PRIVATE tests/recorder/CallbackHeapProbe.cpp)
                target_compile_definitions(cyfrin-recording-project-tests PRIVATE CYFRIN_CALLBACK_HEAP_PROBE=1)
                foreach(symbol malloc calloc realloc free _Znwm _Znam _ZnwmRKSt9nothrow_t _ZnamRKSt9nothrow_t
                               _ZdlPv _ZdaPv _ZdlPvm _ZdaPvm)
                    target_link_options(cyfrin-path-tests PRIVATE "LINKER:--wrap=${symbol}")
                    target_link_options(cyfrin-recording-project-tests PRIVATE "LINKER:--wrap=${symbol}")
                endforeach()
            endif()

            # Only the crash test intercepts manifest renames in its disposable child process.
            add_executable(cyfrin-project-crash-tests tests/recorder/ProjectCrashTests.cpp)
            target_include_directories(cyfrin-project-crash-tests PRIVATE src
                $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
            target_compile_definitions(cyfrin-project-crash-tests PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
            target_link_libraries(cyfrin-project-crash-tests PRIVATE CyfrinTone)
            target_link_options(cyfrin-project-crash-tests PRIVATE "LINKER:--wrap=rename")
            add_test(NAME project-crash COMMAND cyfrin-project-crash-tests)
            set_tests_properties(project-crash PROPERTIES TIMEOUT 30)

            # Only this test binary can delay the writer's POSIX write call.
            add_executable(cyfrin-writer-stall-tests tests/recorder/WriterStallTests.cpp)
            target_include_directories(cyfrin-writer-stall-tests PRIVATE src
                $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
            target_compile_definitions(cyfrin-writer-stall-tests PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
            target_link_libraries(cyfrin-writer-stall-tests PRIVATE CyfrinTone)
            target_link_options(cyfrin-writer-stall-tests PRIVATE "LINKER:--wrap=write" "LINKER:--wrap=fsync")
            add_test(NAME writer-stall COMMAND cyfrin-writer-stall-tests)
            set_tests_properties(writer-stall PROPERTIES RUN_SERIAL TRUE TIMEOUT 30)
        endif()
        if(WIN32 OR APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_test(NAME performance-video COMMAND cyfrin-recorder-tests --video)
            set_tests_properties(performance-video PROPERTIES SKIP_RETURN_CODE 77)
            if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
                # The synthetic camera measures frame delivery against wall-clock time.
                set_tests_properties(performance-video PROPERTIES RUN_SERIAL TRUE)
            endif()
        endif()
        add_test(NAME looper COMMAND cyfrin-recorder-tests --looper)
        add_test(NAME practice COMMAND cyfrin-recorder-tests --practice
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/practice-tone.mp3")
        add_test(NAME tuner COMMAND cyfrin-recorder-tests --tuner
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/practice-tone.mp3")
        add_test(NAME spectrum COMMAND cyfrin-recorder-tests --spectrum)
        add_test(NAME studio-tone-calibration COMMAND cyfrin-recorder-tests --studio-tone-calibration
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav")
        add_test(NAME studio-tone-ranking COMMAND cyfrin-recorder-tests --studio-tone-ranking
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav")
        if(CYFRIN_ENABLE_NAM)
            add_test(NAME nam-saved-comparison COMMAND cyfrin-recorder-tests --nam-saved-comparison)
        endif()
        add_test(NAME oscilloscope COMMAND cyfrin-recorder-tests --oscilloscope)
        add_test(NAME gear-browser COMMAND cyfrin-recorder-tests --gear-browser)
        add_test(NAME cabinet-room COMMAND cyfrin-recorder-tests --cabinet-room)
        add_test(NAME cabinet-mic-position COMMAND cyfrin-recorder-tests --cabinet-mic-position)
        add_test(NAME audio-device-recovery COMMAND cyfrin-recorder-tests --audio-device-recovery)
        add_test(NAME input-noise-measurement COMMAND cyfrin-recorder-tests --input-noise-measurement)
        add_test(NAME preset-favorites COMMAND cyfrin-recorder-tests --preset-favorites)
        add_test(NAME user-presets COMMAND cyfrin-recorder-tests --user-presets)
        add_test(NAME recent-presets COMMAND cyfrin-recorder-tests --recent-presets)
        add_test(NAME setlists COMMAND cyfrin-recorder-tests --setlists)
        add_test(NAME live-scenes COMMAND cyfrin-recorder-tests --live-scenes)
        add_test(NAME melodic-lead COMMAND cyfrin-recorder-tests --melodic-lead
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav")
        add_test(NAME noise-control-recall COMMAND cyfrin-recorder-tests --noise-control-recall)
        if(CYFRIN_ENABLE_NAM AND EXISTS "${CYFRIN_NAM_SOURCE}/example_models/A2.nam")
            add_test(NAME nam-a2-size COMMAND cyfrin-recorder-tests --nam-a2-size "${CYFRIN_NAM_SOURCE}/example_models/A2.nam")
        endif()
        add_test(NAME artist-lead-presets COMMAND cyfrin-recorder-tests --artist-lead-presets
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/reference-di.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/presets/Sweet Child Lead.ct")
    endif()
    if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Windows|Darwin)$")
        target_sources(CyfrinTone_Standalone PRIVATE
            apps/standalone/Standalone.cpp
            apps/standalone/AudioDeviceStatus.cpp
            apps/standalone/AudioSettingsView.cpp
            apps/standalone/AudioDeviceRecovery.cpp
            apps/standalone/AudioLoopbackMeasurement.cpp
            apps/standalone/AudioPeakHold.cpp
            apps/standalone/AudioSetupControls.cpp
            apps/standalone/InputGainCalibration.cpp
            apps/standalone/InputNoiseMeasurement.cpp)
        target_include_directories(CyfrinTone_Standalone PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" src)
        target_include_directories(CyfrinTone_Standalone SYSTEM PRIVATE third-party/signalsmith-linear/include)
        target_compile_definitions(CyfrinTone_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(X11 REQUIRED)
        target_link_libraries(CyfrinTone_Standalone PRIVATE X11::X11)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        enable_language(OBJCXX)
        target_sources(CyfrinTone_Standalone PRIVATE apps/standalone/MacWindowZoom.mm)
        set_target_properties(CyfrinTone_Standalone PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
    endif()
    cyfrin_enable_discrete_standalone_channels(CyfrinTone_Standalone)
    set(artefacts "${CMAKE_CURRENT_BINARY_DIR}/CyfrinTone_artefacts/$<CONFIG>")
    install(FILES THIRD_PARTY_LICENSES.md DESTINATION share/doc/cyfrin-tone COMPONENT CyfrinRuntime)
    install(FILES third-party/lucide/LICENSE.txt DESTINATION share/doc/cyfrin-tone
        RENAME LUCIDE_LICENSE.txt COMPONENT CyfrinRuntime)
    install(FILES third-party/signalsmith-linear/LICENSE.txt DESTINATION share/doc/cyfrin-tone
        RENAME SIGNALSMITH_LINEAR_LICENSE.txt COMPONENT CyfrinRuntime)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        install(TARGETS CyfrinTone_Standalone RUNTIME DESTINATION bin COMPONENT CyfrinRuntime)
        install(FILES "${cyfrin_app_icon}" DESTINATION share/pixmaps RENAME cyfrin-tone.png COMPONENT CyfrinRuntime)
        install(FILES apps/standalone/com.cyfrin.tone.desktop DESTINATION share/applications COMPONENT CyfrinRuntime)
        install(DIRECTORY "${artefacts}/VST3/Cyfrin Tone.vst3" DESTINATION lib/vst3 COMPONENT CyfrinRuntime)
        install(DIRECTORY "${artefacts}/LV2/Cyfrin Tone.lv2" DESTINATION lib/lv2 COMPONENT CyfrinRuntime)
        set(CPACK_GENERATOR "TGZ")
    elseif(APPLE)
        install(TARGETS CyfrinTone_Standalone BUNDLE DESTINATION . COMPONENT CyfrinRuntime)
        install(DIRECTORY "${artefacts}/VST3/Cyfrin Tone.vst3" DESTINATION Plug-Ins/VST3 COMPONENT CyfrinRuntime)
        install(DIRECTORY "${artefacts}/AU/Cyfrin Tone.component" DESTINATION Plug-Ins/Components COMPONENT CyfrinRuntime)
        set(CPACK_GENERATOR "DragNDrop")
    elseif(WIN32)
        install(TARGETS CyfrinTone_Standalone RUNTIME DESTINATION . COMPONENT CyfrinRuntime)
        install(DIRECTORY "${artefacts}/VST3/Cyfrin Tone.vst3" DESTINATION Plug-Ins/VST3 COMPONENT CyfrinRuntime)
        set(CPACK_GENERATOR "ZIP")
    endif()
    set(CPACK_PACKAGE_NAME "cyfrin-tone")
    set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_CURRENT_BINARY_DIR};CyfrinTone;CyfrinRuntime;/")
    include(CPack)
endif()
