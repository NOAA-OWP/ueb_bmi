# UEB BMI

A C++ [Basic Model Interface (BMI)](https://bmi.csdms.io) implementation of the Utah Energy
Balance (UEB) snow model, for use as a module in the NextGen Water Resources Modeling Framework
([ngen](https://github.com/NOAA-OWP/ngen)) or run standalone.

## What UEB models

UEB is a snow model. It tracks the energy and mass balance of the snowpack, on the ground and in
a forest canopy:

- snow accumulation, including the rain/snow split of precipitation;
- the snowpack energy balance (radiation, sensible and latent heat, ground heat), giving melt,
  refreezing and sublimation;
- canopy interception, canopy snow and sublimation, and wind reduction under the canopy;
- optionally, melt of a glacier substrate beneath the snow.

It does not model infiltration, soil moisture, runoff, groundwater or routing. Its main output,
`SWIT` (surface water input: rain plus melt reaching the ground, `m hr-1`), is meant to feed a
rainfall-runoff model such as CFE in place of raw precipitation.

The model physics in `src/ueb/` comes from David Tarboton's C++ UEB,
[dtarb/UEB](https://github.com/dtarb/UEB) (copied at commit `7761c4f`; MIT License). Its core is
gridded. Through BMI, and in ngen, UEB runs lumped: one cell per catchment, using a one-cell
watershed file.

## What gets built

| Target | Purpose |
|---|---|
| `libbmiuebcxx.so` (`.dylib` on macOS) | The BMI library ngen loads. Entry points `bmi_model_create` / `bmi_model_destroy`, the factory functions ngen's `bmi_c++` loader looks up by default |
| `run_bmiuebcxx` | A standalone driver: `run_bmiuebcxx <control file>` |

Requirements: a C++17 compiler, CMake, Boost, netCDF-C and
[bmi-cxx](https://github.com/csdms/bmi-cxx); see [INSTALL.md](INSTALL.md) for versions.
Quick start:

```bash
cmake --preset standalone
cmake --build --preset standalone
```

See [INSTALL.md](INSTALL.md) for build options, building without presets or for ngen, and
running the examples.

## Configuration

A run is described by a **control file**. It names the other input files and sets the run period
and time step:

| File | Contents |
|---|---|
| Parameter file (`param.dat`) | Model parameters |
| Site file (`siteinitial.dat`) | Site variables (location, canopy, slope, …) and initial state |
| Input control (`inputcontrol.dat`) | Where each forcing comes from: computed, a text or netCDF time series, a constant, or ngen through BMI `SetValue` |
| Output control (`outputcontrol.dat`) | Point and netCDF outputs written at the end of the run |
| Watershed netCDF | The grid and active cells |

The `.dat` files are read **by position**: each entry is a label line followed by its value
line(s), so entries must stay in the documented order. [doc/BMI.md](doc/BMI.md) gives the
layout of every file, line by line, with the input type codes and each variable's meaning.

## Use with ngen

To run UEB in ngen without building ngen yourself, use the Docker image: see
[docker/README.md](docker/README.md).

Add UEB as a `bmi_c++` module in the realization: `library_file` points at `libbmiuebcxx.so` (`.dylib` on macOS) and
`init_config` at the control file. Forcings with input type 3 come from ngen; map UEB's BMI input
names to ngen's in `variables_names_map`. `examples/bmi_test` shows UEB coupled with SLOTH, PET
and CFE in a multi-module formulation. A module block:

```json
{
  "name": "bmi_c++",
  "params": {
    "model_type_name": "ueb",
    "library_file": "./extern/ueb_bmi/cmake_build/src/libbmiuebcxx.so",
    "registration_function": "bmi_model_create",
    "init_config": "./data/ueb/control.dat",
    "main_output_variable": "SWIT",
    "allow_exceed_end_time": true,
    "uses_forcing_file": false,
    "variables_names_map": {
      "Prec": "atmosphere_water__liquid_equivalent_precipitation_rate",
      "Ta": "land_surface_air__temperature",
      "qair": "atmosphere_air_water~vapor__relative_saturation",
      "uebu2d": "land_surface_wind__x_component_of_velocity",
      "uebv2d": "land_surface_wind__y_component_of_velocity",
      "Qsi": "land_surface_radiation~incoming~shortwave__energy_flux",
      "Qli": "land_surface_radiation~incoming~longwave__energy_flux",
      "AP": "land_surface_air__pressure"
    }
  }
}
```

`bmi_model_create` is ngen's default for `bmi_c++` modules, but ngen's documentation differs on
whether `registration_function` can be left out, so the block names it. `allow_exceed_end_time` is
needed because UEB's `GetEndTime` returns the start of its last step, not its end, so without it
ngen stops with an error when the last step is due. UEB's outputs, with their units, are listed in
[doc/BMI.md](doc/BMI.md); ngen's output files don't record units.

Under ngen, UEB also needs:

- **The run's timing from ngen.** UEB takes the start time, end time and time step through its
  `ngen_realization_start_time`, `ngen_realization_end_time` and `ngen_realization_dt` inputs, which
  replace the control file's timing once all three arrive. NGWPC's ngen passes them; NOAA-OWP
  ngen doesn't yet, and stops with "cannot find available data provider".
- **Input type 3 for `Prec`, `Ta`, `Qsi`, `Qli` and `AP`** in `inputcontrol.dat`. UEB lists them
  as inputs whatever their type and ngen sets each of them before every step. With a file type
  (0 or 1), ngen's values are written into the file's series a step behind the model, so each step
  still uses the file's value. Give `RH` and `v` type 3 too, so UEB uses ngen's humidity and wind.
- **Specific humidity in `qair`** (kg/kg), from which UEB derives relative humidity. ngen
  supplies specific humidity under the standard name
  `atmosphere_air_water~vapor__relative_saturation`; map that name to `qair`.
- **`Zw` in `param.dat`**, the height of the wind measurement (10 m for AORC forcing). Without
  it the value is undefined.
- **A UTC offset of 0** in the control file: ngen's times are UTC, and UEB uses the offset for
  solar geometry.

**`model_params`.** Parameters (`param.dat`) and site variables (`siteinitial.dat`) aren't BMI
inputs, but UEB accepts their names in `SetValue`, so a `model_params` entry, such as `"Zw": 10.0`,
or one read from the hydrofabric, overrides the value from the file. This doesn't work for the initial
conditions `USic`, `WSis`, `Tic` and `WCic`: UEB has already used them by the time ngen sets
`model_params`, and the value is ignored without an error. Misspelled names are also ignored
without an error. The files must still be complete, since UEB reads them before ngen sets
`model_params`. See "Parameters and site variables through BMI" in [doc/BMI.md](doc/BMI.md).

**ngen protocols.** UEB supports neither of ngen's optional protocols. Its own `serialization_*`
variables save and restore state, but not under the reserved `ngen::serialization_*` names, so
ngen doesn't detect them. It doesn't expose the `ngen::mass_*` variables either. Its `errMB`
output reports its own mass-balance error.

## BMI reference

[doc/BMI.md](doc/BMI.md) lists every BMI input and output variable, with type, units, grid and
description, and the layout of every input file: the control file line by line, the parameter,
site-variable and forcing files with their type codes, the output control file and the watershed
file. It is generated from the code:

```bash
cmake --build cmake_build --target bmi-docs
```

Model state can be saved and restored through the `serialization_*` BMI variables (Boost
serialization).

## Examples

| Folder | Kind |
|---|---|
| `examples/TWDEF_onecell` | File-driven single-cell run for the standalone driver, with a reference output (`Point00.txt.bench_mark`) |
| `examples/bmi_test` | ngen realization: SLOTH, UEB, PET and CFE on one catchment |

The model writes its outputs into the working directory, so run the examples from a copy.

`examples/bmi_test` has three realizations. `realization_sloth_ueb.json` and
`realization_sloth_ueb_pet_cfe.json` run as they are in the [Docker image](docker/README.md).
`example_bmi_multi_realization_config_w_ueb.json` needs its library paths edited first, and its CFE
precipitation mapping is misspelled, so CFE reads the forcing precipitation rather than UEB's `SWIT`.
The example's forcing produces little snow (at most about 10 mm of SWE).

## Repository layout

| Path | Contents |
|---|---|
| `src/ueb/` | Model physics and file readers (from dtarb/UEB) |
| `src/bmi/` | BMI implementation, configuration classes, variable tables, standalone driver |
| `src/utilities/` | Logging (EWTS or stdout) |
| `tools/bmi_docs/` | Generator for `doc/BMI.md` |
| `doc/` | Generated BMI reference (`BMI.md`) |
| `tests/` | CTest tests (see [INSTALL.md](INSTALL.md#test)) |
| `examples/` | Example configurations |
| `docker/` | Dockerfile for running UEB in NOAA-OWP ngen, with an optional ngen-cal image |

## References

- Tarboton, D. G., and C. H. Luce (1996). *Utah Energy Balance Snow Accumulation and Melt Model
  (UEB): Computer model technical description and users guide.* Utah Water Research Laboratory
  and USDA Forest Service Intermountain Research Station.
- Mahat, V., and D. G. Tarboton (2012). Canopy radiation transmission for an energy balance
  snowmelt model. *Water Resources Research*, 48, W01534.

## Open source licensing info

1. [TERMS](TERMS.md)
2. [LICENSE](LICENSE)
3. The code in `src/ueb/` is from [dtarb/UEB](https://github.com/dtarb/UEB), under the MIT
   License.
