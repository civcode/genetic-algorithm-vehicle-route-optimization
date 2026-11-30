function optPath = constructShortestPathV2(source,dest, optPathPred)

%==========================================================================
% Reconstruct path from source to any other node
%==========================================================================
%dest = 5
optPath = dest;
noOfNodes = length(optPathPred);

%optPathData.optPredecessor;

if dest>noOfNodes
    disp(['destination node does not exist'])
else
    if dest==source
        disp(['destination node is the source node'])
    else
        %prevNode = work(dest,2)
        prevNode = optPathPred(dest);
        while prevNode~=source
            optPath = [optPath, prevNode];
            %prevNode = work(prevNode,2);
            prevNode = optPathPred(prevNode);
        end
        optPath = fliplr([optPath, source]);
    end
end