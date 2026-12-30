#include "SiteVariables.hxx"
#include <array>
#include <cstdio>
#include <ios>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>

ueb::SiteVariables::SiteVariables() {
    _nydim = 0;
    _nxdim = 0;
    for (int i = 0; i < nsitevars; i++) {
        _strsvArray[i].svArrayValues = (float**)NULL;
    }
}

ueb::SiteVariables::SiteVariables(std::string const& sitefile) {
    _sitefile = sitefile;

    readSiteVars(sitefile.c_str(), _strsvArray.data());

    for (int i = 0; i < nsitevars; i++) {
        if (_strsvArray[i].svType == 1) {
            int retvalue = read2DNC(
                _strsvArray[i].svFile,
                _strsvArray[i].svVarName,
                _strsvArray[i].svArrayValues,
                _nxdim,
                _nydim
            );
        }
    }
}

// copy constructor
ueb::SiteVariables::SiteVariables(SiteVariables const& sv) {
    this->deepCopy(sv);
}

ueb::SiteVariables::~SiteVariables() {
    for (int i = 0; i < nsitevars; i++) {
        if (_strsvArray[i].svArrayValues != NULL) {
            if (_strsvArray[i].svType == 1) {
                delete[] _strsvArray[i].svArrayValues[0];
                delete[] _strsvArray[i].svArrayValues;
            }
        }
    }
}

void ueb::SiteVariables::deepCopy(SiteVariables const& sv) {
    _sitefile = sv.getSiteFile();
    _nydim    = sv._nydim;
    _nxdim    = sv._nxdim;

    for (int i = 0; i < nsitevars; i++) {
        std::strcpy(_strsvArray[i].svName, sv._strsvArray[i].svName);
        _strsvArray[i].svType = sv._strsvArray[i].svType;
        std::strcpy(_strsvArray[i].svFile, sv._strsvArray[i].svFile);
        std::strcpy(_strsvArray[i].svVarName, sv._strsvArray[i].svVarName);
        _strsvArray[i].svdefValue = sv._strsvArray[i].svdefValue;
        if (sv._strsvArray[i].svArrayValues != NULL) {
            if (sv._strsvArray[i].svType == 1) {
                _strsvArray[i].svArrayValues = create2DArray_Contiguous(_nydim, _nxdim);
                std::copy_n(
                    sv._strsvArray[i].svArrayValues[0],
                    _nydim * _nxdim,
                    _strsvArray[i].svArrayValues[0]
                );
            }
        }
    }
}

std::string ueb::SiteVariables::getSiteFile() const {
    return _sitefile;
}

void ueb::SiteVariables::setSiteFile(std::string const& sitefile) {
    _sitefile = sitefile;
}

size_t ueb::SiteVariables::getNYDim() const {
    return _nydim;
}

void ueb::SiteVariables::setNYDim(size_t dim) {
    _nydim = dim;
}

size_t ueb::SiteVariables::getNXDim() const {
    return _nxdim;
}

void ueb::SiteVariables::setNXDim(size_t dim) {
    _nxdim = dim;
}

std::array<sitevar, NSITEVARS> ueb::SiteVariables::getSiteVars() const {
    return _strsvArray;
}

const sitevar* ueb::SiteVariables::getSiteVarsPtr() const {
    return _strsvArray.data();
}

ueb::SiteVariables& ueb::SiteVariables::operator=(SiteVariables sv) {
    swap(*this, sv);
    return *this;
}

