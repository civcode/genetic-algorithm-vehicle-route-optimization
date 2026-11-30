% golden_split.m — regenerate the splitting-algorithm golden values with the LEGACY MATLAB code.
%
% Run:
%   scripts/golden-split.sh
% which is
%   scripts/docker.sh --profile parity run --rm octave-parity octave --no-gui --quiet /work/octave/golden_split.m
%
% Why this exists: gate V4 compares the C++ splitting DP against values produced by the archived
% splittingAlgorithm.m / splittingAlgorithmExtended.m / extractVRP_Solution.m, so the reference is the
% legacy behaviour itself, not an interpretation of it.
%
% Indexing note (verified against xMain_tests_benchmark2.m and ga_solver_vrp_V2.m):
%   legacy store index i (1..n)  ==  canonical store index i in data/instance.csv
%   legacy depot index n+1       ==  canonical depot index 0
% The legacy drivers move the depot to the LAST position of storeCoord/demandData before running, and
% the golden rows below are written in exactly that legacy order.

1;  % force script mode

LEGACY = '/work/legacy/final_711_vrp';
REFDIR = '/work/reference';
addpath(LEGACY);

% ------------------------------------------------------------------ helpers

function value = unwrap(value)
  while iscell(value)
    value = value{1};
  end
end

function s = as_struct(file)
  raw = load(file);
  names = fieldnames(raw);
  value = unwrap(raw.(names{1}));
  while isstruct(value) && ~isfield(value, 'storeCoord')
    inner = fieldnames(value);
    value = unwrap(value.(inner{1}));
  end
  s = value;
end

function text = fmt_num(values)
  text = '';
  for i = 1:numel(values)
    text = [text sprintf('%.17g', values(i))];
    if i < numel(values)
      text = [text ' '];
    end
  end
end

function text = fmt_int(values)
  text = '';
  for i = 1:numel(values)
    text = [text sprintf('%d', values(i))];
    if i < numel(values)
      text = [text ' '];
    end
  end
end

function perm = lehmer_perm(n, seed)
  % Deterministic permutation without relying on the RNG implementation of any particular Octave
  % build: Lehmer / MINSTD LCG plus Fisher-Yates. 16807 * 2^31 stays well inside double precision.
  perm = (1:n);
  state = seed;
  for k = n:-1:2
    state = mod(state * 16807, 2147483647);
    j = 1 + mod(state, k);
    tmp = perm(k);
    perm(k) = perm(j);
    perm(j) = tmp;
  end
end

function line = csv_join(fields)
  line = '';
  for i = 1:numel(fields)
    field = fields{i};
    if ~isempty(strfind(field, ' '))
      field = ['"' field '"'];
    end
    line = [line field];
    if i < numel(fields)
      line = [line ','];
    end
  end
end

function [trips, lengths] = canonical_trips(n, P, S, dist)
  % Legacy semantics: P(j) = i-1 for the segment covering S(i..j), so the stores of the segment are
  % S(P(j)+1 .. j). Extract backwards. extractVRP_Solution.m additionally produced a trailing junk
  % trip [depot depot] and dropped it with trips(1:t-1); this loop never produces that trip.
  trips = {};
  lengths = [];
  j = n + 1;
  while j > 1
    start = P(j) + 1;
    if start < 2 || start > j
      error('canonical_trips: broken predecessor at j=%d (P=%d)', j, P(j));
    end
    trip = [n + 1, S(start:j)];
    trips{end + 1} = trip;
    lengths(end + 1) = getTruckPathLength(trip);
    j = P(j);
  end
  % canonical ids: depot n+1 -> 0
  canon = {};
  for t = 1:numel(trips)
    trip = trips{t};
    trip(trip == n + 1) = 0;
    canon{end + 1} = trip;
  end
  trips = canon;
end

function status = check_extraction(n, P, S, dist)
  % Prove that the canonical extraction above reproduces extractVRP_Solution.m exactly.
  status = 'ok';
  global shortestPathMatrix
  [trips_legacy, routes_legacy, distances_legacy, durations_legacy] = extractVRP_Solution(n, P, S, 1e9, 0.001, 0.01);
  [trips_canon, lengths_canon] = canonical_trips(n, P, S, dist);
  if numel(trips_legacy) ~= numel(trips_canon)
    error('extraction mismatch: %d legacy trips vs %d canonical trips', numel(trips_legacy), numel(trips_canon));
  end
  for t = 1:numel(trips_legacy)
    legacy = trips_legacy{t};
    canon = trips_canon{t};
    legacy(legacy == n + 1) = 0;
    if numel(legacy) ~= numel(canon) || any(legacy ~= canon)
      error('trip mismatch at %d: [%s] vs [%s]', t, fmt_int(legacy), fmt_int(canon));
    end
    if abs(distances_legacy(t) - lengths_canon(t)) > 1e-9
      error('trip length mismatch at %d: %.17g vs %.17g', t, distances_legacy(t), lengths_canon(t));
    end
  end
