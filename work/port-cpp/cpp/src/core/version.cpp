#include "vrp/core/version.hpp"

namespace vrp {

std::string project_version() {
#ifdef VRP_VERSION
  return VRP_VERSION;
#else
  return "unversioned";
#endif
}

std::string toolchain_report(bool tbb_backend) {
  std::string out = "compiler ";
#ifdef __VERSION__
  out += __VERSION__;
#else
  out += "unknown";
#endif
  out += tbb_backend ? ", tbb=on" : ", tbb=off";
#ifdef NDEBUG
  out += ", NDEBUG";
#endif
  return out;
}

}  // namespace vrp
