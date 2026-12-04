# Regenerates the BMI reference into the build tree and compares it with the
# committed doc/BMI.md. Run by ctest with INTROSPECT, EXAMPLE_DIR, COMMITTED
# and GENERATED.
#
# The result does not depend on UEB_SUPPRESS_OUTPUTS or USE_EWTS: they change
# output buffer sizes and logging, not the variables, types, units or grids the
# BMI reports, so one committed doc/BMI.md holds for every configuration.

execute_process(
    COMMAND ${INTROSPECT} data/ueb/control.dat ${GENERATED}
    WORKING_DIRECTORY ${EXAMPLE_DIR}
    RESULT_VARIABLE rc ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "FAIL: bmi_introspect exited with ${rc}\n${err}")
endif()

execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${COMMITTED} ${GENERATED}
                RESULT_VARIABLE differ)
if(differ)
    find_program(_diff diff)
    if(_diff)
        execute_process(COMMAND ${_diff} -u ${COMMITTED} ${GENERATED})
    endif()
    message(FATAL_ERROR
        "FAIL: doc/BMI.md is out of date with the BMI code.\n"
        "Regenerate it with: cmake --build <build dir> --target bmi-docs")
endif()
message("PASS: doc/BMI.md matches the code")
