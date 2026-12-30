// bmi_introspect: generate a Markdown reference for the UEB BMI interface.
//
// The model is initialized with an example control file and then queried
// through its own BMI getters, so the output reflects exactly what a framework
// sees. Parameter, site-variable, forcing and control-file tables
// come from the static tables in src/bmi/; the file-format notes are written here.
//
// Usage: bmi_introspect <control_file> <output.md>
// Run it from the directory the control file's relative paths are based on
// (examples/bmi_test). The CMake target `bmi-docs` does this.
//
// It does not call Update() or Finalize(), so it writes no model output.

#include <vector>  // bmi.hxx needs <vector> before it is included

#include "bmi_ueb.hxx"
#include "ControlFile.hxx"
#include "ForcingVariables.hxx"
#include "OutControl.hxx"
#include "Parameters.hxx"
#include "SiteVariables.hxx"

#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

namespace {

// Variables handled by GetValue/SetValue but not listed by Get*VarNames.
// Names must match the constants at the top of src/bmi/bmi_ueb.cxx.
struct ControlVar { const char* name; const char* use; };
const ControlVar kControlVars[] = {
    {"serialization_create", "SetValue (any value): serialize the current model state into an internal buffer"},
    {"serialization_size",   "GetValue: size in bytes of the serialized state buffer"},
    {"serialization_state",  "GetValue: copy out the serialized state; SetValue: restore model state from a buffer"},
    {"serialization_free",   "SetValue (any value): release the internal serialized state buffer"},
    {"reset_time",           "SetValue (any value): reset the model clock to the configured start time"},
};

// Escape text for a Markdown table cell. An empty value is shown as "(empty)"
// so it isn't mistaken for a real value such as "none" or "1".
std::string md(const std::string& s) {
    if (s.empty()) return "(empty)";
    std::string o;
    for (char c : s) {
        switch (c) {
            case '\\': case '|': case '*': case '_': case '`':
                o += '\\'; o += c; break;
            case '\n': case '\r':
                o += ' '; break;
            default:
                o += c;
        }
    }
    return o;
}

using InfoTable = std::map<std::string, ueb::VarInfo>;

// First table (in order) that has an entry for name; empty VarInfo if none.
ueb::VarInfo infoOf(std::initializer_list<const InfoTable*> tables, const std::string& name) {
    for (auto* t : tables) {
        auto it = t->find(name);
        if (it != t->end()) return it->second;
    }
    return {};
}

const InfoTable* const kParams = &ueb::Parameters::parameter_info;
const InfoTable* const kSite = &ueb::SiteVariables::site_var_info;
const InfoTable* const kForcing = &ueb::ForcingVariables::forcing_var_info;
const InfoTable* const kOutput = &ueb::OutControl::output_var_info;

// Descriptions for the ngen_realization_* inputs, which have no table entry.
const std::map<std::string, std::string> kExtraDescriptions = {
    {"ngen_realization_start_time", "Realization start time, as Unix epoch seconds (UTC). Once all three ngen_realization_* values are set and positive, they override the control file timing (applied once)"},
    {"ngen_realization_end_time", "Realization end time, as Unix epoch seconds (UTC). See ngen_realization_start_time"},
    {"ngen_realization_dt", "Realization time step, in seconds. See ngen_realization_start_time"},
};

struct Row {
    std::string name, type, units, location, description;
    int itemsize = -1, nbytes = -1, grid = -2;
    std::vector<std::string> errors;  // getters that threw, reported as consistency findings
};

// Call one BMI getter; on exception, record it and leave `out` at `fallback`.
template <class T, class F>
void get(Row& r, const char* getter, T& out, T fallback, F&& call) {
    try {
        out = call();
    } catch (const std::exception& e) {
        out = fallback;
        r.errors.push_back(std::string(getter) + " threw: " + e.what());
    } catch (...) {
        out = fallback;
        r.errors.push_back(std::string(getter) + " threw a non-standard exception");
    }
}

Row query(ueb::BmiUEB& m, const std::string& n) {
    Row r; r.name = n;
    get(r, "GetVarType", r.type, std::string("<throws>"), [&] { return m.GetVarType(n); });
    get(r, "GetVarUnits", r.units, std::string("<throws>"), [&] { return m.GetVarUnits(n); });
    get(r, "GetVarItemsize", r.itemsize, -1, [&] { return m.GetVarItemsize(n); });
    get(r, "GetVarNbytes", r.nbytes, -1, [&] { return m.GetVarNbytes(n); });
    get(r, "GetVarGrid", r.grid, -2, [&] { return m.GetVarGrid(n); });
    get(r, "GetVarLocation", r.location, std::string("<throws>"), [&] { return m.GetVarLocation(n); });
    return r;
}

void addErrors(const Row& r, const char* role, std::vector<std::string>& problems) {
    for (auto& e : r.errors) problems.push_back("`" + r.name + "` (" + role + "): " + e);
}

void varTable(std::ostream& o, const std::vector<Row>& rows, std::vector<std::string>& problems,
              std::vector<std::string>& badGrid, const char* role) {
    o << "| Name | Type | Units | Item size (B) | Grid | Location | Description |\n|---|---|---|---|---|---|---|\n";
    for (auto& r : rows) {
        o << "| `" << r.name << "` | " << md(r.type) << " | " << md(r.units) << " | " << r.itemsize
          << " | " << r.grid << " | " << md(r.location) << " | " << md(r.description) << " |\n";
        if (r.description.empty()) problems.push_back("`" + r.name + "` (" + role + "): no description in the src/bmi tables");
        if (r.type.empty()) problems.push_back("`" + r.name + "` (" + role + "): GetVarType returns an empty string");
        if (r.units.empty()) problems.push_back("`" + r.name + "` (" + role + "): GetVarUnits returns an empty string");
        if (r.location.empty()) problems.push_back("`" + r.name + "` (" + role + "): GetVarLocation returns an empty string");
        if (r.grid == -1) badGrid.push_back(r.name);  // -2 means GetVarGrid threw (reported below)
        addErrors(r, role, problems);
    }
    o << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: bmi_introspect <control_file> <output.md>\n";
        return 2;
    }
    const std::string config = argv[1];

