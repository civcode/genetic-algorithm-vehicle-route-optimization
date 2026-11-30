#pragma once

#include <cstdlib>
#include <filesystem>

namespace vrp_test {

inline std::filesystem::path data_dir() {
  if (const char* env = std::getenv("VRP_DATA_DIR"); env != nullptr && *env != '\0') return env;
  return VRP_TEST_DATA_DIR;
}

}  // namespace vrp_test
