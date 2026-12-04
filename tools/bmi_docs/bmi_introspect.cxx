// bmi_introspect: generate a Markdown reference for the UEB BMI interface.
//
// The model is initialized with an example control file and then queried
// through its own BMI getters, so the output reflects exactly what a framework
// such as ngen sees. Parameter and site-variable tables come from the static
// name/unit tables in src/bmi/.
//
// Usage: bmi_introspect <control_file> <output.md>
// Run it from the directory the control file's relative paths are based on
// (examples/bmi_test). The CMake target `bmi-docs` does this.
//
// It does not call Update() or Finalize(), so it writes no model output.

#include <vector>  // bmi.hxx needs <vector> before it is included

#include "bmi_ueb.hxx"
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

// Descriptions for the ngen realization-time inputs, which have no table entry.
const std::map<std::string, std::string> kExtraDescriptions = {
    {"ngen_realization_start_time", "Realization start time from ngen, as Unix epoch seconds (UTC). Once all three ngen_realization_* values are set and positive, they override the control file timing (applied once)"},
    {"ngen_realization_end_time", "Realization end time from ngen, as Unix epoch seconds (UTC). See ngen_realization_start_time"},
    {"ngen_realization_dt", "Realization time step from ngen, in seconds. See ngen_realization_start_time"},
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
      << "> Generated by `tools/bmi_docs/bmi_introspect` (`make bmi-docs`). Do not edit by hand.\n"
      << "> Values come from the model's own BMI getters after `Initialize(\"" << config
      << "\")` in `examples/bmi_test`.\n\n";

    o << "## Component\n\n"
      << "| Property | Value |\n|---|---|\n"
      << "| Component name | " << md(m.GetComponentName()) << " |\n"
      << "| Time units | `" << m.GetTimeUnits() << "` |\n"
      << "| Time step | " << m.GetTimeStep() << " |\n"
      << "| Start time | " << m.GetStartTime() << " |\n"
      << "| End time (example config) | " << m.GetEndTime() << " |\n"
      << "| GetInputItemCount | " << m.GetInputItemCount() << " |\n"
      << "| GetOutputItemCount | " << m.GetOutputItemCount() << " |\n\n";

    if ((int)inputs.size() != m.GetInputItemCount())
        problems.push_back("GetInputItemCount() = " + std::to_string(m.GetInputItemCount()) +
                           " but GetInputVarNames() returns " + std::to_string(inputs.size()) + " names");
    if ((int)outputs.size() != m.GetOutputItemCount())
        problems.push_back("GetOutputItemCount() = " + std::to_string(m.GetOutputItemCount()) +
                           " but GetOutputVarNames() returns " + std::to_string(outputs.size()) + " names");

    o << "## Input variables (" << inputs.size() << ")\n\n";
    varTable(o, inputs, problems, badGrid, "input");

    o << "## Output variables (" << outputs.size() << ")\n\n";
    varTable(o, outputs, problems, badGrid, "output");

    o << "## Control variables (" << std::size(kControlVars) << ")\n\n"
      << "Handled by `GetValue`/`SetValue` but not listed by `GetInputVarNames`/`GetOutputVarNames`.\n\n"
      << "| Name | Type | Item size (B) | Use |\n|---|---|---|---|\n";
    for (auto& c : kControlVars) {
        Row r = query(m, c.name);
        o << "| `" << c.name << "` | " << md(r.type) << " | " << r.itemsize << " | " << md(c.use) << " |\n";
        if (r.type.empty()) problems.push_back(std::string("`") + c.name + "` (control): GetVarType returns an empty string");
        addErrors(r, "control", problems);
    }
    o << "\n";

    o << "## Model parameters (" << NPARS << ")\n\n"
      << "Read by position from the `param.dat` file named in the control file (one label line, then one value line, per parameter).\n\n"
      << "| # | Name | Units | Description |\n|---|---|---|---|\n";
    for (int i = 0; i < NPARS; ++i) {
        const auto& n = ueb::Parameters::parameter_names[i];
        o << "| " << i + 1 << " | `" << n << "` | " << md(infoOf({kParams}, n).units) << " | " << md(infoOf({kParams}, n).description) << " |\n";
    }
    o << "\n";

    o << "## Site variables (" << NSITEVARS << ")\n\n"
      << "Read by position from the site/initial-conditions file named in the control file.\n\n"
      << "| # | Name | Units | Description |\n|---|---|---|---|\n";
    for (int i = 0; i < NSITEVARS; ++i) {
        const auto& n = ueb::SiteVariables::site_var_names[i];
        o << "| " << i + 1 << " | `" << n << "` | " << md(infoOf({kSite}, n).units) << " | " << md(infoOf({kSite}, n).description) << " |\n";
    }
    o << "\n";

    o << "## Forcing variables (" << NFORCS << ")\n\n"
      << "Configured in `inputcontrol.dat`. Each entry has an input type code followed by a value or file name.\n\n"
      << "| # | Name | Units | Description |\n|---|---|---|---|\n";
    for (int i = 0; i < NFORCS; ++i) {
        const auto& n = ueb::ForcingVariables::forcing_var_names[i];
        o << "| " << i + 1 << " | `" << n << "` | " << md(infoOf({kForcing}, n).units) << " | " << md(infoOf({kForcing}, n).description) << " |\n";
    }
    o << "\n";

    if (!badGrid.empty()) {
        std::string list;
        for (size_t i = 0; i < badGrid.size() && i < 8; ++i) list += (i ? ", `" : "`") + badGrid[i] + "`";
        if (badGrid.size() > 8) list += ", ...";
        problems.push_back("GetVarGrid returns -1 (not a valid grid id) for " + std::to_string(badGrid.size()) +
                           " variables: " + list);
    }
    o << "## Consistency checks\n\n";
    if (problems.empty()) o << "- No problems found.\n";
    for (auto& p : problems) o << "- " << p << "\n";

    std::ofstream f(argv[2]);
    if (!f) {
        std::cerr << "bmi_introspect: cannot write " << argv[2] << "\n";
        return 1;
    }
    f << o.str();
    std::cerr << "bmi_introspect: wrote " << argv[2] << " (" << problems.size() << " consistency findings)\n";
    return 0;
}