    ueb::BmiUEB m;
    m.Initialize(config);

    std::vector<Row> inputs, outputs;
    for (auto& n : m.GetInputVarNames()) {
        Row r = query(m, n);
        r.description = infoOf({kForcing, kParams, kSite}, n).description;
        auto extra = kExtraDescriptions.find(n);
        if (r.description.empty() && extra != kExtraDescriptions.end()) r.description = extra->second;
        inputs.push_back(r);
    }
    for (auto& n : m.GetOutputVarNames()) {
        Row r = query(m, n);
        r.description = infoOf({kOutput}, n).description;
        outputs.push_back(r);
    }

    std::vector<std::string> problems, badGrid;
    std::ostringstream o;

    o << "# UEB BMI Interface Reference\n\n"
      << "> Generated by `tools/bmi_docs/bmi_introspect` (`cmake --build <build dir> --target bmi-docs`). Do not edit by hand.\n"
      << "> Values come from the model's own BMI getters after `Initialize(\"" << config
      << "\")` in `examples/bmi_test`.\n\n";

    o << "## BMI interface\n\n";

    o << "### Component\n\n"
      << "| Property | Value |\n|---|---|\n"
      << "| Component name | " << md(m.GetComponentName()) << " |\n"
      << "| Time units | `" << m.GetTimeUnits() << "` |\n"
      << "| Time step | " << m.GetTimeStep() << " |\n"
      << "| Start time | " << m.GetStartTime() << " |\n"
      << "| End time (example config; the control file's end time) | " << m.GetEndTime() << " |\n"
      << "| GetInputItemCount | " << m.GetInputItemCount() << " |\n"
      << "| GetOutputItemCount | " << m.GetOutputItemCount() << " |\n\n";

    if ((int)inputs.size() != m.GetInputItemCount())
        problems.push_back("GetInputItemCount() = " + std::to_string(m.GetInputItemCount()) +
                           " but GetInputVarNames() returns " + std::to_string(inputs.size()) + " names");
    if ((int)outputs.size() != m.GetOutputItemCount())
        problems.push_back("GetOutputItemCount() = " + std::to_string(m.GetOutputItemCount()) +
                           " but GetOutputVarNames() returns " + std::to_string(outputs.size()) + " names");

    o << "### Input variables (" << inputs.size() << ")\n\n"
      << "The list is the same whatever each forcing's input type in the forcing input control file. UEB applies "
      << "the three `ngen_realization_*` values once, when all three are set and positive. For `Prec`, `Ta`, `Qsi`, `Qli` and `AP` with input type 0 or 1, `SetValue` writes into "
      << "the series read from the file, one step behind the model: before the first `Update` it writes before "
      << "the start of the array, and before each later step it overwrites the value the previous step used. "
      << "Each step's own value still comes from the file (a `Ta` value set this way enters only the day's "
      << "temperature range, which reads the day's earlier steps), so to pass a forcing through BMI give it "
      << "input type 3. `qair`, "
      << "`uebu2d` and `uebv2d` are used only when RH or v has input type 3.\n\n";
    varTable(o, inputs, problems, badGrid, "input");

