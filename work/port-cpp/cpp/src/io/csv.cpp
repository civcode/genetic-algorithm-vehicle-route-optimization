#include "vrp/io/csv.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace vrp::io {
namespace {

std::vector<std::string> split_csv(const std::string& line) {
  std::vector<std::string> fields;
  std::string field;
  std::istringstream stream(line);
  while (std::getline(stream, field, ',')) fields.push_back(field);
  return fields;
}

std::string trim(const std::string& s) {
  const auto begin = s.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) return "";
  const auto end = s.find_last_not_of(" \t\r\n");
  return s.substr(begin, end - begin + 1);
}

int field_index(const std::vector<std::string>& header, const std::string& name) {
  for (std::size_t i = 0; i < header.size(); ++i) {
    if (trim(header[i]) == name) return static_cast<int>(i);
  }
  return -1;
}

}  // namespace

Instance load_instance_csv(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());

  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty instance file: " + path.string());
  const auto header = split_csv(line);
  const int id_i = field_index(header, "id");
  const int role_i = field_index(header, "role");
  const int row_i = field_index(header, "row_px");
  const int col_i = field_index(header, "col_px");
  const int demand_i = field_index(header, "demand");
  if (id_i < 0 || role_i < 0 || row_i < 0 || col_i < 0 || demand_i < 0) {
    throw std::runtime_error("unexpected instance header: " + line);
  }

  Instance inst;
  int depot_count = 0;
  int expected_id = 0;
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv(line);
    if (fields.size() < header.size()) throw std::runtime_error("short row: " + line);
    const int id = std::stoi(fields[id_i]);
    if (id != expected_id) {
      throw std::runtime_error("instance ids must be 0..n-1 in order, got " + std::to_string(id));
    }
    if (id == 0 && trim(fields[role_i]) != "depot") {
      throw std::runtime_error("node 0 must be the depot");
    }
    if (trim(fields[role_i]) == "depot") ++depot_count;
    Point p;
    p.row_px = std::stod(fields[row_i]);
    p.col_px = std::stod(fields[col_i]);
    inst.coords.push_back(p);
    inst.demand.push_back(std::stod(fields[demand_i]));
    ++expected_id;
  }

  inst.node_count = expected_id;
  if (depot_count != 1) throw std::runtime_error("expected exactly one depot, found " + std::to_string(depot_count));
  return inst;
}

DistanceMatrix load_distance_matrix_csv(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());

  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty distance matrix: " + path.string());
  const auto header = split_csv(line);
  if (header.empty() || !trim(header[0]).empty()) {
    throw std::runtime_error("distance matrix header must start with an empty cell: " + line);
  }
  const std::size_t n = header.size() - 1;
  if (n == 0) throw std::runtime_error("distance matrix is empty");

  DistanceMatrix matrix(n);
  std::size_t row = 0;
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv(line);
    if (fields.size() != n + 1) throw std::runtime_error("distance matrix row has wrong width: " + line);
    if (std::stoi(fields[0]) != static_cast<int>(row)) {
      throw std::runtime_error("distance matrix rows must be ordered by index");
    }
    for (std::size_t j = 0; j < n; ++j) matrix.set(static_cast<int>(row), static_cast<int>(j), std::stod(fields[j + 1]));
    ++row;
  }
  if (row != n) throw std::runtime_error("distance matrix has " + std::to_string(row) + " rows, expected " + std::to_string(n));
  return matrix;
}

int read_json_int(const std::filesystem::path& path, const std::string& key, int fallback) {
  std::ifstream in(path);
  if (!in) return fallback;
  std::stringstream buffer;
  buffer << in.rdbuf();
  const std::string text = buffer.str();
  const std::string needle = "\"" + key + "\"";
  const auto pos = text.find(needle);
  if (pos == std::string::npos) return fallback;
  const auto colon = text.find(':', pos + needle.size());
  if (colon == std::string::npos) return fallback;
  try {
    return std::stoi(text.substr(colon + 1));
  } catch (const std::exception&) {
    return fallback;
  }
}

Instance load_instance_dir(const std::filesystem::path& data_dir) {
  Instance inst = load_instance_csv(data_dir / "instance.csv");
  inst.capacity = read_json_int(data_dir / "instance_meta.json", "capacity", 0);
  return inst;
}

std::filesystem::path resolve_data_dir(const std::string& from_option) {
  if (!from_option.empty()) return from_option;
  if (const char* env = std::getenv("VRP_DATA_DIR"); env != nullptr && *env != '\0') return env;
  return "data";
}

}  // namespace vrp::io
