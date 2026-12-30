# ngen (NOAA-OWP) with UEB, loaded as an external BMI module.
#
# ngen and each BMI module are built in separate stages from the same
# toolchain; the final image holds only the binaries and their runtime
# libraries. Stage names:
#   download-*  fetch pinned sources
#   build-*     compile; ngen and Boost go to /local, modules to /bmi_modules
#   ngen        the default image: ngen and the BMI modules
#   ngen-cal    the ngen image plus ngen-cal (--target ngen-cal)
#
# See docker/README.md to build and run.

# Pinned sources: the head of each NOAA-OWP master branch (main for NoahOWP) on
# 2026-12-29.
# bmi-cxx (bmi.hxx) comes with ngen. UEB is built from the working tree, and
# UEB_COMMIT only records its version in the image.
ARG NGEN_COMMIT=a1bf585deb2fc20a04aa8e8964ee279849966f64
ARG SLOTH_COMMIT=fec7d731323862b5075dcf0707a72f296dabb423
ARG PET_COMMIT=6c410f2a8bc843043ad25e13239928031b8c5e64
ARG CFE_COMMIT=f9182dfb3d81c407c66c5b782114173893c30cf2
ARG NOAH_OWP_COMMIT=0242a96c2a90b2c1501ff56a1e457a932a49c8ac
ARG SAC_SMA_COMMIT=f3d7d4a9f9d38639252ba6d5a5b7efab773065f7
ARG UEB_COMMIT=unknown
# TEMPORARY: the add-ueb branch of a fork, which adds UEB's config class to
# NOAA-OWP master (66cec52). Go back to NOAA-OWP once it is merged there.
ARG NGEN_CAL_REPO=https://github.com/seyounger/ngen-cal
ARG NGEN_CAL_COMMIT=ca0136341a79ffd55d52b1144df70721d7d4d96b

ARG BUILD_PREFIX="/local"
ARG BMI_MODULES="/bmi_modules"
ARG N_PARALLEL=8

FROM quay.io/rockylinux/rockylinux:9 AS base
RUN dnf install -y 'dnf-command(config-manager)' \
&& dnf config-manager --set-enabled crb \
&& dnf install -y epel-release \
&& dnf clean all

FROM base AS build-deps
RUN dnf install -y \
    git make cmake gcc gcc-c++ gcc-gfortran \
    netcdf-devel netcdf-cxx4-devel netcdf-fortran-devel sqlite-devel udunits2-devel expat-devel \
&& dnf clean all

# ---- sources ----------------------------------------------------------------
FROM build-deps AS download-boost
ARG BOOST_SHA256=2575e74ffc3ef1cd0babac2c1ee8bdb5782a0ee672b1912da40e5b4b591ca01f
RUN curl -fL -o /boost.tar.gz \
    https://archives.boost.io/release/1.86.0/source/boost_1_86_0.tar.gz \
&& echo "${BOOST_SHA256}  /boost.tar.gz" | sha256sum -c - \
&& mkdir /src \
&& tar xf /boost.tar.gz --directory /src --strip-components=1

FROM build-deps AS download-ngen
ARG NGEN_COMMIT
RUN git clone https://github.com/NOAA-OWP/ngen /src \
&& cd /src \
&& git checkout "${NGEN_COMMIT}" \
&& git submodule update --init -- extern/bmi-cxx

FROM build-deps AS download-sloth
ARG SLOTH_COMMIT
RUN git clone https://github.com/NOAA-OWP/SLoTH /src \
&& cd /src \
&& git checkout "${SLOTH_COMMIT}" \
&& git submodule update --init -- extern/bmi-cxx

FROM build-deps AS download-pet
ARG PET_COMMIT
RUN git clone https://github.com/NOAA-OWP/evapotranspiration /src \
&& cd /src \
&& git checkout "${PET_COMMIT}"

FROM build-deps AS download-cfe
ARG CFE_COMMIT
RUN git clone https://github.com/NOAA-OWP/cfe /src \
&& cd /src \
&& git checkout "${CFE_COMMIT}"

FROM build-deps AS download-noah-owp
ARG NOAH_OWP_COMMIT
RUN git clone https://github.com/NOAA-OWP/noah-owp-modular /src \
&& cd /src \
&& git checkout "${NOAH_OWP_COMMIT}"

FROM build-deps AS download-sac-sma
ARG SAC_SMA_COMMIT
RUN git clone https://github.com/NOAA-OWP/sac-sma /src \
&& cd /src \
&& git checkout "${SAC_SMA_COMMIT}"

FROM build-deps AS download-ngen-cal
ARG NGEN_CAL_REPO
ARG NGEN_CAL_COMMIT
RUN git clone "${NGEN_CAL_REPO}" /src \
&& cd /src \
&& git checkout "${NGEN_CAL_COMMIT}"