    o << "### Output variables (" << outputs.size() << ")\n\n";
    varTable(o, outputs, problems, badGrid, "output");

    o << "### Control variables (" << std::size(kControlVars) << ")\n\n"
      << "Handled by `GetValue`/`SetValue` but not listed by `GetInputVarNames`/`GetOutputVarNames`.\n\n"
      << "| Name | Type | Item size (B) | Use |\n|---|---|---|---|\n";
    for (auto& c : kControlVars) {
        Row r = query(m, c.name);
        o << "| `" << c.name << "` | " << md(r.type) << " | " << r.itemsize << " | " << md(c.use) << " |\n";
        if (r.type.empty()) problems.push_back(std::string("`") + c.name + "` (control): GetVarType returns an empty string");
        addErrors(r, "control", problems);
    }
    o << "\n";

    o << "### Parameters and site variables through BMI\n\n"
      << "Parameters and site variables aren't listed by `GetInputVarNames`, but `GetValue`, `SetValue`, "
      << "`GetVarType`, `GetVarItemsize`, `GetVarNbytes` and `GetVarUnits` accept their names: each is one `float` "
      << "(4 bytes), in the units given under Model parameters and Site variables below. A value set after `Initialize` has the same effect as the same value in the file, "
      << "except for the initial conditions `USic`, `WSis`, `Tic` and `WCic`, which `Initialize` has already copied "
      << "into the model state: setting them later has no effect and gives no error. For a site variable read from a "
      << "netCDF grid (type 1), `SetValue` sets the first cell only. `SetValue` ignores names it doesn't recognize, "
      << "without an error.\n\n";

    if (!badGrid.empty()) {
        std::string list;
        for (size_t i = 0; i < badGrid.size() && i < 8; ++i) list += (i ? ", `" : "`") + badGrid[i] + "`";
        if (badGrid.size() > 8) list += ", ...";
        problems.push_back("GetVarGrid returns -1 (not a valid grid id) for " + std::to_string(badGrid.size()) +
                           " variables: " + list);
    }
    o << "### Consistency checks\n\n";
    if (problems.empty()) o << "- No problems found.\n";
    for (auto& p : problems) o << "- " << p << "\n";
    o << "\n";

    o << "## Input and output files\n\n";

    o << "### Control file\n\n"
      << "The file passed to `Initialize`. It names the other input files and sets the run period. "
      << "Lines are read in this order. File names are used as written, so relative paths are relative to "
      << "the working directory. Once all three `ngen_realization_*` inputs are set and positive, they replace "
      << "lines 9 to 11.\n\n"
      << "| Line | Values | Description |\n|---|---|---|\n";
    for (size_t i = 0; i < ueb::ControlFile::file_lines.size(); ++i) {
        const auto& l = ueb::ControlFile::file_lines[i];
        o << "| " << i + 1 << " | " << md(l.values) << " | " << md(l.description) << " |\n";
    }
    o << "\n";

    o << "### Model parameters (" << NPARS << ")\n\n"
      << "Read from the parameter file named on line 2 of the control file. The first line is a header. "
      << "Then each parameter, in the order below, takes two lines: a label (`name: description`) and the value. "
      << "Labels are not checked: values are read by position.\n\n"
      << "| # | Name | Units | Description |\n|---|---|---|---|\n";
    for (int i = 0; i < NPARS; ++i) {
        const auto& n = ueb::Parameters::parameter_names[i];
        o << "| " << i + 1 << " | `" << n << "` | " << md(infoOf({kParams}, n).units) << " | " << md(infoOf({kParams}, n).description) << " |\n";
    }
    o << "\n";

    o << "### Site variables (" << NSITEVARS << ")\n\n"
      << "Read from the site file named on line 3 of the control file. The first line is a header. "
      << "Then each variable, in the order below, takes a label line (`name: description`, not checked), "
      << "a type line, and for types 0 and 1 a value line:\n\n"
      << "| Type | Value line |\n|---|---|\n"
      << "| -1 | None: the built-in default in `readSiteVars` (`src/ueb/uebinputs.cpp`) is used |\n"
      << "| 0 | One number, used for every cell |\n"
      << "| 1 | A netCDF file name and the name of the 2-D variable in it, separated by a space. "
      << "Its y and x coordinates must match the watershed file's |\n\n"
      << "A lumped catchment uses type 0 throughout.\n\n"
      << "| # | Name | Units | Description |\n|---|---|---|---|\n";
    for (int i = 0; i < NSITEVARS; ++i) {
        const auto& n = ueb::SiteVariables::site_var_names[i];
        o << "| " << i + 1 << " | `" << n << "` | " << md(infoOf({kSite}, n).units) << " | " << md(infoOf({kSite}, n).description) << " |\n";
    }
    o << "\n";

