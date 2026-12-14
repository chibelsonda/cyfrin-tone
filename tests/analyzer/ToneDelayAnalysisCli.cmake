string(RANDOM LENGTH 12 ALPHABET "0123456789abcdef" suffix)
set(reference "${CMAKE_CURRENT_BINARY_DIR}/tone-delay-${suffix}.wav")
execute_process(COMMAND "${renderer}" --render "${dry}" "${reference}" melodic-lead
    --set delay_time=347 --set delay_sync=0 RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Could not render the lead delay reference\n${errors}")
endif()

execute_process(COMMAND "${renderer}" --calibrate "${reference}" "${dry}" melodic-lead --range 0.4 2.8
    --di-range 0.4 2.8 RESULT_VARIABLE result OUTPUT_VARIABLE report ERROR_VARIABLE errors)
file(REMOVE "${reference}")
string(REGEX MATCH "Reference delay estimate [(]strongest repeat[)] L ([0-9.]+) ms [|] R ([0-9.]+) ms"
    match "${report}")
set(left "${CMAKE_MATCH_1}")
set(right "${CMAKE_MATCH_2}")
if(NOT result EQUAL 0 OR NOT match OR NOT left GREATER_EQUAL 345 OR NOT left LESS_EQUAL 349
   OR NOT right GREATER_EQUAL 404 OR NOT right LESS_EQUAL 408
   OR NOT report MATCHES "Reference reverb decay unresolved with a strong delay repeat")
    message(FATAL_ERROR "Incorrect Melodic Lead delay estimate\n${report}\n${errors}")
endif()
