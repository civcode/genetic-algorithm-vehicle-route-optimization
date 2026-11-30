%==========================================================================
% Generate VRP related data for the 7-eleven store data
%==========================================================================
load('benchmark\M-n200-k17.mat')
load final_data_edit.mat


truckCapacity = 500
noOfTrucks = 7
tightness = 0.9
noOfStores = 188

averageDemand = ((truckCapacity*noOfTrucks)*tightness)/noOfStores

%==========================================================================
% Generate demand vector
%==========================================================================
% stdDev = 15
% 
% demandVector = abs(round(0.8*rand*averageDemand + stdDev*randn(noOfStores,1)))
% 
% demandVector = round(averageDemand + stdDev * randn(noOfStores,1))
% 
% figure
% plot(demandVector)
% 
% demandVector = abs(round(0.8*rand*averageDemand + stdDev*randn(noOfStores,1)))

% Pick arbitrary demand values from the demand vector of a benchmark
% dataset
for i=1:noOfStores
    idx = ceil(rand*200);
    demandVector(i) = benchmarkData.demandData(idx);
end
demandVector = [0, demandVector];   % convention of dataset, depot is pos 1
    % all entries except depot > 0


% compute the actual tightness
tightnessAct = sum(demandVector)/noOfTrucks/truckCapacity




figure
plot(demandVector)

%==========================================================================
% Assemble the VRP data for the 7-eleven stores
%==========================================================================
x711_VRP.name        = ['7-Eleven VRP'];
x711_VRP.dimension   = noOfStores + 1;   % plus depot
x711_VRP.capacity    = truckCapacity;
x711_VRP.storeCoord  = [storeCoord(end,:);storeCoord(1:end-1,:)];
                        % convention of dataset, depot is pos 1
x711_VRP.demandData  = demandVector';
x711_VRP.noOfTrucks  = noOfTrucks;
x711_VRP.routesSolution = {};        % not known
x711_VRP.optimalCost = [];           % not known



tightnessAct = sum(x711_VRP.demandData)/x711_VRP.noOfTrucks/x711_VRP.capacity







