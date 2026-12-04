#
# ueb-bmi tests. Enabled with UEB_BUILD_TESTS (on by default only when ueb-bmi
# is the top-level project). Run with: cd cmake_build && ctest
#
# The model writes its outputs next to its inputs, so each test runs on its own
# copy of the example data in the build tree.

function(ueb_copy_example name dest)
    file(COPY ${PROJECT_SOURCE_DIR}/examples/${name}/ DESTINATION ${dest})
endfunction()

# Smoke test: the driver runs the file-driven single-cell example to the end.
set(_twdef ${CMAKE_CURRENT_BINARY_DIR}/run_twdef)
file(REMOVE_RECURSE ${_twdef})
ueb_copy_example(TWDEF_onecell ${_twdef})
add_test(NAME run_bmiuebcxx_twdef
         COMMAND run_bmiuebcxx control.dat
         WORKING_DIRECTORY ${_twdef})

# State serialization round trip (serialization_create/_state/_free).
add_executable(test_serialization test_serialization.cxx)
target_link_libraries(test_serialization PRIVATE bmiuebcxx)
set(_ser ${CMAKE_CURRENT_BINARY_DIR}/serialization)
file(REMOVE_RECURSE ${_ser})
ueb_copy_example(TWDEF_onecell ${_ser})
add_test(NAME serialization_round_trip
         COMMAND test_serialization control.dat
         WORKING_DIRECTORY ${_ser})

# dlopen the library the way ngen does and dlsym bmi_model_create and
# bmi_model_destroy (no model run). This build uses default visibility, so it
# does not test the visibility override in src/CMakeLists.txt that ngen's
# hidden-by-default build needs; ngen's ExternLibLoad.bmiuebcxx test checks
# that inside a real ngen build.
if(NOT WIN32)
    add_executable(test_dlopen test_dlopen.cxx)
    target_link_libraries(test_dlopen PRIVATE ${CMAKE_DL_LIBS})
    add_dependencies(test_dlopen bmiuebcxx)
    add_test(NAME dlopen_entry_points
             COMMAND test_dlopen $<TARGET_FILE:bmiuebcxx>)
endif()

# Install into a scratch prefix and build a program against it with only
# pkg-config's flags. Catches missing installed headers and a wrong uebcxx.pc.
find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND AND NOT WIN32)
    # uebcxx.pc does not declare bmi-cxx, netCDF, Boost or EWTS, so pass their
    # include paths: bmiuebcxx's (transitive) interface includes, minus its own
    # source directories, so the installed headers are what gets tested.
    # The consumer is also compiled and linked with this build's own
    # CMAKE_CXX_FLAGS/CMAKE_EXE_LINKER_FLAGS: with sanitizers on, a consumer
    # built without them cannot link or load the instrumented library.
    separate_arguments(_ueb_toolchain_flags UNIX_COMMAND
                       "${CMAKE_CXX_FLAGS} ${CMAKE_EXE_LINKER_FLAGS}")
    file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/install_consumer_flags.cmake
         CONTENT "set(_all \"$<TARGET_PROPERTY:bmiuebcxx,INTERFACE_INCLUDE_DIRECTORIES>\")
set(UEB_DEP_INCLUDES \"\")
foreach(d IN LISTS _all)
    string(FIND \"\${d}\" \"${PROJECT_SOURCE_DIR}/src/\" _pos)
    if(NOT _pos EQUAL 0)
        list(APPEND UEB_DEP_INCLUDES \"\${d}\")
    endif()
endforeach()
set(UEB_EXTRA_FLAGS \"$<$<BOOL:${CMAKE_OSX_SYSROOT}>:-isysroot;${CMAKE_OSX_SYSROOT}>\")
list(APPEND UEB_EXTRA_FLAGS \"${_ueb_toolchain_flags}\")
")
    set(_inst ${CMAKE_CURRENT_BINARY_DIR}/install_consumer)
    file(REMOVE_RECURSE ${_inst})
    ueb_copy_example(TWDEF_onecell ${_inst})
    add_test(NAME install_and_consume
             COMMAND ${CMAKE_COMMAND}
                 -DBUILD_DIR=${CMAKE_BINARY_DIR}
                 -DCONFIG=$<CONFIG>
                 -DPREFIX=${CMAKE_CURRENT_BINARY_DIR}/install_prefix
                 -DPKG_CONFIG=${PKG_CONFIG_EXECUTABLE}
                 -DCXX=${CMAKE_CXX_COMPILER}
                 -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/consumer.cxx
                 -DWORK_DIR=${_inst}
                 -DFLAGS_FILE=${CMAKE_CURRENT_BINARY_DIR}/install_consumer_flags.cmake
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/install_consumer.cmake)
else()
    message(STATUS "pkg-config not found: skipping the install_and_consume test")
endif()

# doc/BMI.md must match what bmi_introspect generates from the current code.
add_test(NAME bmi_docs_up_to_date
         COMMAND ${CMAKE_COMMAND}
             -DINTROSPECT=$<TARGET_FILE:bmi_introspect>
             -DEXAMPLE_DIR=${PROJECT_SOURCE_DIR}/examples/bmi_test
             -DCOMMITTED=${PROJECT_SOURCE_DIR}/doc/BMI.md
             -DGENERATED=${CMAKE_CURRENT_BINARY_DIR}/BMI.md
             -P ${CMAKE_CURRENT_SOURCE_DIR}/check_bmi_docs.cmake)
