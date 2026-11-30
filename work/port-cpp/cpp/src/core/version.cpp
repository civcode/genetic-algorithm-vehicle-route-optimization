#include "vrp/core/version.hpp"

#include <cstdlib>

namespace vrp {

std::string project_version() {
#ifdef VRP_VERSION
  return VRP_VERSION;
#else
  return "unversioned";
#endif
}

std::string env_or_empty(const char* name) {
  const char* value = std::getenv(name);
  return value ? std::string(value) : std::string();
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
  const std::string toolchain_file = env_or_empty("VRP_TOOLCHAIN_FILE");
  if (!toolchain_file.empty()) out += ", " + toolchain_file;
  return out;
}

}  // namespace vrp