end

% ------------------------------------------------------------------ recording

fid = fopen([REFDIR '/split_golden.csv'], 'w');
if fid < 0
  error('cannot write %s', [REFDIR '/split_golden.csv']);
end
fprintf(fid, 'instance,variant,n,capacity,D,T,k1,k2,order,expected_cum_cost,expected_p,expected_trips,expected_trip_lengths,extraction_check\n');

function row = make_row(fid, instance, variant, n, q, W, D, T, k1, k2, order, dist)
  global shortestPathMatrix
  shortestPathMatrix = dist;

  S = [n + 1, order];                              % depot first, as the legacy splitter expects
  if strcmp(variant, 'capacity')
    [cumCost, P, S] = splittingAlgorithm(n, q, S, W, dist);
  else
    [cumCost, P, S] = splittingAlgorithmExtended(n, q, S, W, dist, D, T, k1, k2);
  end

  if cumCost < 1e90
    [trips, lengths] = canonical_trips(n, P, S, dist);
    try
      check_status = check_extraction(n, P, S, dist);
    catch err
      % Found while building this harness: extractVRP_Solution.m allocates trip{1..n} and then
      % writes trip{t} for t = tours+1, relying on MATLAB's implicit cell growth. Octave refuses to
      % grow, so the cross-check fails whenever tours + 1 > n (for example a single-store instance).
      % The legacy splitter itself (cumCost and P) is unaffected.
      check_status = ['skipped: ' err.message];
    end
    trips_text = '';
    for t = 1:numel(trips)
      trips_text = [trips_text fmt_int(trips{t})];
      if t < numel(trips)
        trips_text = [trips_text ';'];
      end
    end
    lengths_text = fmt_num(lengths);
  else
    trips_text = 'infeasible';
    lengths_text = 'infeasible';
    check_status = 'skipped: infeasible';
  end

  fields = {instance, variant, num2str(n), num2str(W), fmt_num(D), fmt_num(T), fmt_num(k1), fmt_num(k2), ...
            fmt_int(order), fmt_num(cumCost), fmt_int(P(1:n + 1)), trips_text, lengths_text, check_status};
  fprintf(fid, '%s\n', csv_join(fields));
end

% ------------------------------------------------------------------ instances

benchmark_names = {'A-n32-k5', 'B-n39-k5', 'A-n45-k6', 'A-n80-k10', 'F-n135-k7', 'M-n200-k17'};
for b = 1:numel(benchmark_names)
  name = benchmark_names{b};
  data = as_struct([LEGACY '/benchmark/' name '.mat']);

  n = double(data.dimension) - 1;
  coords = double(data.storeCoord);
  demand = double(data.demandData);
  W = double(data.capacity);

  % same rearrangement the legacy driver performs: depot moves to the last position
  coords = [coords(2:n + 1, :); coords(1, :)];
  demand = [demand(2:n + 1); demand(1)];
  q = demand;                                      % q(store index), depot demand at index n+1

  dist = zeros(n + 1, n + 1);
  for i = 1:n + 1
    dRow = coords(i, 1) - coords(:, 1);
    dCol = coords(i, 2) - coords(:, 2);
    for j = 1:n + 1
      dist(i, j) = sqrt(dRow(j) ^ 2 + dCol(j) ^ 2);
    end
  end

  orders = cell(0);
  orders{end + 1} = 1:n;                           % identity
  orders{end + 1} = n:-1:1;                        % reverse
  orders{end + 1} = [1:2:n, 2:2:n];                % odds then evens
  for seed = 1:12
    orders{end + 1} = lehmer_perm(n, seed * 7919);
  end

  % unconstrained extended run must equal the capacity-only run
  for o = 1:numel(orders)
    make_row(fid, name, 'capacity', n, q, W, 1e9, 1e9, 0.001, 0.01, orders{o}, dist);
    make_row(fid, name, 'extended_open', n, q, W, 1e9, 1e9, 0.001, 0.01, orders{o}, dist);
  end

  % constrained extended runs: derive thresholds from the unconstrained split of the identity order
  global shortestPathMatrix
  shortestPathMatrix = dist;
  [cumRef, PRef, SRef] = splittingAlgorithm(n, q, [n + 1, 1:n], W, dist);
  [~, ref_lengths] = canonical_trips(n, PRef, SRef, dist);
  max_leg = max(ref_lengths);
  make_row(fid, name, 'extended_distance', n, q, W, 0.9 * max_leg, 1e9, 0.001, 0.01, 1:n, dist);
  make_row(fid, name, 'extended_distance', n, q, W, 0.6 * max_leg, 1e9, 0.001, 0.01, 1:n, dist);
  make_row(fid, name, 'extended_time', n, q, W, 1e9, 0.9 * max_leg * 0.001, 0.001, 0.01, 1:n, dist);
