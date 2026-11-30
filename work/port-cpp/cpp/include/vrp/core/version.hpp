#pragma once

#include <string>

namespace vrp {

std::string project_version();
// compiler + backend + build flags; recorded in every run artifact. The caller passes what the
// binary actually links (vrp_parallel reports it), so a report can never claim a backend that
// was not compiled in.
std::string toolchain_report(bool tbb_backend = false);

// Reads an environment variable, empty when unset (container provenance fields).
std::string env_or_empty(const char* name);

}  // namespace vrp