# Only the packages. To build from a local checkout instead (a clean one: old
# build/ folders would end up in the packages):
#   --build-context ngen-cal-src=/path/to/ngen-cal
FROM scratch AS ngen-cal-src
COPY --from=download-ngen-cal /src/python /python

# ---- builds -----------------------------------------------------------------
# Rocky 9 packages Boost 1.75; ngen needs 1.86 (headers) and UEB 1.79
# (the compiled serialization library).
FROM build-deps AS build-boost
ARG BUILD_PREFIX
ARG N_PARALLEL
COPY --from=download-boost /src /src
RUN cd /src \
&& ./bootstrap.sh --prefix="${BUILD_PREFIX}" --with-libraries=serialization \
&& ./b2 -j "${N_PARALLEL}" variant=release link=shared install

FROM build-deps AS build-ngen
ARG BUILD_PREFIX
ARG N_PARALLEL
COPY --from=build-boost "${BUILD_PREFIX}/" "${BUILD_PREFIX}/"
COPY --from=download-ngen /src /src
RUN cd /src \
&& BOOST_ROOT="${BUILD_PREFIX}" cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DNGEN_UPDATE_GIT_SUBMODULES=OFF \
    -DNGEN_WITH_UDUNITS=ON \
    -DNGEN_WITH_NETCDF=ON \
    -DNGEN_WITH_SQLITE=ON \
    -DNGEN_WITH_MPI=OFF \
    -DNGEN_WITH_PYTHON=OFF \
    -DNGEN_WITH_BMI_C=ON \
    -DNGEN_WITH_BMI_FORTRAN=ON \
    -DNGEN_WITH_EXTERN_SLOTH=OFF \
    -DNGEN_WITH_EXTERN_TOPMODEL=OFF \
    -DNGEN_WITH_EXTERN_CFE=OFF \
    -DNGEN_WITH_EXTERN_PET=OFF \
    -DNGEN_WITH_EXTERN_NOAH_OWP_MODULAR=OFF \
    -DNGEN_WITH_TESTS=OFF \
&& cmake --build build --target ngen -j "${N_PARALLEL}" \
&& install -D build/ngen "${BUILD_PREFIX}/bin/ngen"

# TEMPORARY: the realizations use SLOTH to give UEB the run's start time, end
# time and time step, because NOAA-OWP ngen doesn't pass them over BMI yet. Drop
# that use once it does (see "Dates" in docker/README.md). SLOTH also supplies
# constants that CFE needs, which is not temporary.
FROM build-deps AS build-sloth
ARG BMI_MODULES
ARG N_PARALLEL
COPY --from=download-sloth /src /src
RUN cd /src \
&& cmake -B build -S . -DPACKAGE_TESTS=OFF \
&& cmake --build build --target slothmodel -j "${N_PARALLEL}" \
&& install -D build/libslothmodel.so "${BMI_MODULES}/libslothmodel.so"

FROM build-deps AS build-pet
ARG BMI_MODULES
ARG N_PARALLEL
COPY --from=download-pet /src /src
RUN cd /src \
&& cmake -B build -S . -DCMAKE_BUILD_TYPE=Release \
&& cmake --build build --target petbmi -j "${N_PARALLEL}" \
&& install -D build/libpetbmi.so "${BMI_MODULES}/libpetbmi.so"

FROM build-deps AS build-cfe
ARG BMI_MODULES
ARG N_PARALLEL
COPY --from=download-cfe /src /src
RUN cd /src \
&& cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -DNGEN=ON \
&& cmake --build build --target cfebmi -j "${N_PARALLEL}" \
&& install -D build/libcfebmi.so "${BMI_MODULES}/libcfebmi.so"

# ngen's copy of the Fortran BMI bridge (libiso_c_bmi) goes with the module.
FROM build-deps AS build-noah-owp
ARG BMI_MODULES
ARG N_PARALLEL
COPY --from=download-ngen /src/extern/iso_c_fortran_bmi /iso_c_fortran_bmi
COPY --from=download-noah-owp /src /src
RUN cd /src \
&& cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DISO_C_FORTRAN_BMI_PATH=/iso_c_fortran_bmi \
    -DNOAHOWP_BUILD_EXECUTABLE=OFF \
    -DNOAHOWP_INSTALL=OFF \
    -DBUILD_TESTING=OFF \
&& cmake --build build --target noahowpbmi -j "${N_PARALLEL}" \
&& mkdir -p "${BMI_MODULES}" \
&& cp -P build/libnoahowpbmi.so* build/iso_c_bmi/libiso_c_bmi.so* "${BMI_MODULES}/"