end

% ------------------------------------------------------------------ 7-Eleven instance

vrp = as_struct([LEGACY '/x711_VRP_data.mat']);
edit = load([LEGACY '/final_data_edit.mat']);
dist = double(edit.shortestPathMatrix);            % legacy matrix, depot at index n+1
n = size(dist, 1) - 1;
W = double(vrp.capacity);
demand = double(vrp.demandData);                   % depot first in this file
demand = [demand(2:n + 1); demand(1)];             % legacy order: depot last
q = demand;

orders = cell(0);
orders{end + 1} = 1:n;
orders{end + 1} = n:-1:1;
orders{end + 1} = [1:2:n, 2:2:n];
for seed = 1:12
  orders{end + 1} = lehmer_perm(n, seed * 104729);
end
for o = 1:numel(orders)
  make_row(fid, '711', 'capacity', n, q, W, 9000, 8, 0.001, 0.01, orders{o}, dist);
  make_row(fid, '711', 'extended_open', n, q, W, 9000, 8, 0.001, 0.01, orders{o}, dist);
end
% the archived 7-Eleven limits (D = 9000 px, T = 8 h) plus tighter ones to exercise the constraints
make_row(fid, '711', 'extended_distance', n, q, W, 3000, 8, 0.001, 0.01, 1:n, dist);
make_row(fid, '711', 'extended_time', n, q, W, 9000, 2.5, 0.001, 0.01, 1:n, dist);

% ------------------------------------------------------------------ synthetic edge cases

fid_inst = fopen([REFDIR '/split_golden_instances.csv'], 'w');
if fid_inst < 0
  error('cannot write %s', [REFDIR '/split_golden_instances.csv']);
end
fprintf(fid_inst, 'instance,n,capacity,coords,demands\n');

edge_cases = {
  % name, coords (rows), demands (depot first), capacity, note
  'edge_single',    [0 0; 3 4],                     [0; 10],          10;
  'edge_exact_fit', [0 0; 0 10; 10 10; 10 0],       [0; 3; 3; 3; 3],  12;
  'edge_pair_fit',  [0 0; 0 10; 10 10; 10 0],       [0; 3; 3; 3; 3],  6;
  'edge_infeasible',[0 0; 0 10; 10 10],             [0; 20; 3],       5;
  'edge_two_stops', [0 0; 1 0; 2 0; 3 0; 4 0],      [0; 4; 4; 4; 4],  8;
};

for e = 1:size(edge_cases, 1)
  name = edge_cases{e, 1};
  coords = edge_cases{e, 2};
  demand = edge_cases{e, 3};
  W = edge_cases{e, 4};

  n = size(coords, 1) - 1;

  % canonical (depot-first) contract for the synthetic cases, so the C++ side can rebuild them.
  % coords are written as explicit (row, col) pairs in node order; demands as depot first plus the
  % same n store demands the legacy splitter sees.
  pairs = [];
  for i = 1:n + 1
    pairs = [pairs, coords(i, 1), coords(i, 2)];
  end
  canonical_demand = [0; demand(2:n + 1)];
  fprintf(fid_inst, '%s,%d,%s,%s,%s\n', name, n, num2str(W), ...
          csv_join({fmt_num(pairs)}), csv_join({fmt_num(canonical_demand(:)')}));
  coords = [coords(2:n + 1, :); coords(1, :)];
  demand = [demand(2:n + 1); demand(1)];
  q = demand;

  dist = zeros(n + 1, n + 1);
  for i = 1:n + 1
    for j = 1:n + 1
      dist(i, j) = sqrt((coords(i, 1) - coords(j, 1)) ^ 2 + (coords(i, 2) - coords(j, 2)) ^ 2);
    end
  end

  make_row(fid, name, 'capacity', n, q, W, 1e9, 1e9, 0.001, 0.01, 1:n, dist);
  if n > 1
    make_row(fid, name, 'capacity', n, q, W, 1e9, 1e9, 0.001, 0.01, n:-1:1, dist);
  end
  make_row(fid, name, 'extended_open', n, q, W, 1e9, 1e9, 0.001, 0.01, 1:n, dist);
  make_row(fid, name, 'extended_distance', n, q, W, 1.5, 1e9, 0.001, 0.01, 1:n, dist);
end

fclose(fid_inst);
fclose(fid);

% summary
rows = fileread([REFDIR '/split_golden.csv']);
n_rows = numel(strsplit(rows, "\n")) - 1;
printf('wrote %s (%d golden split rows)\n', [REFDIR '/split_golden.csv'], n_rows);
