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

### Changed

- **Breaking:** CMake 3.17 or newer is required (was 3.0). CMake 4 now works.
- **Breaking:** `USE_EWTS` defaults to `OFF`. Builds that want EWTS logging must pass `-DUSE_EWTS=ON`.
- **Breaking:** headers install to `include/ueb/` instead of `include/`, and `uebcxx.pc` changes to match. It now uses paths relative to its own location.
- `bmi.hxx` is searched for in `../bmi-cxx` (the ngen `extern/` layout), then `CMAKE_PREFIX_PATH` and the system include paths, instead of being required at `../bmi-cxx`.
- `bmiuebcxx` keeps `bmi_model_create` and `bmi_model_destroy` exported when the parent project hides symbols by default, as ngen does.
- `bmiuebcxx` requires C++17 as a minimum (`cxx_std_17`), so a parent project such as ngen can build it with C++20.
- `run_bmiuebcxx` links `bmiuebcxx` instead of compiling the library sources again.

### Deprecated

- Nothing.

### Removed

- **Breaking:** `build.bash`. Use CMake as described in `INSTALL.md`.

### Fixed

- The build fails to link on macOS with Homebrew: netCDF is now linked by full path or imported target, never a bare `-lnetcdf`.
- The build no longer requires an ngen checkout to configure.
