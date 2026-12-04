#include "Parameters.hxx"
#include "uebpgdecls.h"
#include <array>
#include <cstdio>
#include <ios>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

ueb::Parameters::Parameters() {
}

ueb::Parameters::Parameters(std::string const& parfile) {
    _parfile = parfile;

    float* parArray = (float*)NULL;

    readParams(parfile.c_str(), parArray, npar);

    std::copy_n(parArray, npar, _parArray.begin());
    delete[] parArray;
}

// copy constructor
ueb::Parameters::Parameters(Parameters const& p) {
    _parfile  = p.getParFile();
    _parArray = p.getParArray();
}

ueb::Parameters::~Parameters() {
}

std::string ueb::Parameters::getParFile() const {
    return _parfile;
}

void ueb::Parameters::setParFile(std::string const& parfile) {
    _parfile = parfile;
}

std::array<float, NPARS> ueb::Parameters::getParArray() const {
    return _parArray;
}

void ueb::Parameters::setParArray(std::array<float, NPARS> const& parms) {
    _parArray = parms;
}

const float* ueb::Parameters::getParArrayPtr() const {
    return _parArray.data();
}

std::array<float, NPARS> ueb::Parameters::getParams() const {
    std::array<float, NPARS> Param;
    for (int i = 0; i < 11; i++) Param[i] = _parArray[i + 2];
    for (int i = 12; i < 18; i++) Param[i] = _parArray[i + 1];
    Param[18] = -9999;
    Param[19] = -9999;
    Param[20] = _parArray[19];
    for (int i = 22; i < NPARS - 1; i++) Param[i] = _parArray[i - 2];

    //set the Zw, nominal height of windspeed
    Param[32] = _parArray[32];

    return Param;
}

int ueb::Parameters::getIrad() const {
    return (int)_parArray[0];
}

/*
 * Model Parameters
 *
irad:  Radiation control flag (0=from ta, 1= input qsi, 2= input qsi,qli 3= input qnet)
ireadalb:  Albedo reading control flag (0=albedo is computed internally, 1 albedo is read)
tr: Temperature above which all is rain (3 C)
ts: Temperature below which all is snow (-1 C)
ems: Emissivity of snow (nominally 0.99)
cg:  Ground heat capacity (nominally 2.09 KJ/kg/C)
z: Nominal meas. heights for air temp. and humidity (2m)
zo:  Surface aerodynamic roughness (m)
rho: Snow Density (Nominally 450 kg/m^3)
rhog:  Soil Density (nominally 1700 kg/m^3)
lc: Liquid holding capacity of snow (0.05)
ks:  Snow Saturated hydraulic conductivity (20 m/hr)
de:  Thermally active depth of soil (0.1 m)
avo:  Visual new snow albedo (0.95)
anir0: NIR new snow albedo (0.65)
lans: The thermal conductivity of fresh (dry) snow (W/m-K)
lang: the thermal conductivity of soil (W/m-K)
wlf:  Low frequency fluctuation in deep snow/soil layer
rd1: Amplitude correction coefficient of heat conduction (1)
dnews:  The threshold depth of for new snow (0.001 m)
emc:   Emissivity of canopy
alpha: Scattering coefficient for solar radiation
alphal:   Scattering coefficient for long wave radiation
g: leaf orientation with respect to zenith angle
uc:  Unloading rate coefficient (Per hour) (Hedstrom and Pomeroy, 1998)
as:  Fraction of extraterrestrial radiation on cloudy day, Shuttleworth (1993)
Bs:     (as+bs):Fraction of extraterrestrial radiation on clear day, Shuttleworth
lambda: Ratio of direct atm radiation to diffuse, worked out from Dingman
rimax:  Maximum value of Richardson number for stability correction
wcoeff: Wind decay coefficient for the forest
a: A in Bristow-Campbell formula for atmospheric transmittance
c: C in Bristow-Campbell formula for atmospheric transmittance
Zw: Nominal meas. heights for windspeed, default to 2 m
*
*/
const std::array<std::string, NPARS> ueb::Parameters::parameter_names{
    std::string(
        "irad"
    ), //  Radiation control flag (0=from ta, 1= input qsi, 2= input qsi,qli 3= input qnet)
    "ireadalb", //  Albedo reading control flag (0=albedo is computed internally, 1 albedo is read)
    "tr", // Temperature above which all is rain (3 C)
    "ts", // Temperature below which all is snow (-1 C)
    "ems", // Emissivity of snow (nominally 0.99)
    "cg", //  Ground heat capacity (nominally 2.09 KJ/kg/C)
    "z", // Nominal meas. heights for air temp. and humidity (2m)
    "zo", //  Surface aerodynamic roughness (m)
    "rho", // Snow Density (Nominally 450 kg/m^3)
    "rhog", //  Soil Density (nominally 1700 kg/m^3)
    "lc", // Liquid holding capacity of snow (0.05)
    "ks", //  Snow Saturated hydraulic conductivity (20 m/hr)
    "de", //  Thermally active depth of soil (0.1 m)
    "avo", //  Visual new snow albedo (0.95)
    "anir0", // NIR new snow albedo (0.65)
    "lans", // The thermal conductivity of fresh (dry) snow (W/m-K)
    "lang", // the thermal conductivity of soil (W/m-K)
    "wlf", //  Low frequency fluctuation in deep snow/soil layer
    "rd1", // Amplitude correction coefficient of heat conduction (1)
    "dnews", //  The threshold depth of for new snow (0.001 m)
    "emc", //   Emissivity of canopy
    "alpha", // Scattering coefficient for solar radiation
    "alphal", //   Scattering coefficient for long wave radiation
    "g", // leaf orientation with respect to zenith angle
    "uc", //  Unloading rate coefficient (Per hour) (Hedstrom and Pomeroy, 1998)
    "as", //  Fraction of extraterrestrial radiation on cloudy day, Shuttleworth (1993)
    "Bs", //     (as+bs):Fraction of extraterrestrial radiation on clear day, Shuttleworth
    "lambda", // Ratio of direct atm radiation to diffuse, worked out from Dingman
    "rimax", //  Maximum value of Richardson number for stability correction
    "wcoeff", // Wind decay coefficient for the forest
    "a", // A in Bristow-Campbell formula for atmospheric transmittance
    "c", // C in Bristow-Campbell formula for atmospheric transmittance
    "Zw", //Nominal meas. heights for windspeed, defaults to 2 m
};

