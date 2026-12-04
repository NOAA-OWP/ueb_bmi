# Installation instructions

Builds `libbmiuebcxx.so` (`libbmiuebcxx.dylib` on macOS), the BMI library for ngen, and
`run_bmiuebcxx`, a standalone driver.

**Requirements:** a C++17 compiler, CMake ≥ 3.17, Boost ≥ 1.79 (`serialization`),
netCDF-C, and [bmi-cxx](https://github.com/csdms/bmi-cxx) (header only). The
[nwm-ewts](https://github.com/NGWPC/nwm-ewts) package is needed only with `USE_EWTS=ON`
(off by default).

## Build

Standalone (CMake ≥ 3.21 for presets):

```bash
cmake --preset standalone
cmake --build --preset standalone
```

This produces `cmake_build/src/libbmiuebcxx.so` (`.dylib` on macOS) and
`cmake_build/src/run_bmiuebcxx`. If `bmi.hxx` isn't found (see `BMICXX_INCLUDE_DIRS` below), it
is downloaded at a pinned, hash-checked commit. That first configure needs network access. Use
`standalone-debug` for a debug build in `cmake_build_debug/`.

Without presets, pass the options directly:

```bash
cmake -S . -B cmake_build -DBMICXX_INCLUDE_DIRS=/path/to/bmi-cxx
cmake --build cmake_build -j
```

| Option | Default | Effect |
|---|---|---|
| `BMICXX_INCLUDE_DIRS` | searched for | Directory containing `bmi.hxx`. Searched for in `../bmi-cxx` (ngen `extern/` layout), then `CMAKE_PREFIX_PATH` and the system include paths |
| `UEB_FETCH_BMICXX` | `OFF` (`ON` in the presets) | Download `bmi.hxx` if it isn't found locally |
| `USE_EWTS` | `OFF` | `ON` logs through nwm-ewts (point CMake at it with `-DCMAKE_PREFIX_PATH=...`). `OFF` logs to stdout. Off until EWTS is refactored |
| `UEB_SUPPRESS_OUTPUTS` | `OFF` | `Finalize()` writes no output files |
| `NETCDF_C_INCLUDE_DIR`, `NETCDF_C_LIB_DIR` | unset | Explicit netCDF-C location. Otherwise found through its CMake package or pkg-config |
| `UEB_BUILD_TESTS` | `ON` standalone, `OFF` inside ngen | Build the tests under `tests/` |

`cmake --install cmake_build --prefix /path` installs the library, `run_bmiuebcxx`, the
headers (into `include/ueb/`) and `uebcxx.pc`. ngen doesn't need this: it loads the library
from the build tree.

## Test

```bash
ctest --preset standalone        # or, without presets: (cd cmake_build && ctest)
```

| Test | Checks |
|---|---|
| `run_bmiuebcxx_twdef` | `run_bmiuebcxx` runs `examples/TWDEF_onecell` to the end. It does not compare against `Point00.txt.bench_mark` (see below) |
| `serialization_round_trip` | Saving and restoring model state gives the same results as an uninterrupted run |
| `dlopen_entry_points` | The library loads with `dlopen` (`RTLD_NOW`, as ngen loads it) and exports `bmi_model_create` and `bmi_model_destroy` (`dlsym`). The model isn't run |
| `install_and_consume` | `cmake --install` into a scratch prefix, then a program built with `pkg-config --cflags --libs uebcxx` compiles and runs. Needs `pkg-config` |
| `bmi_docs_up_to_date` | `doc/BMI.md` matches what `bmi-docs` would generate now |

On Windows only `run_bmiuebcxx_twdef` and `serialization_round_trip` run: `dlopen_entry_points`
and `install_and_consume` are skipped.

Each test that runs the model works on its own copy of the example in the build tree.

ngen builds with C++20. To check that UEB still compiles that way, add `-DCMAKE_CXX_STANDARD=20`
when configuring (CI builds both C++17 and C++20).

## Run the standalone example

`examples/TWDEF_onecell` is a file-driven single-cell case. The model writes its outputs into
the working directory, so run it from a copy:

```bash
cp -r examples/TWDEF_onecell /tmp/twdef && cd /tmp/twdef
/path/to/ueb_bmi/cmake_build/src/run_bmiuebcxx control.dat
```

`Point00.txt.bench_mark` is the reference output. The current code does not reproduce it
exactly: standalone runs start from a different initial state than the benchmark did, and
the run takes one time step too many (an extra all-zero output row).

Configs whose forcing comes from ngen (input type 3 in `inputcontrol.dat`, e.g.
`examples/bmi_test`) can't be run meaningfully standalone: there is no file-based
substitute for the forcing ngen supplies.

## Build as an external module for ngen

To build UEB separately and copy the library into an ngen build or image, build it against
what ngen itself uses, so the two match at run time:

- **bmi-cxx:** pass ngen's copy, `-DBMICXX_INCLUDE_DIRS=/path/to/ngen/extern/bmi-cxx`. ngen
  casts the library's model to its own `bmi::Bmi`, so a different `bmi.hxx` can crash at run
  time rather than fail to build. The pinned download in the presets matches ngen's
  `extern/bmi-cxx` only as of when it was pinned.
- **Boost, netCDF and the compiler:** build in the same image or toolchain as ngen, so the
  library links the same Boost and netCDF (from the system library path) and the same C++
  standard library that ngen loads. The installed library has no RPATH, so dependencies in a
  non-system prefix would not be found once it's copied.

```bash
cmake -S . -B cmake_build -DCMAKE_BUILD_TYPE=Release \
      -DBMICXX_INCLUDE_DIRS=/path/to/ngen/extern/bmi-cxx
cmake --build cmake_build -j
(cd cmake_build && ctest --output-on-failure)
cmake --install cmake_build --prefix /path/to/staging
```

Then copy `/path/to/staging/lib/libbmiuebcxx.so` (`lib64/` on some distributions, `.dylib` on
macOS) into the ngen build or image. It's a single file with no versioned symlinks, so a plain
copy works. `dlopen_entry_points` has already checked that this library exports what ngen looks
up. Inside an ngen build, ngen's own `ExternLibLoad.bmiuebcxx` test loads it the same way and
looks up `bmi_model_create` under ngen's hidden-by-default visibility.

## Use with ngen

Set `library_file` in the realization to `cmake_build/src/libbmiuebcxx.so` (`.dylib` on macOS),
and `init_config` to the UEB control file. See
`examples/bmi_test/example_bmi_multi_realization_config_w_ueb.json`; its library paths are
hard-coded to a developer's machine and need editing first.

## BMI reference

`doc/BMI.md` is generated from the code. Regenerate it after changing variables in `src/bmi/`:

```bash
cmake --build cmake_build --target bmi-docs
```