    o << "### Forcing variables (" << NFORCS << ")\n\n"
      << "Read from the forcing input control file named on line 4 of the control file. The first line is a header. "
      << "Then each forcing, in the order below, takes three lines: a label (`name: description`, not checked), "
      << "an input type, and a value line:\n\n"
      << "| Type | Source | Value line |\n|---|---|---|\n"
      << "| -1 | Computed by the model (RH only, from Vp) | A placeholder number |\n"
      << "| 0 | Time-series text file, one value for all cells | The file name |\n"
      << "| 1 | netCDF time series, per cell | Base file name, variable name, time dimension name, number of files. "
      << "With base `prec` and 2 files, `prec0.nc` and `prec1.nc` are read in order. Their y and x coordinates must match the watershed file's |\n"
      << "| 2 | Constant | The value |\n"
      << "| 3 | Set by the framework through `SetValue` | A placeholder number, used until the first `SetValue` |\n\n"
      << "A time-series text file has a header line, then one line per time step: year, month, day, "
      << "hour (a whole number) and the value, separated by whitespace. The dates are not checked: values are "
      << "used in order from the start of the run, so the file must start at the run's start time and have "
      << "no gaps (missing values are not handled). All times, in text and netCDF files, are in the time "
      << "zone given by the control file's UTC offset. irad and ireadalb (parameters) and the control file's "
      << "input mode decide which forcings are used; see the descriptions below. Type 3 works only for forcings "
      << "that are BMI inputs (see the input variables table), and only with sub-daily inputs. With type 3, "
      << "RH is derived from `qair` and v from `uebu2d` and `uebv2d`. Some forcings are read by time step "
      << "(or by day) whatever their input type, so they must be type 0 or 1: Qsi when irad = 1, Qnet when "
      << "irad = 3, and, with daily inputs, Prec, v, Tmin, Tmax, Qsi and Qli.\n\n"
      << "| # | Name | Units | Description |\n|---|---|---|---|\n";
    for (int i = 0; i < NFORCS; ++i) {
        const auto& n = ueb::ForcingVariables::forcing_var_names[i];
        o << "| " << i + 1 << " | `" << n << "` | " << md(infoOf({kForcing}, n).units) << " | " << md(infoOf({kForcing}, n).description) << " |\n";
    }
    o << "\n";

    o << "### Output control file\n\n"
      << "Read from the file named on line 5 of the control file. Outputs are written at `Finalize`, "
      << "into files named here, unless the library is built with `UEB_SUPPRESS_OUTPUTS`. "
      << "Counts of 0 (or that build option) mean UEB writes no files of its own. "
      << "The first line is a header; then three groups, each a count line followed by that many entry lines:\n\n"
      << "| Group | Entry line | Output |\n|---|---|---|\n"
      << "| Point outputs | y index, x index (0-based cell indices in the watershed grid), file name | "
      << "A text file with every output at every time step for that cell: a header line, then one row per step "
      << "in the order of the output names (`Year` to `errMB`). Some header labels differ from the output "
      << "names (for example `Ws` for `SWE`) |\n"
      << "| netCDF outputs | output name, file name, units | A netCDF file of that output for every cell, "
      << "with the units string as given |\n"
      << "| Aggregated outputs | output name, units, `SUM` or `AVE` | One series per watershed zone, the sum or "
      << "average over the zone's cells, written to the aggregated output file (control file line 6) |\n\n"
      << "Output names are those in the output variables table above except `SWE_kg_m2` and `SWIT_mm`, "
      << "plus `Ta`, `RH`, `Qsi` and `Qli`, which the BMI doesn't list as outputs because forcings use those names. "
      << "Text after the expected values on a line is ignored, so lines can carry comments.\n\n";

    o << "### Watershed file\n\n"
      << "The netCDF file named on line 7 of the control file. Its 2-D integer variable (line 8 names it and its "
      << "y and x coordinate variables) defines the grid. Every cell not equal to the variable's `_FillValue` is "
      << "modeled. Its value is the zone the cell is aggregated into; when aggregated outputs are requested, "
      << "zones must be numbered 1, 2, 3 and so on. "
      << "A lumped catchment is a 1 x 1 grid with value 1, as in `watershed_onecell.nc` in the examples.\n";

    std::ofstream f(argv[2]);
    if (!f) {
        std::cerr << "bmi_introspect: cannot write " << argv[2] << "\n";
        return 1;
    }
    f << o.str();
    std::cerr << "bmi_introspect: wrote " << argv[2] << " (" << problems.size() << " consistency findings)\n";
    return 0;
}
