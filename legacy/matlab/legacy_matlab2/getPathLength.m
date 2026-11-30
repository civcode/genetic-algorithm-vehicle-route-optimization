function pathLength = getPathLength(storeList)
%==========================================================================
% Returns the length of the path connectiong all stores in storeList
% including the way from and to the depot
%==========================================================================
global shortestPathMatrix

%idxDepot = length(shortestPathMatrix(:,1));
% way from depot to first store
%pathLength = shortestPathMatrix(idxDepot, storeList(1));
pathLength = 0;

% ad all vertices between stores 
for i=1:length(storeList)-1
    start = storeList(i);
    stop  = storeList(i+1);
    pathLength = pathLength + round(shortestPathMatrix(start,stop));
end
    
% way from last store to depot
pathLength = pathLength + round(shortestPathMatrix(storeList(i+1),storeList(1)));