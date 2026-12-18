# Installs the build into a scratch prefix, then compiles and runs
# consumer.cxx against that install using pkg-config. Run by ctest; see
# tests/CMakeLists.txt for the variables it is given:
#   BUILD_DIR, CONFIG, PREFIX, PKG_CONFIG, CXX, SOURCE, WORK_DIR, FLAGS_FILE
# FLAGS_FILE sets UEB_DEP_INCLUDES and UEB_EXTRA_FLAGS.

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc
                    OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        string(REPLACE ";" " " cmd "${ARGN}")
        message(FATAL_ERROR "FAIL: ${cmd}\n${out}${err}")
    endif()
    set(RUN_OUTPUT "${out}" PARENT_SCOPE)
endfunction()

include(${FLAGS_FILE})

file(REMOVE_RECURSE ${PREFIX})
set(_config_args "")
if(CONFIG)
    set(_config_args --config ${CONFIG})
endif()
run(${CMAKE_COMMAND} --install ${BUILD_DIR} --prefix ${PREFIX} ${_config_args})

# Only what the .pc file says, from the installed copy.
set(ENV{PKG_CONFIG_PATH} "")
set(ENV{PKG_CONFIG_LIBDIR} "")
file(GLOB_RECURSE _pc ${PREFIX}/*/uebcxx.pc)
if(NOT _pc)
    message(FATAL_ERROR "FAIL: no uebcxx.pc under ${PREFIX}")
endif()
get_filename_component(_pcdir ${_pc} DIRECTORY)
set(ENV{PKG_CONFIG_PATH} ${_pcdir})
run(${PKG_CONFIG} --cflags --libs uebcxx)
string(STRIP "${RUN_OUTPUT}" _pcflags)
separate_arguments(_pcflags UNIX_COMMAND "${_pcflags}")
message(STATUS "pkg-config uebcxx: ${_pcflags}")

set(_dep_flags "")
foreach(d IN LISTS UEB_DEP_INCLUDES)
    list(APPEND _dep_flags "-I${d}")
endforeach()

# The installed library has no RPATH entry for its own directory; point the
# consumer at it.
run(${PKG_CONFIG} --variable=libdir uebcxx)
string(STRIP "${RUN_OUTPUT}" _libdir)

set(_exe ${WORK_DIR}/consumer)
run(${CXX} -std=c++17 ${UEB_EXTRA_FLAGS} ${SOURCE} ${_pcflags} ${_dep_flags}
    -Wl,-rpath,${_libdir} -o ${_exe})

execute_process(COMMAND ${_exe} control.dat WORKING_DIRECTORY ${WORK_DIR}
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
message("${out}")
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "FAIL: consumer exited with ${rc}\n${err}")
endif()
