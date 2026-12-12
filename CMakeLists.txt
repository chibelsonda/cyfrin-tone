cmake_minimum_required(VERSION 3.22)
project(CyfrinTone VERSION 0.1.0 LANGUAGES C CXX)

option(CYFRIN_BUILD_DESKTOP "Build native JUCE standalone and plug-in formats" ON)
option(CYFRIN_ENABLE_NAM "Enable bounded LSTM support through Neural Amp Modeler Core" ${CYFRIN_BUILD_DESKTOP})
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
    src/features/effects/dynamics/Compressor.cpp
    src/features/effects/dynamics/OpticalCompressor.cpp
    src/features/effects/dynamics/FetCompressor.cpp
    src/features/effects/dynamics/GuitarSustainer.cpp
    src/features/effects/dynamics/NoiseSuppressor.cpp
    src/features/effects/dynamics/VolumePedal.cpp
    src/features/effects/dynamics/Expander.cpp
    src/features/effects/dynamics/Limiter.cpp
    src/features/effects/dynamics/NoiseGate.cpp
    src/features/effects/filters/Equalizer.cpp
    src/features/effects/filters/GraphicEqualizer.cpp
    src/features/effects/filters/HighPassFilter.cpp
    src/features/effects/filters/LowPassFilter.cpp
    src/features/effects/filters/Wah.cpp
    src/features/effects/filters/AutoWah.cpp
    src/features/effects/filters/EnvelopeFilter.cpp
    src/features/effects/filters/ResonantFilter.cpp
    src/features/effects/filters/AcousticSimulator.cpp
    src/features/effects/filters/TenBandEqualizer.cpp
    src/features/effects/modulation/StereoChorus.cpp
    src/features/effects/modulation/StereoFlanger.cpp
    src/features/effects/modulation/FourStagePhaser.cpp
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
    src/features/neural-modeling/NamFile.cpp
    src/features/neural-modeling/NamModel.cpp
    src/core/parameters/Preset.cpp
    src/core/graph/SignalRouting.cpp
    src/core/serialization/Wave.cpp)
