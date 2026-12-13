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
    set(overlay "${CMAKE_CURRENT_BINARY_DIR}/juce-standalone")
    file(CONFIGURE OUTPUT "${overlay}/${header}" CONTENT "${code}" @ONLY)
    target_include_directories(${target} BEFORE PRIVATE "${overlay}")
endfunction()
