string(RANDOM LENGTH 12 ALPHABET "0123456789abcdef" suffix)
set(folder "${CMAKE_CURRENT_BINARY_DIR}/tone-rig-ranking-${suffix}")
file(MAKE_DIRECTORY "${folder}")
set(reference "${folder}/reference.wav")
execute_process(COMMAND "${renderer}" --render "${dry}" "${reference}" vesper-clean
    --cabinet bramble-1x12 --set amp_model=5 RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Could not render the reference pair\n${errors}")
endif()

execute_process(COMMAND "${renderer}" --calibrate "${reference}" "${dry}" vesper-clean --range 1 1.7
    --di-range 1 1.7 --rank-rigs --ab-dir "${folder}/comparison"
    RESULT_VARIABLE result OUTPUT_VARIABLE report ERROR_VARIABLE errors)
string(REGEX MATCH "Offline render overrides\n +([^\n]+)" overrides "${report}")
set(override_options "${CMAKE_MATCH_1}")
if(NOT result EQUAL 0 OR NOT report MATCHES "Calibrating Crownline 30 / Bramble"
   OR NOT report MATCHES "Reference overtone change vs dry DI" OR NOT report MATCHES "Overtone error 0\\.00 to 0\\.00 dB"
   OR NOT report MATCHES "Phrase loudness  A -23\\.00 LUFS \\| B -23\\.00 LUFS"
   OR NOT overrides MATCHES "--cabinet bramble-1x12 --set amp_model=5\\.0")
    message(FATAL_ERROR "Ranked calibration failed\n${report}\n${errors}")
endif()
file(GLOB clips RELATIVE "${folder}/comparison" "${folder}/comparison/*.wav")
if(NOT clips STREQUAL "A-before.wav;B-calibrated.wav")
    message(FATAL_ERROR "Ranked calibration did not write both comparison clips")
endif()

separate_arguments(options NATIVE_COMMAND "${override_options}")
set(reproduced "${folder}/reproduced.wav")
execute_process(COMMAND "${renderer}" --render "${dry}" "${reproduced}" vesper-clean ${options}
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Printed options could not reproduce the winner\n${errors}")
endif()
file(SHA256 "${reference}" reference_hash)
file(SHA256 "${reproduced}" reproduced_hash)
file(REMOVE_RECURSE "${folder}")
if(NOT reference_hash STREQUAL reproduced_hash)
    message(FATAL_ERROR "The printed overrides did not reproduce the reference render")
endif()
