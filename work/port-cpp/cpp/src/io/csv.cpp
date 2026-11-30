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



std::vector<std::string> split_csv_quoted(const std::string& line) {
  std::vector<std::string> fields;
  std::string field;
  bool quoted = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    if (quoted) {
      if (c == '"') {
        if (i + 1 < line.size() && line[i + 1] == '"') {
          field += '"';
          ++i;
        } else {
          quoted = false;
        }
      } else {
        field += c;
      }
    } else if (c == '"') {
      quoted = true;
    } else if (c == ',') {
      fields.push_back(field);
      field.clear();
    } else {
      field += c;
    }
  }
  fields.push_back(field);
  return fields;
}

std::vector<double> parse_numbers(const std::string& text) {
  std::vector<double> values;
  std::istringstream stream(text);
  std::string token;
  while (stream >> token) values.push_back(std::stod(token));
  return values;
}

std::vector<int> parse_ints(const std::string& text) {
  std::vector<int> values;
  std::istringstream stream(text);
  std::string token;
  while (stream >> token) values.push_back(std::stoi(token));
  return values;
}

std::vector<RoadNode> load_road_nodes_csv(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty road node file: " + path.string());
  const auto header = split_csv(line);
  const int id_i = field_index(header, "node_id");
  const int row_i = field_index(header, "row_px");
  const int col_i = field_index(header, "col_px");
  if (id_i < 0 || row_i < 0 || col_i < 0) throw std::runtime_error("unexpected road node header: " + line);

  std::vector<RoadNode> nodes;
  int expected_id = 1;   // legacy skeleton ids are 1-based
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv(line);
    if (fields.size() < header.size()) throw std::runtime_error("short row: " + line);
    const int id = std::stoi(fields[id_i]);
    if (id != expected_id) throw std::runtime_error("road node ids must be 1..n in order, got " + std::to_string(id));
    RoadNode node;
    node.id = id;
    node.coord.row_px = std::stod(fields[row_i]);
    node.coord.col_px = std::stod(fields[col_i]);
    nodes.push_back(node);
    ++expected_id;
  }
  if (nodes.empty()) throw std::runtime_error("road node file has no rows");
  return nodes;
}

std::vector<RoadEdge> load_road_edges_csv(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty road edge file: " + path.string());
  const auto header = split_csv(line);
  const int u_i = field_index(header, "u");
  const int v_i = field_index(header, "v");
  const int w_i = field_index(header, "length_px");
  if (u_i < 0 || v_i < 0 || w_i < 0) throw std::runtime_error("unexpected road edge header: " + line);

  std::vector<RoadEdge> edges;
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv(line);
    if (fields.size() < header.size()) throw std::runtime_error("short row: " + line);
    RoadEdge edge;
    edge.u = std::stoi(fields[u_i]);
    edge.v = std::stoi(fields[v_i]);
    edge.csv_length_px = std::stod(fields[w_i]);
    if (edge.u <= 0 || edge.v <= 0) throw std::runtime_error("road edge endpoints must be positive: " + line);
    if (edge.u == edge.v) throw std::runtime_error("road edge must not be a self loop: " + line);
    edges.push_back(edge);
  }
  if (edges.empty()) throw std::runtime_error("road edge file has no rows");
  return edges;
}

std::vector<RoadNodeId> load_store_to_node_csv(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty mapping file: " + path.string());
  const auto header = split_csv(line);
  const int store_i = field_index(header, "store_id");
  const int node_i = field_index(header, "skeleton_node_id");
  if (store_i < 0 || node_i < 0) throw std::runtime_error("unexpected mapping header: " + line);

  std::vector<RoadNodeId> mapping;
  int expected = 0;
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv(line);
    if (fields.size() < header.size()) throw std::runtime_error("short row: " + line);
    const int store = std::stoi(fields[store_i]);
    if (store != expected) throw std::runtime_error("store ids must be 0..n-1 in order, got " + std::to_string(store));
    mapping.push_back(std::stoi(fields[node_i]));
    ++expected;
  }
  if (mapping.empty()) throw std::runtime_error("mapping file has no rows");
  return mapping;
}

