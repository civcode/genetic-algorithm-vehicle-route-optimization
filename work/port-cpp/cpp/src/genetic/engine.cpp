#include "vrp/genetic/engine.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <utility>

#include "vrp/genetic/operators.hpp"

namespace vrp {
namespace {

constexpr std::uint32_t kStageTsp = 1;
constexpr std::uint32_t kStageVrp = 2;
constexpr std::uint32_t kStageTrips = 3;

std::uint32_t stage_tag(const GaConfig& config) {
  if (config.init_mode == "Seeded") return kStageVrp;
  return kStageTsp;
}

}  // namespace

GaResult run_ga(const std::vector<NodeId>& stores, const GaConfig& config, const OrderCost& cost_fn,
                const LocalImprove& local_improve, std::uint64_t seed, ExecutionPolicy policy,
                const Population* seeded_population) {
  std::string error;
  if (!validate_ga_config(config, error)) throw std::invalid_argument("invalid GA config: " + error);
  const int n = static_cast<int>(stores.size());
  if (n < 2) throw std::invalid_argument("GA needs at least two stores");

  const auto started = std::chrono::steady_clock::now();
  GaConfig settings = config;          // the adaptive schedule may change rates during the run
  const std::uint32_t stage = stage_tag(settings);
  GaResult result;
  result.config_used = settings;

  long long evaluations = 0;
  const auto evaluate = [&](const std::vector<NodeId>& order) {
    ++evaluations;
    return cost_fn(order);
  };

  // ------------------------------------------------------------------ initial population
  Population current(settings.population_size, n);
  for (int i = 0; i < settings.population_size; ++i) {
    std::vector<NodeId> order;
    if (seeded_population != nullptr && i < seeded_population->count()) {
      order = seeded_population->order(i);
    } else {
      KeyedRng rng(make_key(seed, kStageTsp + stage, 0, static_cast<std::uint32_t>(i), 4));
      // random_permutation returns store ids, which is what a chromosome stores.
      order = random_permutation(stores, rng);
    }
    if (static_cast<int>(order.size()) != n) throw std::invalid_argument("seeded chromosome has wrong length");
    current.set_order(i, order);
  }

  std::vector<double> objective(static_cast<std::size_t>(settings.population_size), 0.0);
  const auto evaluate_population = [&](const Population& population, std::vector<double>& costs) {
    parallel_for(0, static_cast<std::size_t>(population.count()), policy,
                 [&](std::size_t i) { costs[i] = evaluate(population.order(static_cast<int>(i))); });
  };
  evaluate_population(current, objective);

  Population next;
  std::vector<double> next_costs;

  for (int q = 1; q <= settings.generations; ++q) {
    // ------------------------------------------------ history (deterministic scan, tie by index)
    int best_index = 0;
    int worst_index = 0;
    double sum = 0.0;
    for (int i = 1; i < settings.population_size; ++i) {
      if (objective[static_cast<std::size_t>(i)] < objective[static_cast<std::size_t>(best_index)]) best_index = i;
      if (objective[static_cast<std::size_t>(i)] > objective[static_cast<std::size_t>(worst_index)]) worst_index = i;
    }
    for (const double value : objective) sum += value;

    // bufChrom of the archived solver: the fittest chromosome of this generation is carried over into
    // the next one (see the elitism block at the end of the loop).
    const std::vector<NodeId> buf_chrom = current.order(best_index);
    const double buf_cost = objective[static_cast<std::size_t>(best_index)];

    result.history.push_back(GenerationRecord{q, objective[static_cast<std::size_t>(best_index)],
                                              sum / static_cast<double>(settings.population_size),
                                              objective[static_cast<std::size_t>(worst_index)],
                                              settings.swap_mutation_rate, settings.inversion_mutation_rate});

    // ------------------------------------------------ selection
    KeyedRng selection_rng(make_key(seed, stage, static_cast<std::uint32_t>(q), 0, 1));
    const std::vector<int> idx_cross = roulette_select(objective, settings.crossover_rate, selection_rng);

    // ------------------------------------------------ double-buffered crossover
    next.copy_from(current);
    next_costs = objective;

    for (std::size_t pair = 0; pair + 1 < idx_cross.size(); pair += 2) {
      const int i = idx_cross[pair];
      const int j = idx_cross[pair + 1];
      const std::vector<NodeId> parent1 = current.order(i);
      const std::vector<NodeId> parent2 = current.order(j);
      const double obj_parent1 = objective[static_cast<std::size_t>(i)];
      const double obj_parent2 = objective[static_cast<std::size_t>(j)];

      KeyedRng crossover_rng(make_key(seed, stage, static_cast<std::uint32_t>(q),
                                      static_cast<std::uint32_t>(pair / 2), 2));
      const std::vector<std::vector<NodeId>> children = crossover(parent1, parent2, crossover_rng);
      const double obj_child1 = evaluate(children[0]);
      const double obj_child2 = evaluate(children[1]);
      const double best_parent = std::min(obj_parent1, obj_parent2);

      KeyedRng ticket_rng(make_key(seed, stage, static_cast<std::uint32_t>(q),
                                   static_cast<std::uint32_t>(pair / 2), 6));
      bool set_pos_one = false;
      if (obj_child1 < best_parent || ticket_rng.bernoulli(settings.ticket_rate)) {
        if (obj_parent1 < obj_parent2) {
          next.set_order(j, children[0]);
          next_costs[static_cast<std::size_t>(j)] = obj_child1;
        } else {
          next.set_order(i, children[0]);
          next_costs[static_cast<std::size_t>(i)] = obj_child1;
          set_pos_one = true;
        }
      }
      if (obj_child2 < best_parent || ticket_rng.bernoulli(settings.ticket_rate)) {
        if (set_pos_one) {
          next.set_order(j, children[1]);
          next_costs[static_cast<std::size_t>(j)] = obj_child2;
        } else {
          next.set_order(i, children[1]);
          next_costs[static_cast<std::size_t>(i)] = obj_child2;
        }
      }
    }

    // ------------------------------------------------ mutation on the buffered population
    for (int i = 0; i < settings.population_size; ++i) {
      std::vector<NodeId> order = next.order(i);
      bool mutated = false;
      if (settings.enable_swap_mutation) {
        KeyedRng rng(make_key(seed, stage, static_cast<std::uint32_t>(q), static_cast<std::uint32_t>(i), 3));
        mutated = swap_mutation(order, settings.swap_mutation_rate, rng) || mutated;
      }
      if (settings.enable_inversion_mutation) {
        KeyedRng rng(make_key(seed, stage, static_cast<std::uint32_t>(q), static_cast<std::uint32_t>(i), 7));
        mutated = inversion_mutation(order, settings.inversion_mutation_rate, rng) || mutated;
      }
      if (mutated) {
        next.set_order(i, order);
        next_costs[static_cast<std::size_t>(i)] = evaluate(order);
      }
    }

    // ------------------------------------------------ periodic local search
    if (settings.enable_two_opt && settings.two_opt_period > 0 && q % settings.two_opt_period == 0) {
      parallel_for(0, static_cast<std::size_t>(settings.population_size), policy, [&](std::size_t i) {
        const std::vector<NodeId> improved = local_improve(next.order(static_cast<int>(i)),
                                                            next_costs[i]);
        next.set_order(static_cast<int>(i), improved);
        next_costs[i] = evaluate(improved);
      });
    }

    // ------------------------------------------------ archived elitism
    // ga_solver_V5.m ends every generation with
    //     idxWorst = find(objVal == max(objVal)); p.chrom(idxWorst(1)) = bufChrom;
    //     objVal(idxWorst(1)) = minObjVal(q);
    // i.e. the previous generation's fittest chromosome replaces the current worst individual. Without
    // it the population decays, which is exactly what the archived run relies on being prevented.
    if (settings.population_size > 2) {
      int worst_new = 0;
      for (int i = 1; i < settings.population_size; ++i) {
        if (next_costs[static_cast<std::size_t>(i)] > next_costs[static_cast<std::size_t>(worst_new)]) worst_new = i;
      }
      next.set_order(worst_new, buf_chrom);
      next_costs[static_cast<std::size_t>(worst_new)] = buf_cost;
    }

    current.copy_from(next);
    objective.swap(next_costs);

    // ------------------------------------------------ archived schedule, opt-in
    if (settings.adaptive_mutation && settings.period_alt > 0 && q % settings.period_alt == 0 && q > settings.period_alt) {
      const int first = q - settings.period_alt;
      bool stalled = true;
      for (int g = first; g < q; ++g) {
        if (result.history[static_cast<std::size_t>(g - 1)].best_px !=
            result.history[static_cast<std::size_t>(q - 1)].best_px) {
          stalled = false;
          break;
        }
      }
      if (stalled) {
        settings.swap_mutation_rate += settings.swap_mutation_delta;
        settings.ticket_rate = settings.ticket_rate_high;
        result.config_used = settings;
      }
    }
  }

  // ------------------------------------------------ deterministic best reduction
  int best_index = 0;
  for (int i = 1; i < settings.population_size; ++i) {
    if (objective[static_cast<std::size_t>(i)] < objective[static_cast<std::size_t>(best_index)]) best_index = i;
  }
  result.best_order = current.order(best_index);
  result.best_cost_px = objective[static_cast<std::size_t>(best_index)];
  result.final_population = current;
  result.final_costs = objective;
  result.config_used = settings;
  result.evaluations = evaluations;
  result.wall_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
  return result;
}

}  // namespace vrp
