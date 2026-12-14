string(RANDOM LENGTH 12 ALPHABET "0123456789abcdef" suffix)
set(reference "${CMAKE_CURRENT_BINARY_DIR}/tone-reverb-${suffix}.wav")
execute_process(COMMAND "${renderer}" --render "${dry}" "${reference}" melodic-lead
    --set delay_on=0 --set plate_decay=2.6 --set plate_mix=30
    RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Could not render the lead reverb reference\n${errors}")
endif()

execute_process(COMMAND "${renderer}" --calibrate "${reference}" "${dry}" melodic-lead --range 6 10.5
    --di-range 6 7.6 RESULT_VARIABLE result OUTPUT_VARIABLE report ERROR_VARIABLE errors)
file(REMOVE "${reference}")
string(REGEX MATCH "Reference reverb decay estimate ([0-9.]+) s [(]60 dB extrapolated[)]" match "${report}")
set(seconds "${CMAKE_MATCH_1}")
if(NOT result EQUAL 0 OR NOT match OR NOT seconds GREATER_EQUAL 2.0 OR NOT seconds LESS_EQUAL 2.65)
    message(FATAL_ERROR "Incorrect Melodic Lead reverb decay estimate\n${report}\n${errors}")
endif()