OptPathReference load_optpath_reference(const std::filesystem::path& min_length_csv,
                                       const std::filesystem::path& predecessors_csv) {
  OptPathReference reference;
  {
    std::ifstream in(min_length_csv);
    if (!in) throw std::runtime_error("cannot open " + min_length_csv.string());
    std::string line;
    std::getline(in, line);   // node_id,min_path_length_px
    for (; std::getline(in, line);) {
      if (trim(line).empty()) continue;
      const auto fields = split_csv(line);
      if (fields.size() < 2) throw std::runtime_error("short row: " + line);
      reference.distance_px.push_back(std::stod(fields[1]));
    }
  }
  {
    std::ifstream in(predecessors_csv);
    if (!in) throw std::runtime_error("cannot open " + predecessors_csv.string());
    std::string line;
    std::getline(in, line);   // node_id,predecessor_node_id
    for (; std::getline(in, line);) {
      if (trim(line).empty()) continue;
      const auto fields = split_csv(line);
      if (fields.size() < 2) throw std::runtime_error("short row: " + line);
      reference.predecessor.push_back(std::stoi(fields[1]));
    }
  }
  if (reference.distance_px.size() != reference.predecessor.size()) {
    throw std::runtime_error("optpath reference files disagree on node count");
  }
  return reference;
}


std::vector<GoldenInstance> load_golden_instances(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty golden instance file: " + path.string());
  const auto header = split_csv(line);
  const int name_i = field_index(header, "instance");
  const int n_i = field_index(header, "n");
  const int cap_i = field_index(header, "capacity");
  const int coords_i = field_index(header, "coords");
  const int demand_i = field_index(header, "demands");
  if (name_i < 0 || n_i < 0 || cap_i < 0 || coords_i < 0 || demand_i < 0) {
    throw std::runtime_error("unexpected golden instance header: " + line);
  }

  std::vector<GoldenInstance> instances;
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv_quoted(line);
    GoldenInstance golden;
    golden.name = trim(fields[static_cast<std::size_t>(name_i)]);
    golden.n = std::stoi(fields[static_cast<std::size_t>(n_i)]);
    golden.capacity = std::stoi(fields[static_cast<std::size_t>(cap_i)]);
    const auto coords = parse_numbers(fields[static_cast<std::size_t>(coords_i)]);
    golden.demand = parse_numbers(fields[static_cast<std::size_t>(demand_i)]);
    if (coords.size() != static_cast<std::size_t>(2 * (golden.n + 1))) {
      throw std::runtime_error(golden.name + ": coords do not match n");
    }
    if (golden.demand.size() != static_cast<std::size_t>(golden.n + 1)) {
      throw std::runtime_error(golden.name + ": demands do not match n");
    }
    for (int i = 0; i <= golden.n; ++i) {
      Point point;
      point.row_px = coords[static_cast<std::size_t>(2 * i)];
      point.col_px = coords[static_cast<std::size_t>(2 * i + 1)];
      golden.coords.push_back(point);
    }
    instances.push_back(std::move(golden));
  }
  return instances;
}

