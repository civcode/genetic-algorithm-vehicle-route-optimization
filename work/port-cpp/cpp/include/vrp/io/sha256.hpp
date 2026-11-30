#pragma once

#include <filesystem>
#include <string>

namespace vrp::io {

// Used for the run.json provenance record: data files and config files are hashed so a result can be
// attributed to an exact input set.
std::string sha256_hex(const std::string& bytes);
std::string sha256_file(const std::filesystem::path& path);

}  // namespace vrp::io
