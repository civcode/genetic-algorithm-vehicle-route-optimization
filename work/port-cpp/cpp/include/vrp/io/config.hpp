#pragma once

#include <string>

#include "vrp/io/json.hpp"
#include "vrp/parallel/execution.hpp"
#include "vrp/pipeline/pipeline.hpp"

namespace vrp::io {

// Reads a run configuration (config/*.json). Unknown keys are ignored, missing keys keep the defaults,
// but a malformed or contradictory file is an error rather than a silent fallback.
PipelineConfig load_run_config(const std::filesystem::path& path);

// Writes the configuration back out as JSON (used in run.json so a run is fully described).
JsonValue run_config_to_json(const PipelineConfig& config);

}  // namespace vrp::io