const std::map<std::string, ueb::VarInfo> ueb::Parameters::parameter_info{
    // name               {units, description}
    {"irad",     {"DLESS", "Radiation control flag (0 = estimated from air temperature, 1 = input Qsi, 2 = input Qsi and Qli, 3 = input Qnet)"}},
    {"ireadalb", {"none", "Albedo reading control flag (0 = albedo computed internally, 1 = albedo read from input)"}},
    {"tr",       {"degC", "Temperature above which all precipitation is rain (nominally 3 C)"}},
    {"ts",       {"degC", "Temperature below which all precipitation is snow (nominally -1 C)"}},
    {"ems",      {"1", "Emissivity of snow (nominally 0.99)"}},
    {"cg",       {"kJ kg-1 degC-1", "Ground heat capacity (nominally 2.09 kJ/kg/C)"}},
    {"z",        {"m", "Nominal measurement height for air temperature and humidity (nominally 2 m)"}},
    {"zo",       {"m", "Surface aerodynamic roughness"}},
    {"rho",      {"kg m-3", "Snow density (nominally 450 kg/m^3)"}},
    {"rhog",     {"kg m-3", "Soil density (nominally 1700 kg/m^3)"}},
    {"lc",       {"1", "Liquid holding capacity of snow (nominally 0.05)"}},
    {"ks",       {"m hr-1", "Snow saturated hydraulic conductivity (nominally 20 m/hr)"}},
    {"de",       {"m", "Thermally active depth of soil (nominally 0.1 m)"}},
    {"avo",      {"1", "Visual (visible band) new snow albedo (nominally 0.95)"}},
    {"anir0",    {"1", "Near-infrared new snow albedo (nominally 0.65)"}},
    {"lans",     {"W m-1 degC-1 hr-1", "Thermal conductivity of fresh (dry) snow"}},
    {"lang",     {"W m-1 degC-1 hr-1", "Thermal conductivity of soil"}},
    {"wlf",      {"rad hr-1", "Low-frequency fluctuation in the deep snow/soil layer"}},
    {"rd1",      {"1", "Amplitude correction coefficient of heat conduction (nominally 1)"}},
    {"dnews",    {"m", "Threshold depth for new snow (nominally 0.001 m)"}},
    {"emc",      {"1", "Emissivity of canopy"}},
    {"alpha",    {"1", "Canopy scattering coefficient for solar radiation"}},
    {"alphal",   {"1", "Canopy scattering coefficient for longwave radiation"}},
    {"g",        {"degree", "Leaf orientation with respect to zenith angle"}},
    {"uc",       {"hr-1", "Canopy snow unloading rate coefficient (Hedstrom and Pomeroy, 1998)"}},
    {"as",       {"1", "Fraction of extraterrestrial radiation reaching the surface on a cloudy day (Shuttleworth, 1993)"}},
    {"Bs",       {"1", "as + Bs is the fraction of extraterrestrial radiation reaching the surface on a clear day (Shuttleworth, 1993)"}},
    {"lambda",   {"1", "Ratio of direct to diffuse atmospheric radiation (from Dingman)"}},
    {"rimax",    {"1", "Maximum Richardson number for the stability correction"}},
    {"wcoeff",   {"1", "Wind decay coefficient for the forest canopy"}},
    {"a",        {"1", "A coefficient in the Bristow-Campbell formula for atmospheric transmittance"}},
    {"c",        {"1", "C coefficient in the Bristow-Campbell formula for atmospheric transmittance"}},
    {"Zw",       {"m", "Nominal measurement height for wind speed (nominally 2 m)"}},
};

std::ostream& operator<<(std::ostream& os, ueb::Parameters p) { // operator<<
    os << "Param file: " << p._parfile << std::endl;

    os << "_parArray: ";
    std::copy(
        p._parArray.begin(),
        p._parArray.end(),
        std::ostream_iterator<float>(std::cout, ", ")
    );
    os << std::endl;

    return (os);
} // operator<<