/*
 * Site and Initial Condition Input Variables
USic:  Energy content initial condition (kg m-3)
WSis:  Snow water equivalent initial condition (m)
Tic:  Snow surface dimensionless age initial condition
WCic:  Snow water equivalent of canopy conditio(m)
df: Drift factor multiplier
apr: Average atmospheric pressure
Aep: Albedo extinction coefficient
cc: Canopy coverage fraction
hcan: Canopy height
lai: Leaf area index
Sbar: Maximum snow load held per unit branch area
ycage: Forest age flag for wind speed profile parameterization
slope: A 2-D grid that contains the slope at each grid point
aspect: A 2-D grid that contains the aspect at each grid point
latitude: A 2-D grid that contains the latitude at each grid point
subalb: Albedo (fraction 0-1) of the substrate beneath the snow (ground, or glacier)
subtype: Type of beneath snow substrate encoded as (0 = Ground/Non Glacier, 1=Clean Ice/glacier, 2=
Debris covered ice/glacier, 3= Glacier snow accumulation zone) gsurf: The fraction of surface melt
that runs off (e.g. from a glacier) b01: Bristow-Campbell B for January (1) b02: Bristow-Campbell B
for February (2) b03: Bristow-Campbell B for March(3) b04: Bristow-Campbell B for April (4) b05:
Bristow-Campbell B for may (5) b06: Bristow-Campbell B for June (6) b07: Bristow-Campbell B for July
(7) b08:  Bristow-Campbell B for August (8) b09: Bristow-Campbell B for September (9) b10:
Bristow-Campbell B for October (10) b11: Bristow-Campbell B for November (11) b12: Bristow-Campbell
B for December (12) ts_last:  degree celsius longitude: A 2-D grid that contains the latitude at
each grid
*/

const std::array<std::string, NSITEVARS> ueb::SiteVariables::site_var_names{
    "USic", //  Energy content initial condition (kg m-3)
    "WSis", //  Snow water equivalent initial condition (m)
    "Tic", //  Snow surface dimensionless age initial condition
    "WCic", //  Snow water equivalent of canopy conditio(m)
    "df", // Drift factor multiplier
    "apr", // Average atmospheric pressure
    "Aep", // Albedo extinction coefficient
    "cc", // Canopy coverage fraction
    "hcan", // Canopy height
    "lai", // Leaf area index
    "Sbar", // Maximum snow load held per unit branch area
    "ycage", // Forest age flag for wind speed profile parameterization
    "slope", // A 2-D grid that contains the slope at each grid point
    "aspect", // A 2-D grid that contains the aspect at each grid point
    "latitude", // A 2-D grid that contains the latitude at each grid point
    "subalb", // Albedo (fraction 0-1) of the substrate beneath the snow (ground, or glacier)
    "subtype", // Type of beneath snow substrate encoded as (0 = Ground/Non Glacier, 1=Clean
               // Ice/glacier, 2= Debris covered ice/glacier, 3= Glacier snow accumulation zone)
    "gsurf", // The fraction of surface melt that runs off (e.g. from a glacier)
    "b01", // mean diurnal temperature range for January (1)
    "b02", // mean diurnal temperature range for February (2)
    "b03", // mean diurnal temperature range for March (3)
    "b04", // mean diurnal temperature range for April (4)
    "b05", // mean diurnal temperature range for May (5)
    "b06", // mean diurnal temperature range for June (6)
    "b07", // mean diurnal temperature range for July (7)
    "b08", // mean diurnal temperature range for August (8)
    "b09", // mean diurnal temperature range for September (9)
    "b10", // mean diurnal temperature range for October (10)
    "b11", // mean diurnal temperature range for November (11)
    "b12", // mean diurnal temperature range for December (12)
    "ts_last", //  degree celsius
    "longitude", // A 2-D grid that contains the latitude at each grid
};

