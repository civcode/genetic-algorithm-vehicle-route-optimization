% split_bench.m — how expensive is ONE legacy splitting-algorithm evaluation in interpreted Octave?
%
% Diagnostic only (not part of any gate). Milestone M7 measures the C++ stage-2 evaluation at ~37 µs.
% This measures the archived splittingAlgorithm.m on the same frozen data so the speed-up claim is a
% measurement rather than an excuse.
%
% Run:
%   scripts/docker.sh run --rm octave-parity octave --no-gui --quiet /work/octave/split_bench.m

1;  % script mode

LEGACY = '/work/legacy/final_711_vrp';
addpath(LEGACY);

% ---------------------------------------------------------------- frozen instance data
fid = fopen('/work/data/instance.csv'); fgetl(fid);
cols = textscan(fid, '%f %s %f %f %f', 'Delimiter', ','); fclose(fid);
store_id = cols{1}; demand = cols{5};
keep = store_id > 0;                 % depot (id 0) is not a store in the legacy numbering
q = demand(keep);
n = numel(q);                        % 188 stores
capacity = 500;

D = csvread('/work/data/distance_matrix.csv', 1, 1);   % header row and id column skipped
assert(size(D, 1) == n + 1 && size(D, 2) == n + 1, 'distance matrix is not 189x189');

% Legacy convention: store i (1..n), depot at n+1; the drivers hand the depot over as the last entry.
rng(20090614);
iterations = 200;

elapsed = 0.0;
for it = 1:iterations
  storeIdx = [randperm(n), n + 1];
  t0 = tic;
  [cumCost, ~, ~] = splittingAlgorithm(n, q, storeIdx, capacity, D);
  elapsed += toc(t0);
end

printf('octave %s\n', version());
printf('legacy splittingAlgorithm on %d stores: %.3f ms per call (%d calls, %.3f s total)\n', ...
       n, elapsed / iterations * 1000.0, iterations, elapsed);
printf('last call cost %.1f px\n', cumCost);
