#ifndef UEB_VARINFO
#define UEB_VARINFO

#include <string>

namespace ueb {

// Metadata for a named model variable: the units string reported by
// BMI GetVarUnits, and a short human-readable description (used for
// generated documentation, see tools/bmi_docs).
struct VarInfo {
    std::string units;
    std::string description;
};

} // namespace ueb

#endif