# Uses the same libiso_c_bmi, which is installed with NoahOWP.
FROM build-deps AS build-sac-sma
ARG BMI_MODULES
ARG N_PARALLEL
COPY --from=download-ngen /src/extern/iso_c_fortran_bmi /iso_c_fortran_bmi
COPY --from=download-sac-sma /src /src
RUN cd /src \
&& cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DISO_C_FORTRAN_BMI_PATH=/iso_c_fortran_bmi \
&& cmake --build build --target sacbmi -j "${N_PARALLEL}" \
&& mkdir -p "${BMI_MODULES}" \
&& cp -P build/libsacbmi.so* "${BMI_MODULES}/"

# ngen casts UEB's model to its own bmi::Bmi, so UEB must be compiled against
# ngen's copy of bmi.hxx.
FROM build-deps AS build-ueb
ARG BUILD_PREFIX
ARG BMI_MODULES
ARG N_PARALLEL
COPY --from=build-boost "${BUILD_PREFIX}/" "${BUILD_PREFIX}/"
COPY --from=download-ngen /src/extern/bmi-cxx /bmi-cxx
COPY CMakeLists.txt /src/
COPY src /src/src
COPY tools /src/tools
RUN cd /src \
&& cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="${BUILD_PREFIX}" \
    -DBMICXX_INCLUDE_DIRS=/bmi-cxx \
    -DUEB_SUPPRESS_OUTPUTS=ON \
    -DUEB_BUILD_TESTS=OFF \
&& cmake --build build --target bmiuebcxx -j "${N_PARALLEL}" \
&& install -D build/src/libbmiuebcxx.so "${BMI_MODULES}/libbmiuebcxx.so"

# uv, not pip: the ngen-cal packages require each other from GitHub's master
# branch, and only uv follows their settings for using the same checkout instead.
FROM build-deps AS build-ngen-cal
RUN dnf install -y python3 python3-pip && dnf clean all \
&& python3 -m venv /uv \
&& /uv/bin/pip install --no-cache-dir uv
COPY --from=ngen-cal-src /python/ngen_init_config/ /src/ngen_init_config/
COPY --from=ngen-cal-src /python/ngen_conf/ /src/ngen_conf/
COPY --from=ngen-cal-src /python/ngen_cal/ /src/ngen_cal/
RUN python3 -m venv --without-pip /ngen-cal \
&& cd /src/ngen_cal \
&& /uv/bin/uv pip install --no-cache --python /ngen-cal/bin/python ".[netcdf]"

# ---- runtime ----------------------------------------------------------------
FROM base AS ngen
ARG BUILD_PREFIX
ARG BMI_MODULES
RUN dnf install -y netcdf netcdf-cxx4 netcdf-fortran libgfortran sqlite-libs udunits2 && dnf clean all
COPY --from=build-boost "${BUILD_PREFIX}"/lib/libboost_serialization.so* "${BUILD_PREFIX}/lib/"
COPY --from=build-ngen "${BUILD_PREFIX}/bin/ngen" "${BUILD_PREFIX}/bin/"
COPY --from=build-sloth "${BMI_MODULES}/" "${BMI_MODULES}/"
COPY --from=build-pet "${BMI_MODULES}/" "${BMI_MODULES}/"
COPY --from=build-cfe "${BMI_MODULES}/" "${BMI_MODULES}/"
COPY --from=build-noah-owp "${BMI_MODULES}/" "${BMI_MODULES}/"
COPY --from=download-noah-owp /src/parameters/ /noah-owp-parameters/
COPY --from=build-sac-sma "${BMI_MODULES}/" "${BMI_MODULES}/"
COPY --from=build-ueb "${BMI_MODULES}/" "${BMI_MODULES}/"
# Set last: dnf breaks when LD_LIBRARY_PATH is set.
ENV LD_LIBRARY_PATH="${BUILD_PREFIX}/lib:${BMI_MODULES}" PATH="${BUILD_PREFIX}/bin:${PATH}"
ARG UEB_COMMIT
LABEL ueb.commit="${UEB_COMMIT}"
WORKDIR /work
ENTRYPOINT ["ngen"]

FROM ngen AS ngen-cal
RUN LD_LIBRARY_PATH= dnf install -y python3 && dnf clean all
COPY --from=build-ngen-cal /ngen-cal /ngen-cal
ENV PATH="/ngen-cal/bin:${PATH}"
ARG NGEN_CAL_COMMIT
LABEL ngen-cal.commit="${NGEN_CAL_COMMIT}"
ENTRYPOINT ["python", "-m", "ngen.cal"]

# Keep ngen the default: docker builds the last stage unless given --target.
FROM ngen
