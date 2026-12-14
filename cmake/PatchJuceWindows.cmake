function(cyfrin_patch_juce_windows_audio)
    get_target_property(module_root juce_audio_devices INTERFACE_JUCE_MODULE_PATH)
    set(module_dir "${module_root}/juce_audio_devices")
    set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/juce-windows-audio")

    # Audio-device settings read the counters while the driver is running.
    # Keep the driver updates atomic and use relaxed ordering for statistics only.
    foreach(backend IN ITEMS WASAPI DirectSound ASIO)
        set(filename "native/juce_${backend}_windows.cpp")
        set(source "${module_dir}/${filename}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" code)

        if(backend STREQUAL "DirectSound")
            cyfrin_replace_juce_code(code "int bitDepth, xruns;"
                "int bitDepth;\n    std::atomic<int> xruns { 0 };" "${backend} counter storage")
            cyfrin_replace_juce_code(code "outChans[0]->xruns : -1"
                "outChans[0]->xruns.load (std::memory_order_relaxed) : -1" "${backend} counter read")
        else()
            cyfrin_replace_juce_code(code "int xruns = 0;"
                "std::atomic<int> xruns { 0 };" "${backend} counter storage")
            if(backend STREQUAL "WASAPI")
                cyfrin_replace_juce_code(code "inputDevice->xruns : -1"
                    "inputDevice->xruns.load (std::memory_order_relaxed) : -1" "${backend} counter read")
            else()
                cyfrin_replace_juce_code(code "return xruns;"
                    "return xruns.load (std::memory_order_relaxed);" "${backend} counter read")
                cyfrin_replace_juce_code(code "xruns = -1;"
                    "xruns.store (-1, std::memory_order_relaxed);" "${backend} unavailable counter")
            endif()
        endif()

        set(increment "xruns++;")
        if(backend STREQUAL "ASIO")
            set(increment "++xruns;")
        endif()
        cyfrin_replace_juce_code(code "${increment}"
            "xruns.fetch_add (1, std::memory_order_relaxed);" "${backend} counter update")
        cyfrin_replace_juce_code(code "xruns = 0;"
            "xruns.store (0, std::memory_order_relaxed);" "${backend} counter reset")
        file(CONFIGURE OUTPUT "${generated_dir}/${filename}" CONTENT "${code}" @ONLY)
    endforeach()

    cyfrin_use_audio_devices_overlay("${module_dir}" "${generated_dir}")
endfunction()
