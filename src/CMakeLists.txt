#
# ueb-bmi/src/CMakeLists.txt
#
# Builds bmiuebcxx (the BMI library) and run_bmiuebcxx (a driver that links
# it). Expects the top-level CMakeLists to have found Boost, bmi-cxx
# (BMICXX_INCLUDE_DIRS) and netCDF (UEB_NETCDF_LIBS, UEB_NETCDF_INCLUDE_DIRS).

include(GNUInstallDirs)

set(UEB_PUBLIC_HEADERS
    bmi/bmi_ueb.hxx
    bmi/ControlFile.hxx
    bmi/ForcingVariables.hxx
    bmi/OutControl.hxx
    bmi/Parameters.hxx
    bmi/SiteVariables.hxx
    bmi/VarInfo.hxx
    bmi/vecbuf.hpp
    bmi/Watershed.hxx
    ueb/uebpgdecls.h
    utilities/Logger.hpp)

set(UEB_SOURCES
    bmi/bmi_ueb.cxx
    bmi/ControlFile.cxx
    bmi/ForcingVariables.cxx
    bmi/OutControl.cxx
    bmi/Parameters.cxx
    bmi/SiteVariables.cxx
    bmi/Watershed.cxx
    ueb/canopy.cpp
    ueb/matrixnvector.cpp
    ueb/ncfunctions.cpp
    ueb/snowdgtv.cpp
    ueb/snowxv.cpp
    ueb/uebdecls.cpp
    ueb/uebinputs.cpp)

# uebinputs.cpp (inherited from upstream UEB) ignores the result of its 63
# fgets/fscanf calls on the input files. Where glibc's _FORTIFY_SOURCE is on by
# default (Ubuntu's GCC), each is a -Wunused-result warning, and CI builds
# with warnings as errors. Checking every read changes how bad input files
# fail, which belongs with validating the input files, so until then the
# warning is turned off for this file only.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(ueb/uebinputs.cpp PROPERTIES
        COMPILE_OPTIONS -Wno-unused-result)
endif()

# No VERSION/SOVERSION on purpose: the library is one file with no versioned
# symlinks, so it can be copied into an ngen build or image as is. Adding them
# means every copy step must follow symlinks (cp -L).
if(WIN32)
    add_library(bmiuebcxx ${UEB_SOURCES} ${UEB_PUBLIC_HEADERS})
else()
    add_library(bmiuebcxx SHARED ${UEB_SOURCES} ${UEB_PUBLIC_HEADERS})
endif()

# A minimum, so a parent project that builds with a newer standard (ngen uses
# C++20) still can.
target_compile_features(bmiuebcxx PUBLIC cxx_std_17)

# ngen loads bmi_model_create/bmi_model_destroy with dlsym, and builds with
# CMAKE_CXX_VISIBILITY_PRESET=hidden. Export symbols regardless of the parent's
# default. (run_bmiuebcxx and bmi_introspect also use the BmiUEB class itself,
# so the whole library stays visible rather than just those two functions.)
set_target_properties(bmiuebcxx PROPERTIES
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF
    PUBLIC_HEADER "${UEB_PUBLIC_HEADERS}")

# Public headers include bmi.hxx, netcdf.h and boost/serialization, so these
# are PUBLIC. Installed headers go into include/ueb/ (they include each other by
# bare name, so that directory is the include path).
target_include_directories(bmiuebcxx PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/bmi>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/ueb>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/utilities>"
    "$<BUILD_INTERFACE:${BMICXX_INCLUDE_DIRS}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/ueb>")
if(UEB_NETCDF_INCLUDE_DIRS)
    target_include_directories(bmiuebcxx PUBLIC "$<BUILD_INTERFACE:${UEB_NETCDF_INCLUDE_DIRS}>")
endif()
target_link_libraries(bmiuebcxx PUBLIC ${UEB_NETCDF_LIBS} Boost::serialization)

# Both defines change what the public headers declare (bmi_ueb.hxx's output
# methods, Logger.hpp's implementation), so they are PUBLIC: anything that
# includes those headers must see the same values the library was built with.
if(UEB_SUPPRESS_OUTPUTS)
    message(STATUS "UEB compiled to not create its own outputs")
    target_compile_definitions(bmiuebcxx PUBLIC UEB_SUPPRESS_OUTPUTS)
endif()

if(USE_EWTS)
    message(STATUS "UEB compiled with EWTS logging")

    # --- EWTS (installed from nwm-ewts) ---
    find_package(ewts CONFIG QUIET)
    if(NOT ewts_FOUND)
        message(FATAL_ERROR
            "USE_EWTS is ON but the EWTS package (nwm-ewts) was not found.\n"
            "Either install nwm-ewts and point CMake at it, e.g.\n"
            "  -DCMAKE_PREFIX_PATH=/path/to/ewts/install   (or -Dewts_DIR=.../lib/cmake/ewts)\n"
            "or build without EWTS (logging goes to stdout) with\n"
            "  -DUSE_EWTS=OFF")
    endif()

    # Nothing references the ngen bridge directly; it must stay linked so it
    # registers itself when loaded. GNU ld (and lld) drop such libraries under
    # --as-needed, which some distributions turn on by default. Apple's ld64
    # keeps every listed dylib and rejects these flags.
    if(APPLE)
        set(_ueb_ewts_bridge ewts::ewts_ngen_bridge)
    else()
        set(_ueb_ewts_bridge "-Wl,--no-as-needed" ewts::ewts_ngen_bridge "-Wl,--as-needed")
    endif()
    target_link_libraries(bmiuebcxx PUBLIC ewts::ewts_cpp ${_ueb_ewts_bridge})
    target_compile_definitions(bmiuebcxx PUBLIC UEB_USE_EWTS)
else()
    message(STATUS "UEB compiled with stdout fallback logging")
endif()

# -----------------------------------------------------------------------------
add_executable(run_bmiuebcxx bmi/bmi_main.cxx)
target_link_libraries(run_bmiuebcxx PRIVATE bmiuebcxx)
# Find libbmiuebcxx in ../lib once installed (the build tree has its own RPATH).
if(APPLE)
    set_target_properties(run_bmiuebcxx PROPERTIES
        INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
else()
    set_target_properties(run_bmiuebcxx PROPERTIES
        INSTALL_RPATH "\$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
endif()

# -----------------------------------------------------------------------------
# prefix is found relative to the .pc file itself, so it stays right when
# installing with `cmake --install --prefix` to somewhere other than
# CMAKE_INSTALL_PREFIX.
file(RELATIVE_PATH UEB_PC_TO_PREFIX
     "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig" "${CMAKE_INSTALL_PREFIX}")
string(REGEX REPLACE "/$" "" UEB_PC_TO_PREFIX "${UEB_PC_TO_PREFIX}")
# The same defines bmiuebcxx passes to its users (see above).
set(UEB_PC_DEFINES "")
if(UEB_SUPPRESS_OUTPUTS)
    string(APPEND UEB_PC_DEFINES " -DUEB_SUPPRESS_OUTPUTS")
endif()
if(USE_EWTS)
    string(APPEND UEB_PC_DEFINES " -DUEB_USE_EWTS")
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/uebcxx.pc.cmake
               ${CMAKE_CURRENT_BINARY_DIR}/uebcxx.pc @ONLY)

install(
  TARGETS run_bmiuebcxx
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(
  TARGETS bmiuebcxx
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/ueb
)
install(
  FILES ${CMAKE_CURRENT_BINARY_DIR}/uebcxx.pc
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)
