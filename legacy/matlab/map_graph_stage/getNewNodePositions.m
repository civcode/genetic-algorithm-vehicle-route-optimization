function getNewNodePositions(roadPoints, maxNormDist, minNodeDist)

global maskNewNodes

% compute the position of a new node on the road
% defined by the vector roadPoints
% =========================================================================

noPoints = length(roadPoints);
P1 = roadPoints(1,:);
P2 = roadPoints(noPoints,:);

% figure
% scatter(roadPoints(:,1),roadPoints(:,2))

distVect = zeros(1,noPoints-2);
for i=2:noPoints-1
    actPoint = roadPoints(i,:);
    distVect(i) = getDistance(P1,P2,actPoint);
end

[maxVal,idx] = max(distVect);


% insert a new node, if the distance to the road point
% succeds the defined limit maxNormDist
if numel(maxVal) ~= 0
    
    % compute distance of the potential new node
    % and the end-nodes
    actNode = roadPoints(idx(1),:);
    buf1 = actNode-P1;
    buf2 = actNode-P2;
    dist1 = sqrt(buf1*buf1');
    dist2 = sqrt(buf2*buf2');
    nodeDist = min([dist1,dist2]);
    
    if nodeDist > minNodeDist
       
        if maxVal(1) > maxNormDist 
            row = roadPoints(idx(1),1);
            col = roadPoints(idx(1),2);
            maskNewNodes(row,col) = 255;

            % recursively call the function again
            % one additional node brings two new road-pieces
            roadPiece1 = roadPoints(1:idx(1),:);
            roadPiece2 = roadPoints(idx(1):noPoints,:);

            getNewNodePositions(roadPiece1, maxNormDist, minNodeDist);
            getNewNodePositions(roadPiece2, maxNormDist, minNodeDist);

        end
    end
end



% figure
% imagesc(maskNewNodes)
% hold
% 
% plot(roadPoints)
% plot(distVect)


    
% % P1 = [10,5]
% % P2 = [-20,5]
% % Q = [15,30]
% % 
% % getDistance(P1,P2,Q)
% % 
% % P1 = [0,0]
% % P2 = [10,0]
% % Q = [10,1]
% % 
% % len = 10;
% % delta = (Q)/len;
% % for i=1:len
% %     Qi = P1+delta*i;
% %     getDistance(P1,P2,Qi)
% % end
