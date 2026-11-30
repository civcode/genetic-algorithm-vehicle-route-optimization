%==========================================================================
% Experiments on Data
%==========================================================================
clear 
clear global

global shortestPathMatrix 
global shortestPathPredMatrix
% global storeCoordMapping
% global optPathData
% global nodeCoordList
global storeCoord
global map
% shortestPathMatrix

%load final_data.mat
load final_data_edit.mat
load x711_VRP_data.mat

% map = imread('data\final_edit_map_area.bmp');
map = imread('data\final_edit_map_area.jpg');

%==========================================================================
% GA Parameters
%==========================================================================
% First Stage, TSP 
noOfGenerationsTSP = 1000;
p.two_opt_search = 0;

% Second Stage, VRP 
noOfGenerationsVRP = 100000;

% Optimization Stage, VRP 
noOfGenerationsOPT = 1000;


%==========================================================================
% VRP 7-Eleven parameters
%==========================================================================
D= 9000         % max truck distance (<9000 will have effect)
T = 8           % max truck operating time (< 8 will have effect)
k1 = 0.001      % time-per-distance coefficient
k2 = 0.01       % time-per-store coefficient

% D, T ... set to high value to exclude these parameters from optimization



% %==========================================================================
% % Read Benchmar Data
% %==========================================================================
% %benchmarkData = getBenchmarkData('benchmark\A-n32-k5.vrp')
% 
% % load ('benchmark\A-n32-k5.mat')   %- okay 0.0
% % load ('benchmark\A-n45-k6.mat')   %- okay 0.03 0.0179
% % load('benchmark\A-n80-k10.mat')   %- okay 0.056 0.0089
% % load('benchmark\B-n39-k5.mat')    %- okay 0.0
%     % TSP 5000
% % load('benchmark\F-n135-k7.mat') %- okay 0.0202
% % load('benchmark\M-n200-k17.mat') %- okay 0.0028
% 
% 
% %colors = ['r','b','g','m','k'];
% noOfStores = benchmarkData.dimension-1;     % depot is not included
% storeCoord = benchmarkData.storeCoord;      
% demandData = benchmarkData.demandData;      % demand of each store
% capacity = benchmarkData.capacity;
% 
% % Rearrange vectors for own algorithm
% storeCoord = [storeCoord(2:length(storeCoord),:);storeCoord(1,:)];
%     % coordintes of depot are now at last position in the array
% demandData = [demandData(2:length(storeCoord),:);demandData(1,:)];
%     % demand of depot = 0 is at last position in the array
% 
%     
% %==========================================================================
% % Compute Shortest Path Matrix
% %==========================================================================
% noOfStores = length(storeCoord(:,1))-1;
% shortestPathMatrix = zeros(noOfStores+1,noOfStores+1);
% for i=1:noOfStores+1
%     dRow = storeCoord(i,1)-storeCoord(:,1);
%     dCol = storeCoord(i,2)-storeCoord(:,2);
%     for j=1:noOfStores+1
%         distance = sqrt(dRow.^2+dCol.^2);
%         shortestPathMatrix(i,:) = distance;
%     end
% end
% 


benchmarkData = x711_VRP

%colors = ['r','b','g','m','k'];
noOfStores = benchmarkData.dimension-1;     % depot is not included
storeCoord = benchmarkData.storeCoord;      
demandData = benchmarkData.demandData;      % demand of each store
capacity = benchmarkData.capacity;

% Rearrange vectors for own algorithm
storeCoord = [storeCoord(2:length(storeCoord),:);storeCoord(1,:)];
    % coordintes of depot are now at last position in the array
demandData = [demandData(2:length(storeCoord),:);demandData(1,:)];
    % demand of depot = 0 is at last position in the array


        
