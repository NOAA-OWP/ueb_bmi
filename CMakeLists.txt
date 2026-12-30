#
# ueb-bmi: the Utah Energy Balance (UEB) snow model behind a C++ BMI.
#
# Requires:
#   - a C++17 compiler
#   - Boost >= 1.79 (serialization)
#   - netCDF-C (NETCDF_C_INCLUDE_DIR/NETCDF_C_LIB_DIR, a NetCDF::C target from
#     the parent project, the netCDF CMake package, or pkg-config)
#   - bmi-cxx's bmi.hxx (BMICXX_INCLUDE_DIRS; searched for in ../bmi-cxx,
#     then the usual include paths; or UEB_FETCH_BMICXX=ON to download it)
#   - nwm-ewts, only when USE_EWTS=ON. Off by default until EWTS is
#     refactored; UEB then logs to stdout.
#
# Output targets:
#   - bmiuebcxx       shared library loaded by ngen; exports bmi_model_create
#                     and bmi_model_destroy even when the parent project hides
#                     symbols by default
#   - run_bmiuebcxx   standalone driver: run_bmiuebcxx CONTROL_FILE
#   - bmi-docs        (not built by default) regenerates doc/BMI.md
#   - tests           with UEB_BUILD_TESTS=ON (default only in a top-level
#                     build); run with ctest
#

# 3.17 matches ngen's own minimum (3.17...3.26); standalone preset users need
# 3.21 anyway. Policies are set up to 3.31 so CMake 4.x (which removed
# compatibility with < 3.5) can configure it.
cmake_minimum_required(VERSION 3.17...3.31)

project(bmi-ueb-cxx
    VERSION 0.1
    DESCRIPTION "Utah Energy Balance snow model with a C++ BMI"
    LANGUAGES CXX)

# PROJECT_IS_TOP_LEVEL needs CMake 3.21.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(UEB_IS_TOP_LEVEL ON)
else()
    set(UEB_IS_TOP_LEVEL OFF)
endif()

option(UEB_SUPPRESS_OUTPUTS "Build where UEB BMI's Finalize() will not create outputs" OFF)
option(USE_EWTS "Build UEB BMI with EWTS logging" OFF)
option(UEB_BUILD_TESTS "Build UEB tests" ${UEB_IS_TOP_LEVEL})

# -----------------------------------------------------------------------------
# Boost (serialization), linked to bmiuebcxx in src/.
find_package(Boost 1.79.0 REQUIRED COMPONENTS serialization)

# -----------------------------------------------------------------------------
# bmi-cxx (header-only: bmi.hxx). Searched for in the ngen extern/ layout
# first, then CMAKE_PREFIX_PATH and the system include paths (where bmi-cxx's
# own install puts it). -DBMICXX_INCLUDE_DIRS=... skips the search.
# With UEB_FETCH_BMICXX=ON (set by the `standalone` preset), a missing header is
# downloaded at a pinned commit: the same one ngen's extern/bmi-cxx uses
# (v2.0.2 plus the virtual destructor fix and the <string>/<vector> includes).
option(UEB_FETCH_BMICXX "Download bmi.hxx if it is not found locally" OFF)
set(UEB_BMICXX_COMMIT "856e0a1ac8c4afc1a88fb1a3ace7b88008ec9bd6")
set(UEB_BMICXX_SHA256 "d2cfcd568848249ac685653eda4df375723bdd27faa663cd8bf07c12a858a17e")

# Two calls: HINTS are searched after CMAKE_PREFIX_PATH, so a bmi-cxx installed
# there would otherwise win over the copy ngen itself builds against. The
# second call does nothing if the first found it.
find_path(BMICXX_INCLUDE_DIRS bmi.hxx
    PATHS "${CMAKE_CURRENT_LIST_DIR}/../bmi-cxx" NO_DEFAULT_PATH
    DOC "Directory containing bmi-cxx's bmi.hxx")
find_path(BMICXX_INCLUDE_DIRS bmi.hxx
    DOC "Directory containing bmi-cxx's bmi.hxx")
