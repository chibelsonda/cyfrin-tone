function(cyfrin_replace_juce_code variable before after description)
    string(REPLACE "${before}" "${after}" patched "${${variable}}")
    if(patched STREQUAL "${${variable}}")
        message(FATAL_ERROR "Review the JUCE patch for ${description} with this JUCE version")
    endif()
    set(${variable} "${patched}" PARENT_SCOPE)
endfunction()

function(cyfrin_patch_juce_alsa)
    get_target_property(module_root juce_audio_devices INTERFACE_JUCE_MODULE_PATH)
    set(module_dir "${module_root}/juce_audio_devices")
    set(module_source "${module_dir}/juce_audio_devices.cpp")
    set(alsa_source "${module_dir}/native/juce_ALSA_linux.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${module_source}" "${alsa_source}")

    file(READ "${alsa_source}" alsa_code)
    # Keep hardware stream widths independent of the channels passed to the callback.
    # https://github.com/juce-framework/JUCE/issues/1742
    set(old_input_setup [=[
            ensureMinimumNumBitsSet (currentInputChans, (int) minChansIn);

            if (! inputDevice->setParameters ((unsigned int) sampleRate,
                                              jlimit ((int) minChansIn, (int) maxChansIn, currentInputChans.getHighestBit() + 1),
                                              bufferSize))]=])
    set(new_input_setup [=[
            // Configure the physical stream separately from the selected callback channels.
            if (! inputDevice->setParameters ((unsigned int) sampleRate, maxInputsRequested, bufferSize))]=])
    cyfrin_replace_juce_code(alsa_code "${old_input_setup}" "${new_input_setup}" "ALSA input selection")
    set(old_output_expansion [=[
        ensureMinimumNumBitsSet (outputChannels, (int) minChansOut);

]=])
    cyfrin_replace_juce_code(alsa_code "${old_output_expansion}" "" "ALSA output selection")
    set(old_output_setup [=[
            if (! outputDevice->setParameters ((unsigned int) sampleRate,
                                               jlimit ((int) minChansOut, (int) maxChansOut,
                                                       currentOutputChans.getHighestBit() + 1),
                                               bufferSize))]=])
    set(new_output_setup [=[
            if (! outputDevice->setParameters ((unsigned int) sampleRate, maxOutputsRequested, bufferSize))]=])
    cyfrin_replace_juce_code(alsa_code "${old_output_setup}" "${new_output_setup}" "ALSA output width")
    set(unused_helper [=[
static void ensureMinimumNumBitsSet (BigInteger& chans, int minNumChans)
{
    int i = 0;

    while (chans.countNumberOfSetBits() < minNumChans)
        chans.setBit (i++);
}

]=])
    cyfrin_replace_juce_code(alsa_code "${unused_helper}" "" "ALSA channel mask expansion")

    # Backport JUCE's duplex playback prefill before the capture read starts the stream.
    # https://github.com/juce-framework/JUCE/commit/c8193558e11d54e04713436dc1aa50e64c6471ef
    set(duplex_start [=[
        startThread (Priority::high);

        int count = 1000;]=])
    set(prefilled_start [=[
        if (inputDevice != nullptr && outputDevice != nullptr && outputLatency > 0)
        {
            AudioBuffer<float> silence (outputChannelBuffer.getNumChannels(), outputLatency);
            silence.clear();

            if (! outputDevice->writeToOutputDevice (silence, outputLatency))
                JUCE_ALSA_LOG ("Failed to pre-fill the output device buffer");
        }

        startThread (Priority::high);

        int count = 1000;]=])
    cyfrin_replace_juce_code(alsa_code "${duplex_start}" "${prefilled_start}" "ALSA duplex startup")

    # The settings panel reads native dropout counts while the device thread is running.
    cyfrin_replace_juce_code(alsa_code "int underrunCount = 0, overrunCount = 0;"
        "std::atomic<int> underrunCount { 0 }, overrunCount { 0 };" "ALSA dropout counters")
    cyfrin_replace_juce_code(alsa_code "result += outputDevice->underrunCount;"
        "result += outputDevice->underrunCount.load (std::memory_order_relaxed);" "ALSA underrun counter polling")
    cyfrin_replace_juce_code(alsa_code "result += inputDevice->overrunCount;"
        "result += inputDevice->overrunCount.load (std::memory_order_relaxed);" "ALSA overrun counter polling")

    set(already_scanned [=[
        if (hasScanned)
            return;

        hasScanned = true;]=])
    cyfrin_replace_juce_code(alsa_code "${already_scanned}" "        hasScanned = true;" "ALSA hotplug rescan")
    cyfrin_replace_juce_code(alsa_code "return isStarted && internal.error.isEmpty();"
        "return isStarted && internal.isThreadRunning() && internal.error.isEmpty();" "ALSA stopped stream detection")

    # Build a local copy without changing a user's JUCE checkout or the fetched source.
    set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/juce-alsa")
    set(generated_module "${generated_dir}/juce_audio_devices.cpp")
    set(generated_alsa "${generated_dir}/native/juce_ALSA_linux.cpp")
    file(CONFIGURE OUTPUT "${generated_alsa}" CONTENT "${alsa_code}" @ONLY)
    configure_file("${module_source}" "${generated_module}" COPYONLY)

    get_target_property(module_sources juce_audio_devices INTERFACE_SOURCES)
    if(NOT module_source IN_LIST module_sources)
        message(FATAL_ERROR "Could not locate the JUCE audio devices module source")
    endif()
    list(REMOVE_ITEM module_sources "${module_source}")
    list(APPEND module_sources "${generated_module}")
    set_property(TARGET juce_audio_devices PROPERTY INTERFACE_SOURCES "${module_sources}")
    set_source_files_properties("${generated_module}" PROPERTIES INCLUDE_DIRECTORIES "${module_dir}")