%==========================================================================
% Test GA
%==========================================================================
%==========================================================================
% Load the Problem Parameters
%==========================================================================
% The function 'problemParameters' returns the problem parameters.
% Function Parameters:  -['f1', 'f2, ... , 'f5']    ... test cases
%                       -'schaffer'                 ... Schaffer's function
%==========================================================================
p.objFuncName = 'Vehicle Routing Problem';
p.objFunc = 0;
p.objective = 'minimize';

p.populationInitMode = 'NearestNeighbour';

p.storeToVisitIndexList = 1:length(storeCoord);





h1 = figure(1);
param.setAxisFlag = 0;
p.objFuncName = 'Traveling Salesman Problem';
%==========================================================================
% Tune Algorithm Parameters
%==========================================================================


%==========================================================================
% Parameter settings without 2-opt search
%==========================================================================
if p.two_opt_search == 0
    p.population = 20;
    p.generations = noOfGenerationsTSP; %5000
    p.crossoverRate = 0.5;
    p.ticketRateInit = 0.2; %0.5
    p.mutationProbSwapInit = 0.0005;
    p.mutationProbInversion = 0.07;

    p.mutationSwap = 1;
    p.mutationInversion = 1;
    p.two_opt_search = 0;

    %p.generations = 2000;
    %rand('seed',1)
    tic
    dataTSP = ga_solver_V5(p)

    plotResultsGA(dataTSP,p,h1,param)
    toc
end





%==========================================================================
% Parameter settings 2-opt search
%==========================================================================
if p.two_opt_search == 1
    p.population = 10;  %20
    p.generations = noOfGenerationsTSP;
    p.crossoverRate = 0.8;  %0.5
    p.ticketRateInit = 0.6; %0.2
    p.mutationProbSwapInit = 0.008;    %0.0005
    p.mutationProbInversion = 0.05;     %0.07

    % 2-opt param
    p.neighboursToCheck = 5; %15 30
    p.period_two_opt = 1;


    p.mutationSwap = 1;
    p.mutationInversion = 0;
    p.two_opt_search = 1;

    tic
    dataTSP = ga_solver_V5(p)
    plotResultsGA(dataTSP,p,h1,param)
    toc
end

beep

h2 = figure(2);
%plotTSP_LOS(h2,dataTSP.optimalPath)        % line of sight 
plotTSP(h2,dataTSP.optimalPath)            % true shortest dist with map
%plotTSP_LOS_711(h2,dataTSP.optimalPath)     % line of sight with map


h3 = figure(6);
plotTSP_LOS(h3,dataTSP.optimalPath)   
axis ij;
%plotTSP_LOS_711(h3,dataTSP.optimalPath)

%plotTruckPath(h2,dataTSP.optimalPath)

%plotTSP(h2,[ 1 2 3 4 5 6 7 8 9 46 189])            % true shortest dist with map





%==========================================================================
% 2nd Stage
%==========================================================================

%==========================================================================
% Tune Algorithm Parameters
%==========================================================================
%noOfGenerationsVRP = 5000

p.population = 20;
p.crossoverRate = 0.6;  %0.8
p.generations = noOfGenerationsVRP;
p.ticketRateInit = 0.1; %0.05 %0.3
p.mutationProbSwapInit = 0.001; %0.0001; 0.001 0.0005 
p.mutationProbInversion = 0.08;     %0.08, 0.05 0.06 0.08

p.mutationSwap = 1;
p.mutationInversion = 1;
p.two_opt_search = 0;


h2 = figure(3);
p.objFuncName = 'Vehicle Routing Problem';

tic
dataVRP = ga_solver_vrp_V2(p, param, benchmarkData,...
                                              shortestPathMatrix,dataTSP);
plotResultsGA(dataVRP,p,h2,param)
toc

% tic
% dataVRP = ga_solver_vrp_red(p, param, benchmarkData,...
%     shortestPathMatrix,dataVRP)
% toc


%==========================================================================
% Build VRP solution
%==========================================================================
% depotIdx = find(dataVRP.optimalPath == noOfStores+1);
% noDepIdx = find(dataVRP.optimalPath ~= noOfStores+1);
% dataVRP.optimalPath = [dataVRP.optimalPath(depotIdx),...
%                                             dataVRP.optimalPath(noDepIdx)];
%plotTruckPathLOSBenchmark(dataVRP.optimalPath)
%plotTruckPathLOSBenchmark(dataTSP.optimalPath)



% for i=1:20
%     sol1 = dataVRP.finalChrom(i).data;
%     depotIdx = find(sol1 == noOfStores+1);
%     noDepIdx = find(sol1 ~= noOfStores+1);
%     sol2 = [sol1(depotIdx);sol1(noDepIdx)];
%     
%     n = noOfStores;
%     q = demandData;    % depot position is at index 1
%     storeIdx = dataVRP.optimalPath;
%     W = capacity;
%     %storeIdx = dataTSP.optimalPath;
%     cumCost(i) = splittingAlgorithm(n,q,sol2',W,shortestPathMatrix);
%     %cumCost(i)
% end
% min(cumCost)

    
%==========================================================================
% Splitting Algorithm
%==========================================================================
n = noOfStores;
q = demandData;    % depot position is at index 1
storeIdx = dataVRP.optimalPath;
W = capacity;


%storeIdx = dataTSP.optimalPath;
[cumCost,P,S] = splittingAlgorithm(n,q,storeIdx,W,shortestPathMatrix);


%D = 7500
% k1 = 0.001      % time-per-distance coefficient
% k2 = 0      % time-per-store coefficient
% T = 8
[cumCost,P,S] = splittingAlgorithmExtended(n,q,storeIdx,...
                            W,shortestPathMatrix,D,T,k1,k2);
%==========================================================================
% Extract VRP solution
%==========================================================================
[trip,routesSolution,tourDistances,tourDuration] = extractVRP_Solution(n,P,S,T,k1,k2);
% trip ...  cell array with all truck tours. 
%           index of depot is always at first postition
% routesSolution ... cell array with all truck tours. depot is not included
% tourDistances ... total distances of each tour

%plotTruckPathLOSBenchmarkRoutes(dataVRP.optimalPath,routesSolution)
%tourDuration

noOfTrips = length(routesSolution)


%==========================================================================
% Optimize the tours of the solution one at a time like a TSP
%==========================================================================
p.populationInitMode = 'RandomPermutation';
p.mutationSwap = 1;
p.mutationInversion = 1;
p.two_opt_search = 0;

    p.crossoverRate = 0.5;
    p.ticketRateInit = 0.2; %0.5
    p.mutationProbSwapInit = 0.0005;
    p.mutationProbInversion = 0.07;

    p.mutationSwap = 1;
    p.mutationInversion = 1;
    p.two_opt_search = 0;


pL = p;
pL.generations = noOfGenerationsOPT;
pL.periodAlt = pL.generations/10;
%pL.chrom = []
%param.plotResults = 0;


totaPathLength = 0;
pathMatrix = [];
routesSolutionOpt = {};
for i=1:length(routesSolution)
    pL.storeToVisitIndexList = routesSolution{i};
    %================================
    %tic 
    %dataLocal = ga_solver(pL, param); 
    dataLocal = ga_solver_V5(pL); 
    %toc
    
    %posOfDepot = find(dataLocal.optimalPath == noOfStores+1);
    %idxList = 
    %routesSolutionOpt{i} = dataLocal.optimalPath(1:len-1);
    if dataLocal.optPathLength < tourDistances(i)
        % optimization successful
        routesSolutionOpt{i} = dataLocal.optimalPath;
        %pathMatrix(i,1:length(dataLocal.optimalPath)) = dataLocal.optimalPath;
        totaPathLength = totaPathLength + dataLocal.optPathLength;
        tourDistancesOpt(i) = dataLocal.optPathLength;
    else
        routesSolutionOpt{i} = routesSolution{i};
        totaPathLength = totaPathLength + tourDistances(i);
        tourDistancesOpt(i) = tourDistances(i);
    end
        
end

if totaPathLength <= cumCost
    disp(['========================='])
    disp(['Optimization successful'])
    disp(['========================='])
end  


totaPathLength
benchmarkData.optimalCost
error = (totaPathLength-benchmarkData.optimalCost)/...
                                                benchmarkData.optimalCost
noOfTrucks = length(routesSolution)                                           

h = figure(4);
strings = {'VRP Solution - Achieved result'};
% plot LOS with map
%=====================
plotTruckPathLOSBenchmarkRoutes_711(h,map,strings,dataVRP.optimalPath,routesSolutionOpt)
% plot LOS without map
%plotTruckPathLOSBenchmarkRoutes_711(h,'none',strings,dataVRP.optimalPath,routesSolutionOpt)

%plotTruckPathLOSBenchmarkRoutes(dataVRP.optimalPath,routesSolution)



% Plot true path
%=====================
load final_data_edit.mat
h5=figure(7)
plotVRP_Routes_711_colour(h5,map,dataVRP.optimalPath,routesSolutionOpt)
%plotVRP_Routes_711_colour(h5,'none',dataVRP.optimalPath,routesSolutionOpt)

if length(benchmarkData.routesSolution) > 1
    h = figure(5);
    strings = {'VRP Solution - Optimal (from benchmark data)'};
    plotTruckPathLOSBenchmarkRoutes(h,strings,dataVRP.optimalPath,...
                                            benchmarkData.routesSolution)
end

% Length of optimal path solution
% optLength = 0;
% for i=1:length(benchmarkData.routesSolution)
%     currTour = [benchmarkData.dimension,benchmarkData.routesSolution{i}];
%     optLength = optLength + getTruckPathLength(currTour);
% end
% optLength


%param.plotResults = 1;


% for i=1:length(benchmarkData.routesSolution)
%     tripOpt{i} = [noOfStores+1, benchmarkData.routesSolution{i}];
% end
% totaPathLengthOpt = 0;
% for i=1:length(benchmarkData.routesSolution)
%     totaPathLengthOpt = totaPathLengthOpt + getTruckPathLength(tripOpt{i});
% end
%totaPathLengthOpt


beep
pause(0.5)
beep
