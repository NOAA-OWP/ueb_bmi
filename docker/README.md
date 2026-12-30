# UEB in ngen with Docker

NOAA-OWP ngen with UEB, SLOTH, PET, NoahOWP, CFE and SAC-SMA as BMI modules (in `/bmi_modules`). Supports
CSV and NetCDF forcing, and GeoPackage hydrofabrics.

## Build

From the repository root (UEB is built from the working tree):

```bash
docker build -f docker/Dockerfile -t ueb-ngen \
  --build-arg UEB_COMMIT=$(git describe --always --dirty --abbrev=40 --exclude='*') .
```

The ngen, SLOTH, PET, NoahOWP, CFE and SAC-SMA commits are pinned at the top of the Dockerfile; override one with,
for example, `--build-arg CFE_COMMIT=<sha>`. `UEB_COMMIT` only labels the image
(`docker inspect ueb-ngen`).

For a second image that adds [ngen-cal](https://github.com/NOAA-OWP/ngen-cal), add
`--target ngen-cal` and use another tag, such as `-t ueb-ngen-cal`. It runs
`python -m ngen.cal` instead of `ngen`, so its argument is an ngen-cal config file.

The ngen-cal image contains everything in the ngen image, so if you calibrate, it's the only one you
need to build. To run ngen from it, add `--entrypoint ngen` before the image name in the commands below:
`docker run --rm -v ~/ueb_run:/work --entrypoint ngen ueb-ngen-cal ...`.

## Run

ngen writes to the working directory, so run from a copy of the example:

```bash
cp -r examples/bmi_test ~/ueb_run
docker run --rm -v ~/ueb_run:/work ueb-ngen \
  data/catchment_data.geojson cat-27 data/nexus_data.geojson nex-26 realization_sloth_ueb.json
```

That runs UEB alone. For UEB coupled with PET and CFE, use
`realization_sloth_ueb_pet_cfe.json`, where CFE takes `SWIT` as its precipitation.

NoahOWP is `/bmi_modules/libnoahowpbmi.so`, a `bmi_fortran` module. Its parameter tables are in the
image: set `parameter_dir = '/noah-owp-parameters/'` in its namelists.

SAC-SMA is `/bmi_modules/libsacbmi.so`, also a `bmi_fortran` module. Use an hourly `model_timestep`.

With a GeoPackage, for all catchments:

```bash
docker run --rm -v ~/ueb_run:/work ueb-ngen \
  hydrofabric.gpkg all hydrofabric.gpkg all realization.json
```

For NetCDF forcing, set in the realization:

```json
"forcing": { "path": "./forcing.nc", "provider": "NetCDF" }
```

## Output

`cat-*.csv` has every UEB output (UEB alone) or the realization's `output_variables` (coupled),
including `SWE` (m), `SWISM` (snowmelt outflow, m/hr) and
`SWIT` (total outflow including rain, m/hr).

## Dates (temporary workaround)

UEB needs the run's start time, end time and time step over BMI, and NOAA-OWP ngen doesn't pass
them yet. Until it does, SLOTH supplies them as constants in the realization:
`ngen_realization_start_time`, `ngen_realization_end_time` (epoch seconds, UTC) and
`ngen_realization_dt` (seconds).

- **For now:** when changing the realization's `time` block, update these to match. On Linux,
  `date -u -d "2015-12-01" +%s` gives the epoch seconds.
- **Once ngen passes them:** delete the three entries from SLOTH's `model_params`.