std::vector<SplitGoldenRow> load_split_golden(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  std::string line;
  if (!std::getline(in, line)) throw std::runtime_error("empty golden split file: " + path.string());
  const auto header = split_csv(line);
  auto index = [&](const char* name) {
    const int i = field_index(header, name);
    if (i < 0) throw std::runtime_error(std::string("split golden header lacks ") + name);
    return i;
  };
  const int instance_i = index("instance"), variant_i = index("variant"), n_i = index("n");
  const int cap_i = index("capacity"), d_i = index("D"), t_i = index("T"), k1_i = index("k1");
  const int k2_i = index("k2"), order_i = index("order"), cost_i = index("expected_cum_cost");
  const int p_i = index("expected_p"), trips_i = index("expected_trips");
  const int lens_i = index("expected_trip_lengths"), check_i = index("extraction_check");

  std::vector<SplitGoldenRow> rows;
  for (; std::getline(in, line);) {
    if (trim(line).empty()) continue;
    const auto fields = split_csv_quoted(line);
    SplitGoldenRow row;
    row.instance = trim(fields[static_cast<std::size_t>(instance_i)]);
    row.variant = trim(fields[static_cast<std::size_t>(variant_i)]);
    row.n = std::stoi(fields[static_cast<std::size_t>(n_i)]);
    row.capacity = std::stoi(fields[static_cast<std::size_t>(cap_i)]);
    row.D = std::stod(fields[static_cast<std::size_t>(d_i)]);
    row.T = std::stod(fields[static_cast<std::size_t>(t_i)]);
    row.k1 = std::stod(fields[static_cast<std::size_t>(k1_i)]);
    row.k2 = std::stod(fields[static_cast<std::size_t>(k2_i)]);
    row.order = parse_ints(fields[static_cast<std::size_t>(order_i)]);
    row.expected_p_legacy = parse_ints(fields[static_cast<std::size_t>(p_i)]);
    row.extraction_check = trim(fields[static_cast<std::size_t>(check_i)]);

    const std::string cost_text = trim(fields[static_cast<std::size_t>(cost_i)]);
    row.expected_cum_cost_px = std::stod(cost_text);

    const std::string trips_text = trim(fields[static_cast<std::size_t>(trips_i)]);
    if (trips_text != "infeasible") {
      std::istringstream stream(trips_text);
      std::string chunk;
      while (std::getline(stream, chunk, ';')) {
        row.expected_trips.push_back(parse_ints(chunk));
      }
      row.expected_trip_lengths_px = parse_numbers(trim(fields[static_cast<std::size_t>(lens_i)]));
    }
    if (static_cast<int>(row.order.size()) != row.n) {
      throw std::runtime_error(row.instance + ": order length does not match n");
    }
    if (static_cast<int>(row.expected_p_legacy.size()) != row.n + 1) {
      throw std::runtime_error(row.instance + ": P length does not match n+1");
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

std::filesystem::path resolve_reference_dir(const std::string& from_option) {
  if (!from_option.empty()) return from_option;
  if (const char* env = std::getenv("VRP_REFERENCE_DIR"); env != nullptr && *env != '\0') return env;
  return "reference";
}

std::filesystem::path resolve_data_dir(const std::string& from_option) {
  if (!from_option.empty()) return from_option;
  if (const char* env = std::getenv("VRP_DATA_DIR"); env != nullptr && *env != '\0') return env;
  return "data";
}

LoadedInstance load_instance_by_name(const std::string& name) {
  LoadedInstance loaded;
  loaded.name = name;
  const std::filesystem::path data = resolve_data_dir("");
  if (name == "711") {
    const std::filesystem::path instance_file = data / "instance.csv";
    const std::filesystem::path matrix_file = data / "distance_matrix.csv";
    const std::filesystem::path meta_file = data / "instance_meta.json";
    loaded.instance = load_instance_csv(instance_file);
    // Capacity lives in the metadata side-car (M1 contract), not in instance.csv.
    loaded.instance.capacity = read_json_int(meta_file, "capacity", 0);
    loaded.data_files = {instance_file, matrix_file, meta_file, data / "store_to_node.csv",
                         data / "road_nodes.csv", data / "road_edges.csv"};
    return loaded;
  }
  const std::filesystem::path benchmarks = data / "benchmarks";
  const std::filesystem::path instance_file = benchmarks / (name + ".instance.csv");
  const std::filesystem::path matrix_file = benchmarks / (name + ".matrix.csv");
  if (!std::filesystem::exists(instance_file)) {
    throw std::runtime_error("unknown instance '" + name + "': no " + instance_file.string());
  }
  const std::filesystem::path meta_file = benchmarks / (name + ".meta.json");
  loaded.instance = load_instance_csv(instance_file);
  loaded.instance.capacity = read_json_int(meta_file, "capacity", 0);
  loaded.data_files = {instance_file, matrix_file, meta_file};
  return loaded;
}

}  // namespace vrp::io