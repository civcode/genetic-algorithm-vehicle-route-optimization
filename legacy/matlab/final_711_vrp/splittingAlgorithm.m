function [cumCost,P,S] = splittingAlgorithm(n,q,storeIdx,W,distanceMatrix)
%======================================================================
% Splitting Algrithm
%======================================================================
%   Input:  n ... Number of stores (without the depot)
%           q ... Demand of stores (without the depot)
%                   q = demandData(1:noOfStores);   
%           
%           storeIdx ... Array with the indices of cities including            
%                        the depot. 
%           W ... Truck capacity
%           distanceMatrix ... Matrix containing the distances 
%                              Dimension (n+1)x(n+1)
%      
%   Output: cumCost ... total cost of all tours together
%           P ... Cost vector along the solution given by storeIdx
%           S ... StoreIdx array rearranged such that the depot is at
%                 position 1 
%
%======================================================================

% Array that contains only store indices
notDepIdx = find(storeIdx ~= n+1);   
% Depot index
depIdx = find(storeIdx == n+1);

% Rearrang the array storeIdx such that the depot is at position 1 
S = [storeIdx(depIdx),storeIdx(notDepIdx)];%[data.optimalPath(n+1),data.optimalPath(1:n)];



% set up shortest path-cost vector
V = 1e100 * ones(n+1,1); 
V(1) = 0;

% set up shortest path-cost vector
P = zeros(n+1,1);

    for i=2:n+1
        loadVal = 0;
        cost = 0;
        j = i;
        while j<=n+1 & loadVal<W
            loadVal = loadVal + q(S(j));
            if i==j
                %travelCost
                cost = 2*distanceMatrix(n+1,S(j));
            else
                travelCostPred = distanceMatrix(n+1,S(j-1));
                travelCostArc = distanceMatrix(S(j-1),S(j));
                travelCostDepot = distanceMatrix(n+1,S(j));
                cost = cost - travelCostPred + travelCostArc +...
                                                        travelCostDepot;
            end
            %loadVal
            if loadVal <= W 
                if V(i-1) + cost < V(j)
                    V(j) = V(i-1) + cost;
                    P(j) = i-1;
                end
                j = j+1;
            end
        end
    end
    
cumCost = V(n+1);
    