if(NOT EXISTS "${BMICXX_INCLUDE_DIRS}/bmi.hxx" AND UEB_FETCH_BMICXX)
    set(BMICXX_INCLUDE_DIRS "${CMAKE_BINARY_DIR}/_deps/bmi-cxx")
    if(NOT EXISTS "${BMICXX_INCLUDE_DIRS}/bmi.hxx")
        message(STATUS "bmi-cxx: downloading bmi.hxx (csdms/bmi-cxx@${UEB_BMICXX_COMMIT})")
        # The hash is checked here rather than with EXPECTED_HASH, which adds
        # its own "cannot compute hash on failed download" error ahead of ours
        # when the download itself fails.
        set(_bmicxx_tmp "${BMICXX_INCLUDE_DIRS}/bmi.hxx.download")
        file(DOWNLOAD
            "https://raw.githubusercontent.com/csdms/bmi-cxx/${UEB_BMICXX_COMMIT}/bmi.hxx"
            "${_bmicxx_tmp}"
            STATUS _bmicxx_dl)
        list(GET _bmicxx_dl 0 _bmicxx_rc)
        if(NOT _bmicxx_rc EQUAL 0)
            file(REMOVE "${_bmicxx_tmp}")
            list(GET _bmicxx_dl 1 _bmicxx_msg)
            message(FATAL_ERROR "bmi-cxx download failed: ${_bmicxx_msg}\n"
                "Pass -DBMICXX_INCLUDE_DIRS=/path/to/bmi-cxx instead.")
        endif()
        file(SHA256 "${_bmicxx_tmp}" _bmicxx_hash)
        if(NOT _bmicxx_hash STREQUAL UEB_BMICXX_SHA256)
            file(REMOVE "${_bmicxx_tmp}")
            message(FATAL_ERROR "bmi-cxx download has the wrong SHA256:\n"
                "  expected ${UEB_BMICXX_SHA256}\n  got      ${_bmicxx_hash}\n"
                "Pass -DBMICXX_INCLUDE_DIRS=/path/to/bmi-cxx instead.")
        endif()
        file(RENAME "${_bmicxx_tmp}" "${BMICXX_INCLUDE_DIRS}/bmi.hxx")
    endif()
endif()
if(NOT EXISTS "${BMICXX_INCLUDE_DIRS}/bmi.hxx")
    if(BMICXX_INCLUDE_DIRS)
        set(_bmicxx_where "${BMICXX_INCLUDE_DIRS}/bmi.hxx does not exist")
    else()
        set(_bmicxx_where "searched ../bmi-cxx, CMAKE_PREFIX_PATH and the system include paths")
    endif()
    message(FATAL_ERROR
        "bmi-cxx header bmi.hxx not found (${_bmicxx_where}).\n"
        "Outside an ngen checkout, either use the standalone preset (downloads it):\n"
        "  cmake --preset standalone\n"
        "or pass the directory that contains bmi.hxx, e.g.\n"
        "  -DBMICXX_INCLUDE_DIRS=/path/to/ngen/extern/bmi-cxx\n"
        "(bmi-cxx: https://github.com/csdms/bmi-cxx)")
endif()
message(STATUS "bmi-cxx include: ${BMICXX_INCLUDE_DIRS}")

# -----------------------------------------------------------------------------
# netCDF-C. Order: explicit NETCDF_C_LIB_DIR/NETCDF_C_INCLUDE_DIR, then the
# parent project's NetCDF::C target, then the netCDF CMake package, then
# pkg-config (e.g. distro packages such as Fedora's netcdf-devel, which ship
# netcdf.pc but no netCDFConfig.cmake).
#
# Whichever way it is found, UEB_NETCDF_LIBS holds what bmiuebcxx links, with
# full paths or imported targets, so nothing relies on the linker's default
# search path (/usr/lib on Linux; Homebrew's /opt/homebrew/lib on macOS is not
# searched by default). UEB_NETCDF_INCLUDE_DIRS is set only when the libraries
# are not a target that carries its own include path.
set(UEB_NETCDF_INCLUDE_DIRS "")
if((NETCDF_C_LIB_DIR AND NOT NETCDF_C_INCLUDE_DIR) OR
   (NETCDF_C_INCLUDE_DIR AND NOT NETCDF_C_LIB_DIR))
    message(WARNING
        "netCDF: NETCDF_C_LIB_DIR and NETCDF_C_INCLUDE_DIR are used only together; "
        "with just one set, both are ignored and netCDF is searched for instead.")
