#pragma once

#include <string>

namespace vrp {

std::string project_version();
// compiler + backend + build flags; recorded in every run artifact. The caller passes what the
// binary actually links (vrp_parallel reports it), so a report can never claim a backend that
// was not compiled in.
std::string toolchain_report(bool tbb_backend = false);

}  // namespace vrp
