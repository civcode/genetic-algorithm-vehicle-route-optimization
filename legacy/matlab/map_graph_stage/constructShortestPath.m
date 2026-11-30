function optPath = constructShortestPath(source,dest, optPathData)

%==========================================================================
% reconstruct path from source to any other node
%==========================================================================
%dest = 5
optPath = dest;
noOfNodes = length(optPathData.optPredecessor);

%optPathData.optPredecessor;

if dest>noOfNodes
    disp(['destination node does not exist'])
else
    if dest==source
        disp(['destination node is the source node'])
    else
        %prevNode = work(dest,2)
        prevNode = optPathData.optPredecessor(dest);
        while prevNode~=source
            optPath = [optPath, prevNode];
            %prevNode = work(prevNode,2);
            prevNode = optPathData.optPredecessor(prevNode);
        end
        optPath = fliplr([optPath, source]);
    end
end
