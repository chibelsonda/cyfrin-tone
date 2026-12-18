function(cyfrin_replace_juce_code variable before after description)
    string(REPLACE "${before}" "${after}" patched "${${variable}}")
    if(patched STREQUAL "${${variable}}")
        message(FATAL_ERROR "Review the JUCE patch for ${description} with this JUCE version")
    endif()
    set(${variable} "${patched}" PARENT_SCOPE)
endfunction()

function(cyfrin_use_audio_devices_overlay module_dir generated_dir)
    set(module_source "${module_dir}/juce_audio_devices.cpp")
    set(generated_module "${generated_dir}/juce_audio_devices.cpp")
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

function(cyfrin_patch_juce_alsa)
    get_target_property(module_root juce_audio_devices INTERFACE_JUCE_MODULE_PATH)
    set(module_dir "${module_root}/juce_audio_devices")
    set(alsa_source "${module_dir}/native/juce_ALSA_linux.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${alsa_source}")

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

    # The UMC204HD can return ENXIO from the implicit PREPARE after accepting a
    # rate change. Reapply the negotiated parameters on the same handle before
    # streaming. PREPARE alone failed on this interface, even after a 50 ms wait.
    set(original_params [=[&samplesPerPeriod, &dir))
            || JUCE_ALSA_FAILED (snd_pcm_hw_params (handle, hwParams)))]=])
    set(retry_params [=[&samplesPerPeriod, &dir)))
            return false;

        auto setupResult = snd_pcm_hw_params (handle, hwParams);

        for (int waitMs : { 50, 100 })
        {
            if (setupResult != -ENXIO || snd_pcm_state (handle) != SND_PCM_STATE_SETUP)
                break;

            Thread::sleep (waitMs);
            setupResult = snd_pcm_hw_params (handle, hwParams);
        }

        if (JUCE_ALSA_FAILED (setupResult))]=])
    cyfrin_replace_juce_code(alsa_code "${original_params}" "${retry_params}" "ALSA USB rate change preparation")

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
    # Use thread lifetime so polling does not read the error string while ALSA may be writing it.
    cyfrin_replace_juce_code(alsa_code "return isStarted && internal.error.isEmpty();"
        "return isStarted && internal.isThreadRunning();" "ALSA stopped stream detection")

    # Build a local copy without changing a user's JUCE checkout or the fetched source.
    set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/juce-alsa")
    set(generated_alsa "${generated_dir}/native/juce_ALSA_linux.cpp")
    file(CONFIGURE OUTPUT "${generated_alsa}" CONTENT "${alsa_code}" @ONLY)
    cyfrin_use_audio_devices_overlay("${module_dir}" "${generated_dir}")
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
        "maxNumInputs = jmax (cyfrin::maximumRecorderInputs, bus->getDefaultLayout().size());" "standalone recording inputs")

    if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Windows|Darwin)$")
        # Preserve stereo defaults. The selector may enable an independent stereo headphone pair.
        cyfrin_replace_juce_code(code "maxNumOutputs = jmax (0, bus->getDefaultLayout().size());"
            "maxNumOutputs = jmax (4, bus->getDefaultLayout().size());" "standalone headphone outputs")
        # Extend both entry points to the same settings dialog, retaining JUCE's device selector.
        set(original_settings [=[
        auto content = std::make_unique<SettingsComponent> (*this, deviceManager, maxNumInputs, maxNumOutputs);
        content->setSize (500, 550);
        content->setToRecommendedSize();]=])
        set(tabbed_settings [=[
        auto content = std::make_unique<cyfrin::AudioSettingsView> (deviceManager, getMuteInputValue(), inputNoise,
            inputCalibration, audioPeaks, audioLoopback, [this] { return processor.get(); }, maxNumInputs, maxNumOutputs,
            getProcessorHasPotentialFeedbackLoop());]=])
        cyfrin_replace_juce_code(code "${original_settings}" "${tabbed_settings}" "standalone audio settings tabs")

        # Cyfrin shows input status beside the Studio input meter instead of the window banner.
        set(mute_banner_listener [=[
            if (owner.pluginHolder->getProcessorHasPotentialFeedbackLoop())
            {
                inputMutedValue.addListener (this);
                shouldShowNotification = inputMutedValue.getValue();
            }

]=])
        cyfrin_replace_juce_code(code "${mute_banner_listener}" "" "standalone input mute banner")

        set(measurement_members [=[
    AudioDeviceManager deviceManager;
    cyfrin::InputNoiseMeasurement inputNoise;
    cyfrin::InputGainCalibration inputCalibration;
    cyfrin::AudioPeakHold audioPeaks;
    cyfrin::AudioLoopbackMeasurement audioLoopback;
    cyfrin::NamReampTransport namReamp;]=])
        cyfrin_replace_juce_code(code "    AudioDeviceManager deviceManager;" "${measurement_members}"
            "standalone audio measurements")
        set(pre_mute_measurements [=[
        // The first enabled input is the guitar channel. Measure it before the app mutes or adjusts it.
        const auto* guitarInput = numInputChannels > 0 ? inputChannelData[0] : nullptr;
        inputNoise.process (guitarInput, numSamples);
        inputCalibration.process (guitarInput, numSamples);
        audioPeaks.processInput (inputChannelData, numInputChannels, numSamples);

        const auto inputMuted = muteInput.load();
        if (! inputMuted)
            namReamp.interrupt();

        if (namReamp.process (inputChannelData, numInputChannels, outputChannelData, numOutputChannels, numSamples))
        {
            audioPeaks.processOutput (outputChannelData, numOutputChannels, numSamples);
            return;
        }

        if (! inputMuted && audioLoopback.active())
            audioLoopback.interrupt();

        if (audioLoopback.process (inputChannelData, numInputChannels, outputChannelData, numOutputChannels, numSamples))
        {
            audioPeaks.processOutput (outputChannelData, numOutputChannels, numSamples);
            return;
        }

        if (inputMuted)]=])
        cyfrin_replace_juce_code(code "        if (muteInput)" "${pre_mute_measurements}" "standalone pre-mute measurements")
        set(player_callback_end [=[
                                                 context);
    }]=])
        cyfrin_replace_juce_code(code "${player_callback_end}"
            "                                                 context);\n        audioPeaks.processOutput (outputChannelData, numOutputChannels, numSamples);\n    }"
            "standalone app output measurements")
        cyfrin_replace_juce_code(code "        player.audioDeviceAboutToStart (device);"
            "        const auto sampleRate = device->getCurrentSampleRate();\n        inputNoise.setSampleRate (sampleRate);\n        inputCalibration.setSampleRate (sampleRate);\n        audioPeaks.setSampleRate (sampleRate);\n        audioLoopback.interrupt();\n        namReamp.deviceChanged();\n        player.audioDeviceAboutToStart (device);"
            "standalone measurement reset on start")
        cyfrin_replace_juce_code(code "        player.audioDeviceStopped();"
            "        inputNoise.setSampleRate (0.0);\n        inputCalibration.setSampleRate (0.0);\n        audioPeaks.setSampleRate (0.0);\n        audioLoopback.interrupt();\n        namReamp.deviceChanged();\n        player.audioDeviceStopped();"
            "standalone measurement reset on stop")

        set(settings_entry [=[
    void showAudioSettingsDialog()
    {]=])
        set(settings_entry_cancel_reamp [=[
    void showAudioSettingsDialog()
    {
        // Diagnostics and device test sounds must be separate from a capture send.
        {
            const ScopedLock lock (deviceManager.getAudioCallbackLock());
            namReamp.deviceChanged();
        }]=])
        cyfrin_replace_juce_code(code "${settings_entry}" "${settings_entry_cancel_reamp}" "reamp stop before audio settings")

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