const std::map<std::string, ueb::VarInfo> ueb::SiteVariables::site_var_info{
    // name               {units, description}
    {"USic",      {"kJ m-3", "Energy content initial condition"}},
    {"WSis",      {"m", "Snow water equivalent initial condition"}},
    {"Tic",       {"1", "Snow surface dimensionless age initial condition"}},
    {"WCic",      {"m", "Canopy snow water equivalent initial condition"}},
    {"df",        {"1", "Drift factor multiplier"}},
    {"apr",       {"Pa", "Average atmospheric pressure"}},
    {"Aep",       {"m", "Albedo extinction coefficient"}},
    {"cc",        {"1", "Canopy coverage fraction"}},
    {"hcan",      {"m", "Canopy height"}},
    {"lai",       {"1", "Leaf area index"}},
    {"Sbar",      {"kg m-2", "Maximum snow load held per unit branch area"}},
    {"ycage",     {"none", "Forest age flag for the wind speed profile parameterization"}},
    {"slope",     {"degree", "Terrain slope"}},
    {"aspect",    {"degree", "Terrain aspect, clockwise from north"}},
    {"latitude",  {"degree", "Latitude (positive north)"}},
    {"subalb",    {"1", "Albedo (fraction 0-1) of the substrate beneath the snow (ground or glacier)"}},
    {"subtype",   {"none", "Substrate type beneath the snow (0 = ground/non-glacier, 1 = clean ice/glacier, 2 = debris-covered ice/glacier, 3 = glacier snow accumulation zone)"}},
    {"gsurf",     {"1", "Fraction of surface melt that runs off (e.g. from a glacier)"}},
    {"b01",       {"degC", "Mean diurnal temperature range for January, from which the Bristow-Campbell B is computed"}},
    {"b02",       {"degC", "Mean diurnal temperature range for February, from which the Bristow-Campbell B is computed"}},
    {"b03",       {"degC", "Mean diurnal temperature range for March, from which the Bristow-Campbell B is computed"}},
    {"b04",       {"degC", "Mean diurnal temperature range for April, from which the Bristow-Campbell B is computed"}},
    {"b05",       {"degC", "Mean diurnal temperature range for May, from which the Bristow-Campbell B is computed"}},
    {"b06",       {"degC", "Mean diurnal temperature range for June, from which the Bristow-Campbell B is computed"}},
    {"b07",       {"degC", "Mean diurnal temperature range for July, from which the Bristow-Campbell B is computed"}},
    {"b08",       {"degC", "Mean diurnal temperature range for August, from which the Bristow-Campbell B is computed"}},
    {"b09",       {"degC", "Mean diurnal temperature range for September, from which the Bristow-Campbell B is computed"}},
    {"b10",       {"degC", "Mean diurnal temperature range for October, from which the Bristow-Campbell B is computed"}},
    {"b11",       {"degC", "Mean diurnal temperature range for November, from which the Bristow-Campbell B is computed"}},
    {"b12",       {"degC", "Mean diurnal temperature range for December, from which the Bristow-Campbell B is computed"}},
    {"ts_last",   {"degC", "Snow surface temperature at the last time step of the previous day (-9999 if unknown)"}},
    {"longitude", {"degree", "Longitude (negative west); with the UTC offset, sets local solar time for the solar geometry"}},
};

std::ostream& operator<<(std::ostream& os, ueb::SiteVariables p) { // operator<<
                                                                   //
    os << "SIte file: " << p._sitefile << std::endl;

    os << "_nydim: " << p._nydim << std::endl;
    os << "_nxdim: " << p._nxdim << std::endl;

    for (int i = 0; i < ueb::SiteVariables::nsitevars; i++) {
        os << "svName: " << p._strsvArray[i].svName << std::endl;
        os << "svFile: " << p._strsvArray[i].svFile << std::endl;
        os << "svType: " << p._strsvArray[i].svType << std::endl;
        os << "svVarName: " << p._strsvArray[i].svVarName << std::endl;
        os << "svdefValue: " << p._strsvArray[i].svdefValue << std::endl;

        os << "svArrayValues[" << i << "] : ";

        if (p._strsvArray[i].svType == 1) {
            for (int j = 0; j < p._nydim; ++j) {
                std::copy_n(
                    p._strsvArray[i].svArrayValues[j],
                    p._nxdim,
                    std::ostream_iterator<float>(std::cout, ", ")
                );
                os << std::endl;
            }
        }
    }
    return (os);
} // operator<<
  //

void swap(ueb::SiteVariables& obj1, ueb::SiteVariables& obj2) {
    std::swap(obj1._sitefile, obj2._sitefile);
    std::swap(obj1._nydim, obj2._nydim);
    std::swap(obj1._nxdim, obj2._nxdim);
    std::swap(obj1._strsvArray, obj2._strsvArray);
}