target_include_directories(cyfrin_core PUBLIC src)
set_target_properties(cyfrin_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(cyfrin_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(cyfrin_core PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_executable(cyfrin-render tools/audio-analysis/Render.cpp)
target_link_libraries(cyfrin-render PRIVATE cyfrin_core)
include(CTest)
if(BUILD_TESTING)
    find_package(Threads REQUIRED)
    add_executable(cyfrin-dsp-tests tests/dsp/DspTests.cpp)
    target_link_libraries(cyfrin-dsp-tests PRIVATE cyfrin_core Threads::Threads)
    add_test(NAME dsp COMMAND cyfrin-dsp-tests)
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
        "${nam_realtime}/NAM/dsp.cpp"
        "${nam_realtime}/NAM/lstm.cpp")
    set_target_properties(cyfrin_nam PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(cyfrin_nam SYSTEM PUBLIC "${nam_realtime}" "${CYFRIN_NAM_JSON_INCLUDE}")
    target_compile_definitions(cyfrin_nam PUBLIC NAM_SAMPLE_FLOAT $<$<CONFIG:Debug>:EIGEN_RUNTIME_NO_MALLOC>)
    target_link_libraries(cyfrin_nam PUBLIC Eigen3::Eigen nlohmann_json::nlohmann_json)
    target_link_libraries(cyfrin_core PRIVATE cyfrin_nam)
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

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        include(cmake/PatchJuceAlsa.cmake)
        cyfrin_patch_juce_alsa()
    endif()

    set(formats Standalone VST3)
    if(APPLE)
        list(APPEND formats AU)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        list(APPEND formats LV2)
    endif()
    juce_add_plugin(CyfrinTone
        COMPANY_NAME "Cyfrin"
        BUNDLE_ID com.cyfrin.tone
        PLUGIN_MANUFACTURER_CODE Cyfr
        PLUGIN_CODE CTne
        PRODUCT_NAME "Cyfrin Tone"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        LV2URI "urn:cyfrin:tone"
        FORMATS ${formats})
    juce_add_binary_data(CyfrinHardware SOURCES
        assets/hardware/amp.png assets/hardware/amp_panel.png assets/hardware/amp_thumb.png
        assets/hardware/harbor_amp.png assets/hardware/harbor_amp_panel.png assets/hardware/harbor_amp_thumb.png
        assets/hardware/sterling_amp.png assets/hardware/sterling_amp_panel.png assets/hardware/sterling_amp_thumb.png
        assets/hardware/fieldnote_amp.png assets/hardware/fieldnote_amp_panel.png assets/hardware/fieldnote_amp_thumb.png
        assets/hardware/ironwake_amp.png assets/hardware/ironwake_amp_panel.png assets/hardware/ironwake_amp_thumb.png
        assets/hardware/crownline_amp.png assets/hardware/crownline_amp_panel.png assets/hardware/crownline_amp_thumb.png
        assets/hardware/rookwell_amp.png assets/hardware/rookwell_amp_panel.png assets/hardware/rookwell_amp_thumb.png
        assets/hardware/northwick_amp.png assets/hardware/northwick_amp_panel.png assets/hardware/northwick_amp_thumb.png
        assets/hardware/northwick_amp_panel_lit.png assets/hardware/studio_stage.png assets/hardware/knob_brass.png
        assets/hardware/loxley_amp.png assets/hardware/loxley_amp_panel.png assets/hardware/loxley_amp_panel_lit.png
        assets/hardware/loxley_amp_thumb.png
        assets/hardware/juniper_amp.png assets/hardware/juniper_amp_panel.png assets/hardware/juniper_amp_thumb.png
        assets/hardware/orison_amp.png assets/hardware/orison_amp_panel.png assets/hardware/orison_amp_thumb.png
        assets/hardware/strata_amp.png assets/hardware/strata_amp_panel.png assets/hardware/strata_amp_thumb.png
        assets/hardware/marlow_amp.png assets/hardware/marlow_amp_panel.png assets/hardware/marlow_amp_thumb.png
        assets/hardware/alder_preamp.png assets/hardware/alder_preamp_panel.png assets/hardware/alder_preamp_thumb.png
        assets/hardware/trestle_amp.png assets/hardware/trestle_amp_panel.png assets/hardware/trestle_amp_thumb.png
        assets/hardware/amp_toggle_on.png assets/hardware/amp_toggle_off.png
        assets/hardware/cabinet.png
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
        assets/hardware/gate.png assets/hardware/gate_panel.png assets/hardware/gate_thumb.png
        assets/hardware/compressor.png assets/hardware/compressor_panel.png assets/hardware/compressor_thumb.png
        assets/hardware/drive.png assets/hardware/drive_panel.png assets/hardware/drive_thumb.png
        assets/hardware/transparent_overdrive.png assets/hardware/transparent_overdrive_panel.png
        assets/hardware/transparent_overdrive_thumb.png
        assets/hardware/blues_overdrive.png assets/hardware/blues_overdrive_panel.png assets/hardware/blues_overdrive_thumb.png
        assets/hardware/mid_boost_overdrive.png assets/hardware/mid_boost_overdrive_panel.png assets/hardware/mid_boost_overdrive_thumb.png
        assets/hardware/british_distortion.png assets/hardware/british_distortion_panel.png assets/hardware/british_distortion_thumb.png
        assets/hardware/hard_clip_distortion.png assets/hardware/hard_clip_distortion_panel.png assets/hardware/hard_clip_distortion_thumb.png
        assets/hardware/modern_distortion.png assets/hardware/modern_distortion_panel.png assets/hardware/modern_distortion_thumb.png
        assets/hardware/metal_distortion.png assets/hardware/metal_distortion_panel.png assets/hardware/metal_distortion_thumb.png
        assets/hardware/silicon_fuzz.png assets/hardware/silicon_fuzz_panel.png assets/hardware/silicon_fuzz_thumb.png
        assets/hardware/germanium_fuzz.png assets/hardware/germanium_fuzz_panel.png assets/hardware/germanium_fuzz_thumb.png
        assets/hardware/octave_fuzz.png assets/hardware/octave_fuzz_panel.png assets/hardware/octave_fuzz_thumb.png
        assets/hardware/tube_saturation.png assets/hardware/tube_saturation_panel.png assets/hardware/tube_saturation_thumb.png
        assets/hardware/tape_saturation.png assets/hardware/tape_saturation_panel.png assets/hardware/tape_saturation_thumb.png
        assets/hardware/clean_crunch.png assets/hardware/clean_crunch_panel.png assets/hardware/clean_crunch_thumb.png
        assets/hardware/optical_compressor.png assets/hardware/optical_compressor_panel.png assets/hardware/optical_compressor_thumb.png
        assets/hardware/fet_compressor.png assets/hardware/fet_compressor_panel.png assets/hardware/fet_compressor_thumb.png
        assets/hardware/guitar_sustainer.png assets/hardware/guitar_sustainer_panel.png assets/hardware/guitar_sustainer_thumb.png
        assets/hardware/noise_suppressor.png assets/hardware/noise_suppressor_panel.png assets/hardware/noise_suppressor_thumb.png
        assets/hardware/equalizer.png assets/hardware/equalizer_panel.png assets/hardware/equalizer_thumb.png
        assets/hardware/delay.png assets/hardware/delay_panel.png assets/hardware/delay_thumb.png
        assets/hardware/reverb.png assets/hardware/reverb_panel.png assets/hardware/reverb_thumb.png
        assets/hardware/chorus.png assets/hardware/chorus_panel.png assets/hardware/chorus_thumb.png
        assets/hardware/flanger.png assets/hardware/flanger_panel.png assets/hardware/flanger_thumb.png
        assets/hardware/phaser.png assets/hardware/phaser_panel.png assets/hardware/phaser_thumb.png
        assets/hardware/tremolo.png assets/hardware/tremolo_panel.png assets/hardware/tremolo_thumb.png
        assets/hardware/harmonic_tremolo.png assets/hardware/harmonic_tremolo_panel.png assets/hardware/harmonic_tremolo_thumb.png
        assets/hardware/vibrato.png assets/hardware/vibrato_panel.png assets/hardware/vibrato_thumb.png
        assets/hardware/rotary.png assets/hardware/rotary_panel.png assets/hardware/rotary_thumb.png
        assets/hardware/vibe.png assets/hardware/vibe_panel.png assets/hardware/vibe_thumb.png
        assets/hardware/auto_pan.png assets/hardware/auto_pan_panel.png assets/hardware/auto_pan_thumb.png
        assets/hardware/bucket_brigade.png assets/hardware/bucket_brigade_panel.png assets/hardware/bucket_brigade_thumb.png
        assets/hardware/tape_echo.png assets/hardware/tape_echo_panel.png assets/hardware/tape_echo_thumb.png
        assets/hardware/ping_pong.png assets/hardware/ping_pong_panel.png assets/hardware/ping_pong_thumb.png
        assets/hardware/reverse_delay.png assets/hardware/reverse_delay_panel.png assets/hardware/reverse_delay_thumb.png
        assets/hardware/multi_tap.png assets/hardware/multi_tap_panel.png assets/hardware/multi_tap_thumb.png
        assets/hardware/ducking_delay.png assets/hardware/ducking_delay_panel.png assets/hardware/ducking_delay_thumb.png
        assets/hardware/modulated_delay.png assets/hardware/modulated_delay_panel.png assets/hardware/modulated_delay_thumb.png
        assets/hardware/shimmer_delay.png assets/hardware/shimmer_delay_panel.png assets/hardware/shimmer_delay_thumb.png
        assets/hardware/room_reverb.png assets/hardware/room_reverb_panel.png assets/hardware/room_reverb_thumb.png
        assets/hardware/plate_reverb.png assets/hardware/plate_reverb_panel.png assets/hardware/plate_reverb_thumb.png
        assets/hardware/spring_reverb.png assets/hardware/spring_reverb_panel.png assets/hardware/spring_reverb_thumb.png
        assets/hardware/chamber_reverb.png assets/hardware/chamber_reverb_panel.png assets/hardware/chamber_reverb_thumb.png
        assets/hardware/cathedral_reverb.png assets/hardware/cathedral_reverb_panel.png assets/hardware/cathedral_reverb_thumb.png
        assets/hardware/ambient_reverb.png assets/hardware/ambient_reverb_panel.png assets/hardware/ambient_reverb_thumb.png
        assets/hardware/shimmer_reverb.png assets/hardware/shimmer_reverb_panel.png assets/hardware/shimmer_reverb_thumb.png
        assets/hardware/reverse_reverb.png assets/hardware/reverse_reverb_panel.png assets/hardware/reverse_reverb_thumb.png
        assets/hardware/convolution_reverb.png assets/hardware/convolution_reverb_panel.png assets/hardware/convolution_reverb_thumb.png
        assets/hardware/graphic_eq.png assets/hardware/graphic_eq_panel.png assets/hardware/graphic_eq_thumb.png
        assets/hardware/ten_band_eq.png assets/hardware/ten_band_eq_panel.png assets/hardware/ten_band_eq_thumb.png
        assets/hardware/high_pass.png assets/hardware/high_pass_panel.png assets/hardware/high_pass_thumb.png
        assets/hardware/low_pass.png assets/hardware/low_pass_panel.png assets/hardware/low_pass_thumb.png
        assets/hardware/wah.png assets/hardware/wah_panel.png assets/hardware/wah_thumb.png assets/hardware/wah_treadle.png
        assets/hardware/auto_wah.png assets/hardware/auto_wah_panel.png assets/hardware/auto_wah_thumb.png
        assets/hardware/envelope_filter.png assets/hardware/envelope_filter_panel.png assets/hardware/envelope_filter_thumb.png
        assets/hardware/resonant_filter.png assets/hardware/resonant_filter_panel.png assets/hardware/resonant_filter_thumb.png
        assets/hardware/acoustic_simulator.png assets/hardware/acoustic_simulator_panel.png assets/hardware/acoustic_simulator_thumb.png
        assets/hardware/knob.png assets/hardware/manifest.json
        assets/hardware/volume_pedal.png assets/hardware/volume_pedal_panel.png assets/hardware/volume_pedal_thumb.png
        assets/hardware/volume_pedal_treadle.png
        assets/hardware/expander.png assets/hardware/expander_panel.png assets/hardware/expander_thumb.png
        assets/hardware/limiter.png assets/hardware/limiter_panel.png)
    set_target_properties(CyfrinHardware PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_sources(CyfrinTone PRIVATE
        apps/plugin/Processor.cpp
        src/features/looper/LoopExport.cpp
        src/features/looper/LooperFootswitch.cpp
        src/features/midi/MidiSwitches.cpp
        src/features/midi/MidiPresetPrograms.cpp
        src/features/neural-modeling/NamLibrary.cpp
        src/features/recorder/ReampLibrary.cpp
        src/features/recorder/Recorder.cpp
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
        src/ui/components/NamLibraryView.cpp
        src/ui/hardware/CabinetPanel.cpp
        src/ui/components/GearBrowser.cpp
        src/ui/components/EqResponse.cpp
        src/ui/components/GearTile.cpp
        src/ui/components/LooperView.cpp
        src/ui/hardware/HardwareStage.cpp
        src/ui/components/MonitorView.cpp
        src/ui/components/PracticeView.cpp
        src/ui/components/LiveView.cpp
        src/ui/components/RecorderView.cpp
        src/ui/components/TunerView.cpp
        src/ui/components/PresetLibrary.cpp
        src/ui/components/SignalChain.cpp
        src/ui/controls/StudioControl.cpp
        src/ui/controls/MidiSwitchMenu.cpp
        src/ui/controls/DelayTimingControls.cpp
        src/ui/controls/MetronomeControls.cpp
        src/ui/theme/StudioTheme.cpp
        src/ui/components/StudioToolbar.cpp)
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
        cyfrin_core CyfrinHardware juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography
        PUBLIC juce::juce_recommended_config_flags)
    if(BUILD_TESTING)
        add_executable(cyfrin-recorder-tests
            tests/looper/LooperTests.cpp
            tests/recorder/RecorderTests.cpp
            tests/practice/PracticeTests.cpp
            tests/tuner/TunerTests.cpp)
        target_include_directories(cyfrin-recorder-tests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}" src
            $<TARGET_PROPERTY:juce::juce_audio_utils,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(cyfrin-recorder-tests PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
        target_link_libraries(cyfrin-recorder-tests PRIVATE CyfrinTone)
        add_test(NAME recorder COMMAND cyfrin-recorder-tests)
        add_test(NAME looper COMMAND cyfrin-recorder-tests --looper)
        add_test(NAME practice COMMAND cyfrin-recorder-tests --practice
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/practice-tone.mp3")
        add_test(NAME tuner COMMAND cyfrin-recorder-tests --tuner
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/audio/practice-tone.mp3")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_sources(CyfrinTone_Standalone PRIVATE apps/standalone/Standalone.cpp)
        target_include_directories(CyfrinTone_Standalone PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" src)
        target_compile_definitions(CyfrinTone_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
        cyfrin_enable_discrete_standalone_channels(CyfrinTone_Standalone)
    endif()
    set(artefacts "${CMAKE_CURRENT_BINARY_DIR}/CyfrinTone_artefacts/$<CONFIG>")
    install(FILES THIRD_PARTY_LICENSES.md DESTINATION share/doc/cyfrin-tone COMPONENT CyfrinRuntime)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        install(TARGETS CyfrinTone_Standalone RUNTIME DESTINATION bin COMPONENT CyfrinRuntime)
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
