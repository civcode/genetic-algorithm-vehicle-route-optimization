function [cumCost,P,S] = splittingAlgorithmExtended(n,q,storeIdx,...
                            W,distanceMatrix,D,T,k1,k2)
%======================================================================
% Splitting Algrithm
%======================================================================
%   Input:  n ... Number of stores (without the depot)
%           q ... Demand of stores (without the depot)
%                   q = demandData(1:noOfStores);   
%           
%           storeIdx ... Array with the indices of stores including            
%                        the depot. 
%           W ... Truck capacity
%           distanceMatrix ... Matrix containing the distances 
%                              Dimension (n+1)x(n+1)
%           D ... Maximum Truck distance
%
%           k1,k2 ... Used to compute the truck operating time T   
%           T ... Maximum Truck operating time
%                 Operating time is computed by the formula:
%                 t_operation = cost*k1 + n_tour *k2
%                 where k1 ... time-per-distance coefficient
%                       k2 ... time-per-store coefficient
%                       cost ... tour distance
%                       n_tour ... number of stores in tour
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


% Set up shortest path-cost vector
V = 1e100 * ones(n+1,1); 
V(1) = 0;

% Set up shortest path-cost vector
P = zeros(n+1,1);

    for i=2:n+1
        
        loadVal = 0;    % load of current tour
        cost = 0;       % cost of current tour
        n_tour = 0;     % number of stores in current tour
        buf = - 1;
        j = i;
        
        %==================================================================
%         while j<=n+1 & loadVal<W & cost < D & (n_tour*k1+cost*k2) < T
        while j<=n+1 & loadVal<W & cost < D & (cost*k1) < T    
        %==============================================================
        % Above are all the constraints of the VRP
        %   loadVal ... total amount of goods for current truck
        %   cost    ... total length of the current tour
        %   timeVal ... total time of the current tour
        %==================================================================
            %length(find(P==P(j)))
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
            if loadVal <= W & cost <= D & (cost*k1) < T 
                
                if V(i-1) + cost < V(j)
                    V(j) = V(i-1) + cost;
                    P(j) = i-1;
                    %n_tour = n_tour + 1;
                end
                j = j+1;
            end
        end
    end
    
cumCost = V(n+1);
    