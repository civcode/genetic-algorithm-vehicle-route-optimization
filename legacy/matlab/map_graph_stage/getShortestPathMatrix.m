%==========================================================================
% Compute the shortest path matrix
%==========================================================================
% init shortest path matrix
shortestPathMatrix = zeros(noOfStores+1,noOfStores+1);
shortestPathPredMatrix = zeros(noOfStores+1,noOfNodes);
%shortestPathPredecessor

for i=1:noOfStores+1    % stores + depot
    % define source node
    source = storeCoordMapping(i);
    % compute optimal path data
    optPathData = getShortestPath(source,connNodesMatrix,nodeCoordList); 
    
    % transfer shortest path length to shortest path matrix
    idx = storeCoordMapping(i+1:noOfStores+1);
    minPathLengthToStore = optPathData.minPathLength(idx);
    shortestPathMatrix(i+1:noOfStores+1,i) = round(minPathLengthToStore);

    % store shortest path predecessors
    %shortestPath.predecessor(i,:) = optPathData.optPredecessor;
    shortestPathPredMatrix(i,:) = optPathData.optPredecessor;
%     for k=i+1:noOfStores+1
%         idx = storeCoordMapping(k);
%         minPathLengthToStore = optPathData.minPathLength(idx);
%         shortestPathMatrix(k,i) = minPathLengthToStore;
%     end
end

% fill the values of the upper triangular matrix
shortestPathMatrix = shortestPathMatrix + shortestPathMatrix';

%==========================================================================
% Write data to text file
%==========================================================================
fid = fopen('shortestPathMatrix.txt', 'wb');
for i=1:noOfStores+1
    for j=1:noOfStores
        fprintf(fid,'%u ', shortestPathMatrix(i,j));
    end
    fprintf(fid,'%u\n', shortestPathMatrix(i,j+1));
end
fclose(fid);

fid = fopen('shortestPathPredMatrix.txt', 'wb');
for i=1:noOfStores+1
    for j=1:noOfNodes-1
        fprintf(fid,'%u ', shortestPathPredMatrix(i,j));
    end
    fprintf(fid,'%u\n', shortestPathPredMatrix(i,j+1));
end
fclose(fid);


%==========================================================================
% Write Node index - Node position correspondence to text file
%==========================================================================
fid = fopen('nodeCoordinateList.txt', 'wb');
for i=1:noOfNodes
    fprintf(fid,'%u %u\n', nodeCoordList(i,:));    
end
fclose(fid);

%==========================================================================
% Write store Coordinate mapping to text file
%==========================================================================
fid = fopen('storeCoordinateMappingt.txt', 'wb');
for i=1:noOfStores+1
    fprintf(fid,'%u\n', storeCoordMapping(i));    
end
fclose(fid);
    