endif()
if(NETCDF_C_LIB_DIR AND NETCDF_C_INCLUDE_DIR)
    find_library(UEB_NETCDF_LIBRARY NAMES netcdf PATHS ${NETCDF_C_LIB_DIR} NO_DEFAULT_PATH)
    if(NOT UEB_NETCDF_LIBRARY)
        message(FATAL_ERROR "netCDF: no netcdf library in NETCDF_C_LIB_DIR=${NETCDF_C_LIB_DIR}")
    endif()
    set(UEB_NETCDF_LIBS ${UEB_NETCDF_LIBRARY})
    set(UEB_NETCDF_INCLUDE_DIRS ${NETCDF_C_INCLUDE_DIR})
    message(STATUS "netCDF: using NETCDF_C_INCLUDE_DIR=${NETCDF_C_INCLUDE_DIR} library ${UEB_NETCDF_LIBRARY}")
elseif(TARGET NetCDF::C)
    # Built inside ngen: reuse the netCDF its FindNetCDF.cmake already found
    # rather than searching again (on case-insensitive filesystems such as
    # macOS's, find_package(netCDF) would re-run that same module).
    set(UEB_NETCDF_LIBS NetCDF::C)
    message(STATUS "netCDF: using parent project's NetCDF::C target")
else()
    # Same search as before (module or config mode), so a parent project's
    # FindnetCDF.cmake on CMAKE_MODULE_PATH still works.
    find_package(netCDF QUIET)
    if(netCDF_FOUND)
        if(TARGET netCDF::netcdf)
            # netCDF-C's own config package (Homebrew, conda, source installs).
            set(UEB_NETCDF_LIBS netCDF::netcdf)
        elseif(netCDF_LIBRARIES)
            # A find module that sets variables instead of a target.
            set(UEB_NETCDF_LIBS ${netCDF_LIBRARIES})
            set(UEB_NETCDF_INCLUDE_DIRS ${netCDF_INCLUDE_DIRS})
        else()
            message(FATAL_ERROR
                "netCDF: the netCDF package was found but gives neither a target nor "
                "netCDF_LIBRARIES. Pass\n"
                "  -DNETCDF_C_INCLUDE_DIR=/path/to/include -DNETCDF_C_LIB_DIR=/path/to/lib")
        endif()
        message(STATUS "netCDF: found CMake package (${UEB_NETCDF_LIBS})")
    else()
        find_package(PkgConfig QUIET)
        if(PKG_CONFIG_FOUND)
            pkg_check_modules(NETCDF QUIET IMPORTED_TARGET netcdf)
        endif()
        if(NETCDF_FOUND)
            set(UEB_NETCDF_LIBS PkgConfig::NETCDF)
            message(STATUS "netCDF: found via pkg-config (version ${NETCDF_VERSION})")
        else()
            message(FATAL_ERROR
                "netCDF-C not found (no netCDF CMake package, no netcdf.pc for pkg-config).\n"
                "Install netCDF-C development files, or pass\n"
                "  -DNETCDF_C_INCLUDE_DIR=/path/to/include -DNETCDF_C_LIB_DIR=/path/to/lib")
        endif()
    endif()
endif()

add_subdirectory(src)

# -----------------------------------------------------------------------------
# BMI reference documentation: `cmake --build <build dir> --target bmi-docs`
# writes doc/BMI.md.
# Built by default only with the tests, which check doc/BMI.md against it.
# Include paths, EWTS and the UEB_USE_EWTS / UEB_SUPPRESS_OUTPUTS defines all
# come from bmiuebcxx's PUBLIC usage requirements, so this tool compiles the
# same Logger.hpp and BmiUEB class layout as the library.
if(UEB_BUILD_TESTS)
    set(_ueb_introspect_exclude "")
else()
    set(_ueb_introspect_exclude EXCLUDE_FROM_ALL)
endif()
add_executable(bmi_introspect ${_ueb_introspect_exclude} tools/bmi_docs/bmi_introspect.cxx)
target_link_libraries(bmi_introspect PRIVATE bmiuebcxx)

add_custom_target(bmi-docs
    COMMAND bmi_introspect data/ueb/control.dat ${CMAKE_CURRENT_SOURCE_DIR}/doc/BMI.md
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/examples/bmi_test
    DEPENDS bmi_introspect
    COMMENT "Generating doc/BMI.md from the UEB BMI interface"
    VERBATIM)

# -----------------------------------------------------------------------------
if(UEB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