endfunction()

function(cyfrin_enable_discrete_standalone_channels target)
    get_target_property(module_root juce_audio_plugin_client INTERFACE_JUCE_MODULE_PATH)
    set(header "juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h")
    set(source "${module_root}/${header}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" code)
    set(stereo_pairs [=[
                              (pluginHolder.processor.get() != nullptr && pluginHolder.processor->producesMidi()),
                              true, false),]=])
    set(discrete_channels [=[
                              (pluginHolder.processor.get() != nullptr && pluginHolder.processor->producesMidi()),
                              false, false),]=])
    cyfrin_replace_juce_code(code "${stereo_pairs}" "${discrete_channels}" "standalone channel selection")
    cyfrin_replace_juce_code(code "maxNumInputs = jmax (0, bus->getDefaultLayout().size());"
        "maxNumInputs = jmax (2, bus->getDefaultLayout().size());" "standalone guitar and microphone inputs")

    if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Windows|Darwin)$")
        # Extend both entry points to the same settings dialog, retaining JUCE's device selector.
        set(status_initialiser [=[
              deviceStatus (deviceManagerToUse, owner.getMuteInputValue(), owner.inputNoise, [this]
              {
                  return owner.processor != nullptr ? owner.processor->getLatencySamples() : 0;
              }),
              shouldMuteLabel  (]=])
        cyfrin_replace_juce_code(code "              shouldMuteLabel  (" "${status_initialiser}" "standalone audio status setup")
        cyfrin_replace_juce_code(code "            addAndMakeVisible (deviceSelector);"
            "            addAndMakeVisible (deviceSelector);\n            addAndMakeVisible (deviceStatus);" "standalone audio status visibility")
        cyfrin_replace_juce_code(code "            deviceSelector.setBounds (r);"
            "            deviceStatus.setBounds (r.removeFromBottom (cyfrin::AudioDeviceStatus::panelHeight));\n            deviceSelector.setBounds (r);"
            "standalone audio status layout")
        cyfrin_replace_juce_code(code "deviceSelector.getHeight() + extraHeight"
            "deviceSelector.getHeight() + extraHeight + cyfrin::AudioDeviceStatus::panelHeight" "standalone audio status height")
        cyfrin_replace_juce_code(code "        AudioDeviceSelectorComponent deviceSelector;"
            "        AudioDeviceSelectorComponent deviceSelector;\n        cyfrin::AudioDeviceStatus deviceStatus;" "standalone audio status member")

        cyfrin_replace_juce_code(code "    AudioDeviceManager deviceManager;"
            "    AudioDeviceManager deviceManager;\n    cyfrin::InputNoiseMeasurement inputNoise;" "standalone noise measurement member")
        cyfrin_replace_juce_code(code "        if (muteInput)"
            "        inputNoise.process (numInputChannels > 0 ? inputChannelData[0] : nullptr, numSamples);\n\n        if (muteInput)"
            "standalone pre-mute noise capture")
        cyfrin_replace_juce_code(code "        player.audioDeviceAboutToStart (device);"
            "        inputNoise.setSampleRate (device->getCurrentSampleRate());\n        player.audioDeviceAboutToStart (device);"
            "standalone noise reset on start")
        cyfrin_replace_juce_code(code "        player.audioDeviceStopped();"
            "        inputNoise.setSampleRate (0.0);\n        player.audioDeviceStopped();" "standalone noise reset on stop")

        set(scrollable_settings [=[
        auto viewport = std::make_unique<Viewport>();
        viewport->setScrollBarsShown (true, false);
        const auto* display = Desktop::getInstance().getDisplays().getDisplayForPoint (Desktop::getMousePosition());
        const auto heightLimit = display != nullptr ? jmax (120, display->userArea.getHeight() - 72) : 528;
        viewport->setSize (content->getWidth() + viewport->getScrollBarThickness(), jmin (content->getHeight(), heightLimit));
        viewport->setViewedComponent (content.release(), true);
        o.content.setOwned (viewport.release());]=])
        cyfrin_replace_juce_code(code "        o.content.setOwned (content.release());" "${scrollable_settings}"
            "scrollable standalone audio settings")
    endif()

    set(overlay "${CMAKE_CURRENT_BINARY_DIR}/juce-standalone")
    file(CONFIGURE OUTPUT "${overlay}/${header}" CONTENT "${code}" @ONLY)
    target_include_directories(${target} BEFORE PRIVATE "${overlay}")
endfunction()
