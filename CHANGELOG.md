All notable changes to this project will be documented in this file.
We follow the [Semantic Versioning 2.0.0](http://semver.org/) format.


## Unreleased

### Added

- CMake presets `standalone` and `standalone-debug` (`cmake --preset standalone`).
- `INSTALL.md`: how to build and install UEB standalone and for ngen.
- `UEB_FETCH_BMICXX`: downloads `bmi.hxx` at a pinned, SHA256-checked commit when it isn't found locally. On in the presets.
- netCDF-C is also found through the parent project's `NetCDF::C` target, the netCDF CMake package, or pkg-config.
- All public headers are installed. `master` installed only `Logger.hpp`, because each of its nine `PUBLIC_HEADER` settings replaced the one before.
- The installed `run_bmiuebcxx` has an RPATH to its library.
- CTest tests (`UEB_BUILD_TESTS`, on by default only when ueb-bmi is the top-level project): the TWDEF example run, state serialization round trip, the ngen entry points via `dlopen`, and install-then-consume through `uebcxx.pc`. Run with `ctest --preset standalone`.
- GitHub Actions CI: GCC and Clang on Ubuntu 24.04 and Apple Clang on macOS 15 and 26 (the runners ngen uses), at C++17 and C++20, plus ASan/UBSan (and LeakSanitizer on Linux), with warnings as errors.
- A description for every BMI variable, kept with its units in the metadata tables (`src/bmi/VarInfo.hxx`).
- `doc/BMI.md`, a reference for the BMI generated from the model's own getters by `cmake --build <build dir> --target bmi-docs`, and a test that fails when it's out of date.
- `README.md`, replacing the template placeholder.
- `doc/BMI.md` documents the layout of every input file: the control file line by line (from `ueb::ControlFile::file_lines`), the parameter, site and forcing files with their type codes, the time-series text format, the output control file and the watershed file. Forcing and site descriptions say when each forcing is used and give the sign conventions for aspect, latitude and longitude. Based on upstream UEB's *UEB Parallel Input/Output Settings* document, checked against the readers.
- `doc/BMI.md` documents setting parameters and site variables through `SetValue` (as ngen's `model_params` does), including the initial conditions that can't be set that way.
- `README.md`'s "Use with ngen" has a sample realization module block, and covers `model_params` and ngen's protocols.
- `docker/Dockerfile`: an image with NOAA-OWP ngen and UEB, SLOTH, PET, NoahOWP, CFE and SAC-SMA as BMI modules, and a second image (`--target ngen-cal`) that adds ngen-cal. See `docker/README.md`.
- `examples/bmi_test/realization_sloth_ueb.json` (UEB alone) and `realization_sloth_ueb_pet_cfe.json` (UEB, PET and CFE, with `SWIT` as CFE's precipitation), which run in the Docker image as they are.

### Changed

- **Breaking:** CMake 3.17 or newer is required (was 3.0). CMake 4 now works.
- **Breaking:** `USE_EWTS` defaults to `OFF`. Builds that want EWTS logging must pass `-DUSE_EWTS=ON`.
- **Breaking:** headers install to `include/ueb/` instead of `include/`, and `uebcxx.pc` changes to match. It now uses paths relative to its own location.
- `bmi.hxx` is searched for in `../bmi-cxx` (the ngen `extern/` layout), then `CMAKE_PREFIX_PATH` and the system include paths, instead of being required at `../bmi-cxx`.
- `bmiuebcxx` keeps `bmi_model_create` and `bmi_model_destroy` exported when the parent project hides symbols by default, as ngen does.
- `bmiuebcxx` requires C++17 as a minimum (`cxx_std_17`), so a parent project such as ngen can build it with C++20.
- `run_bmiuebcxx` links `bmiuebcxx` instead of compiling the library sources again.
- A control file missing its file names or watershed names stops `Initialize()` with an error naming the missing part. Missing dates or time step only log a warning, as control files for ngen can leave out the dates.
- **Breaking (API):** the metadata tables in the installed headers hold `ueb::VarInfo` instead of a units string, and are renamed `parameter_info`, `site_var_info`, `forcing_var_info` and `output_var_info` (were `*_units`). Unit strings are unchanged.

### Deprecated

- Nothing.

### Removed

- **Breaking:** `build.bash`. Use CMake as described in `INSTALL.md`.
- The unused pointer-only `Write3DNC` overload, which sized its arrays wrongly, from `ncfunctions.cpp` and the installed header `ueb/uebpgdecls.h`.

### Fixed

- `examples/bmi_test`'s `param.dat` sets `Zw` (10 m, for AORC wind). It was missing, so the value was undefined.
- `examples/bmi_test`'s `precip_rate` is in mm/s, the unit ngen reads it as, and matches `APCP_surface` hour by hour. It was in m/s and one hour early.
- `examples/bmi_test`'s CFE config gives initial storage as fractions, which is how CFE reads it, and takes its groundwater and soil values from a CONUS configuration 7 km away (gage 0212467595, `cat-3`).
- The build fails to link on macOS with Homebrew: netCDF is now linked by full path or imported target, never a bare `-lnetcdf`.
- The build no longer requires an ngen checkout to configure.
- `b01`–`b12` are described as monthly mean diurnal temperature ranges, from which the Bristow-Campbell B is computed, in the BMI descriptions and the example `siteinitial.dat` files (they were labeled "Bristow-Campbell B"). `Rkinc` and `Rkinsc` are described as conductances (were "resistance").
- Memory leaks: `outputAggregratedFiles` freed only one of three arrays, and `read2DNC`, `create3DNC_uebOutputs` and `run_bmiuebcxx` never freed theirs.
- Compiler warnings, so CI can build with warnings as errors. `uebinputs.cpp`'s unchecked reads (a GCC warning with `_FORTIFY_SOURCE`) are silenced for that file, not yet fixed.
- Variable labels: the U/V wind components were swapped (`uebu2d` is U, `uebv2d` is V), and the longitude and `Qlnc` (canopy, not surface) descriptions were wrong. The wind speeds `v` and `V` are at height `Zw`, not `z`.
