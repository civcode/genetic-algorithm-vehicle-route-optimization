clear all

% load images
%==========================================================================
% image with the 7-eleven tags
% original = imread('test_nodes.bmp');
% 
% % edited image with enhaced roads
% img = imread('test_nodes.bmp');
% 
% img = imread('map_edit.bmp');
% original = imread('map_edit_orig.bmp');

% original = imread('data\all_map_for_shops.bmp');
% img = imread('data\all_map.bmp');
% original = imread('data\test_orig.bmp');
% img = imread('data\test_road.bmp');
%orig = imread('data\all_map_edit.bmp');
%original = imread('data\map.bmp');
%img = imread('data\roads.bmp');

orig = imread('data\final_map_raw.bmp');
original = imread('data\final_seven_only.bmp');
img = imread('data\final_roads_only.bmp');
map = imread('data\final_edit_map_area.bmp');

%img = imread('data\test_1.bmp');
% img = imread('map.bmp');
% img = imread('test-photoshop.bmp');
% % img = imread('test-photoshop_edit.bmp');
% % original = img;
% img = imread('test-photoshop-road.bmp');
% img = imread('test-photoshop-road-orig.bmp');
% img = imread('test_nodes.bmp');
% img = imread('test_nodes_small.bmp');

% param
%==========================================================================
showStoreCoord = 1;


% image size
[m,n,depth] = size(img);

% figure
% imshow(original)

% extract the coordinates of 7-eleven stores
%==========================================================================
tic
[storeCoord, noOfStores] = getRedTagPositions(original);
disp(['get store positions'])
toc
storeCoordBuffer = storeCoord;
% figure
% imshow(map), hold
% for i=1:noOfStores
%     scatter(storeCoord(i,2),storeCoord(i,1),'ro',...
%                     'filled','SizeData',40)
% end



% build the skeleton of the road-net
%==========================================================================
tic
roadSkeleton = getRoadSkeleton(img);
disp(['skeleton'])
toc

imwrite(roadSkeleton,'data\skeleton.bmp','bmp');

se = strel('diamond',1);
bw2 = imdilate(roadSkeleton,se);
% figure
% imshow(bw2)
imwrite(bw2,'data\skeleton2.bmp','bmp');

% figure
% imshow(roadSkeleton)

% find the nodes in the skeleton
%==========================================================================
tic
[skelNodeCoord,noOfSkelNodes] = getSkeletonNodePositions(roadSkeleton);
disp(['get skeleton nodes'])
toc

% figure
% imshow(roadSkeleton), hold
% for i=1:noOfSkelNodes
%     scatter(skelNodeCoord(i,2),skelNodeCoord(i,1),'o','LineWidth',2)
% end


% insert new nodes at courves
%==========================================================================
% param = showImage = 1;
%         stepSize = 20;
%         maxNormDist = 1;
%         minNodeDist = 4;
%pause
tic
newNodeCoord = insertNewNodes(roadSkeleton, skelNodeCoord, [0,1000,1,4]);
disp(['new nodes 1'])
toc


%pause
tic
[newNodeCoord, connectivity] = ...
            insertNewNodes(roadSkeleton, newNodeCoord, [0,1000,1,4]);
disp(['new nodes 2'])
toc

% figure
% imshow(roadSkeleton), hold
% for i=1:length(newNodeCoord(:,1))
%     scatter(newNodeCoord(i,2),newNodeCoord(i,1),'gx','LineWidth',4)
% end
% 
% compute the full connectivity graph
%==========================================================================
noOfNodes = length(connectivity)

% connectivity ... structure with the coordinates of node and all 
%                   connected nodes

% make list of all nodes
nodeCoordList = zeros(noOfNodes,2);
for i=1:noOfNodes
    nodeCoordList(i,:) = connectivity{i}(1,:);
end

%nodeCoordList = [nodeCoordList; storeCoord]



% transform connectivity to a matrix indexig the nodes with numbers
% instead of coordinates
connNodesMatrix = zeros(noOfNodes,7);
for i=1:noOfNodes
    cnt = length(connectivity{i}(:,1));
    for j=2:cnt
        idx = find(nodeCoordList(:,1) == connectivity{i}(j,1) &...
                   nodeCoordList(:,2) == connectivity{i}(j,2));
        connNodesMatrix(i,j-1) = idx;
    end
end

%==========================================================================
% Connect nodes that have been left out
%==========================================================================
% connNodesMatrix(1078,1) = 1033;
% connNodesMatrix(1078,2) = 1182;
% 
% connNodesMatrix(2161,1) = 2189;
% connNodesMatrix(2161,2) = 2106;
% 
% connNodesMatrix(2383,1) = 2382;
% connNodesMatrix(2383,2) = 2390;
%nodeCoordList(1091,:)
% neighbours:   [415 1405], [411 1512]
%nodeCoordList(2174,:)
% neighbours:   [1033 2915], [1029 2791]
%nodeCoordList(2396,:)
% neighbours:   [1315 3175], [1176 3180]

unconnNodes = [[417 1442];[1034 2888];[1271 3176]]
for i=1:3
    rowVect = abs(nodeCoordList(:,1)-unconnNodes(i,1));
    colVect = abs(nodeCoordList(:,2)-unconnNodes(i,2));
    dist = sqrt(rowVect.^2+colVect.^2);
    [C,I] = min(dist);    
    unconnNodesIdx(i) = I;
end
neighbourNodes = [[415 1405];[411 1512];[1033 2915];[1029 2791];...
                  [1315 3175];[1176 3180]]
for i=1:6
    rowVect = abs(nodeCoordList(:,1)-neighbourNodes(i,1));
    colVect = abs(nodeCoordList(:,2)-neighbourNodes(i,2));
    dist = sqrt(rowVect.^2+colVect.^2);
    [C,I] = min(dist);    
    neighbourNodesIdx(i) = I;
end

connNodesMatrix(unconnNodesIdx(1),3) = neighbourNodesIdx(1);
connNodesMatrix(unconnNodesIdx(1),4) = neighbourNodesIdx(2);

connNodesMatrix(unconnNodesIdx(2),1) = neighbourNodesIdx(3);
connNodesMatrix(unconnNodesIdx(2),2) = neighbourNodesIdx(4);

connNodesMatrix(unconnNodesIdx(3),1) = neighbourNodesIdx(5);
connNodesMatrix(unconnNodesIdx(3),2) = neighbourNodesIdx(6);

% pnt = [417 1459] % --> 1303
% pnt = [416 1442] % --> 1273
%connNodesMatrix(1303,2) = 1273       


% connNodesMatrix(1091,:)
% nodeCoordList(1043,:)
% connNodesMatrix(1078,1) = 1033;
% connNodesMatrix(1078,2) = 1182;
% 
% connNodesMatrix(2161,1) = 2189;
% connNodesMatrix(2161,2) = 2106;
% 
% connNodesMatrix(2383,1) = 2382;
% connNodesMatrix(2383,2) = 2390;


% fully connect all neighbouring nodes
for i=1:noOfNodes
    [row,col] = find(connNodesMatrix == i);   %find additional connections
    if ~isempty(row)
        for j=1:length(row)     %for all additional connections
            localIdx = 1;
            while connNodesMatrix(i,localIdx) ~= 0
                localIdx = localIdx + 1;
            end     %index at first empty position
            connNodesMatrix(i,localIdx) = row(j);
        end
    end
end

% way = nodeCoordList(2,:)-nodeCoordList(6,:)
% dist = sqrt(way*way')


%==========================================================================
% Find correspondence between store coordinates and map nodes
%==========================================================================
storeCoordMapping = zeros(noOfStores+1,1);
storeCoord = storeCoordBuffer;

% Enter depot exit
depotCoord = [1829 2757]
rowVect = abs(nodeCoordList(:,1)-depotCoord(1));
colVect = abs(nodeCoordList(:,2)-depotCoord(2));
dist = sqrt(rowVect.^2+colVect.^2);
[C,I] = min(dist);
storeCoordMapping(1) = I;

for i=1:noOfStores
    rowVect = abs(nodeCoordList(:,1)-storeCoord(i,1));
    colVect = abs(nodeCoordList(:,2)-storeCoord(i,2));
    dist = sqrt(rowVect.^2+colVect.^2);
    [C,I] = min(dist);
    storeCoordMapping(i+1) = I;
end
% depot coord = [1829 2757]
storeCoord = [depotCoord;storeCoord];


figure
imshow(map), hold
for i=1:noOfNodes    
    cnt = length(find(connNodesMatrix(i,:)~=0));
    if ~isempty(cnt)
        for j=1:cnt
            node = connNodesMatrix(i,j);
            buf1 = nodeCoordList(i,:);
            buf2 = nodeCoordList(node,:);
            selA(1) = buf1(1); selA(2)=buf2(1);
            selB(1) = buf1(2); selB(2)=buf2(2);
            plot(selB,selA,'k','lineWidth',0.5)
        end
    end
end
    

% figure
% imshow(map), hold
% for i=2:noOfStores+1
%     scatter(storeCoord(i,2),storeCoord(i,1),'ro',...
%                     'filled','SizeData',40)
% end


%==========================================================================
% Check connections
%==========================================================================

% figure
% imshow(original), hold
% for i=1:noOfNodes    
%     cnt = length(find(connNodesMatrix(i,:)~=0));
%     if ~isempty(cnt)
%         for j=1:cnt
%             node = connNodesMatrix(i,j);           
%             if isempty(find(connNodesMatrix(node,:)==i))
%                 buf1 = nodeCoordList(i,:);
%                 buf2 = nodeCoordList(node,:);
%                 selA(1) = buf1(1); selA(2)=buf2(1);
%                 selB(1) = buf1(2); selB(2)=buf2(2);
%                 plot(selB,selA,'k','lineWidth',2.0)
%             end
%         end
%     end
% end
% 
% 
% for i=1:noOfNodes
%     idx = find(connNodesMatrix(i,:)==1);
%     if ~isempty(idx)
%         idx
%     end
% end

% connNodesMatrix(2264,:)

% test = imread('data\calibration.bmp');
% figure
% imshow(test)
%nodeCoordList(2649,:)


% find(storeCoord(:,1)==1033)
% find(nodeCoordList(:,1)==1730)
% row = 1829
% col = 2757
% 
% pnt = [417 1459] % --> 1303
% pnt = [416 1442] % --> 1273
% row = pnt(1)
% col = pnt(2)
% rowVect = abs(nodeCoordList(:,1)-row);
% colVect = abs(nodeCoordList(:,2)-col);
% dist = sqrt(rowVect.^2+colVect.^2);
% [C,I] = min(dist)    
% nodeCoordList(I,:)
% 
% connNodesMatrix(I,:)

%     plot(colVect)
%     plot(rowVect)
%     plot(dist)

% rowN = 105
% colN = 485
% idx = find(nodeCoordList(:,1)==rowN & nodeCoordList(:,2)==colN)
% neigh = connNodesMatrix(idx,:)
% 
% rowN = 111
% colN = 491
% idx = find(nodeCoordList(:,1)==rowN & nodeCoordList(:,2)==colN)
% neigh = connNodesMatrix(idx,:)
% 
% 


% rowN = 257
% colN = 533
% idx = find(nodeCoordList(:,1)==rowN & nodeCoordList(:,2)==colN)
% neigh = connNodesMatrix(idx,:)
% 
% rowN = 261
% colN = 532
% idx = find(nodeCoordList(:,1)==rowN & nodeCoordList(:,2)==colN)
% neigh = connNodesMatrix(idx,:)




% for i=1:noOfNodes
%     [row,col] = find(connNodesMatrix==i)
%     

% connNodesMatrix2 = zeros(noOfNodes,6);
% for i=1:noOfNodes
%     cnt = length(connectivity{i}(:,1));
%     p1 = connectivity{i}(1,:) 
%     idx1 = i    
%     for j=2:cnt
%         p2 = connectivity{i}(j,:) ;
%         idx2 = find(nodeCoordList(:,1)==p2(1) & nodeCoordList(:,2)==p2(2))
%         pos = min(find(connNodesMatrix2(i,:)==0));
%         connNodesMatrix2(i,pos) = idx2;
%         pos = min(find(connNodesMatrix2(idx2,:)==0));
%         connNodesMatrix2(idx2,pos) = i;
%         
% %         idx = find(nodeCoordList(:,1) == connectivity{i}(j,1) &...
% %                    nodeCoordList(:,2) == connectivity{i}(j,2));
% %         connNodesMatrix(i,j-1) = idx;
%     end
% end

% figure
% imshow(roadSkeleton), hold
% for i=1:length(newNodeCoord(:,1))
%     scatter(newNodeCoord(i,2),newNodeCoord(i,1),'gx','LineWidth',4)
%     %text(newNodeCoord(i,2),newNodeCoord(i,1),num2str(i),'FontSize',5)
% end

%[row,col] = ginput(2)
% %==========================================================================
% % Compute the shortest path
% %==========================================================================
% source = 20
% dest = 340
% if isempty(find(connNodesMatrix(source,:)~=0))
%     disp(['the selected source node is a dead-end'])
% else
%     optPathData = getShortestPath(source,connNodesMatrix,nodeCoordList); 
% end
%     
% if isempty(find(connNodesMatrix(dest,:)~=0))
%     disp(['the selected destination node is a dead-end'])
% else
%     optPath = constructShortestPath(source,dest, optPathData);
% end
% 
% 
% figure
% imshow(roadSkeleton), hold
% scatter(nodeCoordList(source,2),nodeCoordList(source,1),'gs','LineWidth',4)
% scatter(nodeCoordList(dest,2),nodeCoordList(dest,1),'bs','LineWidth',4)
% for i=1:length(optPath)-1
%     buf1 = nodeCoordList(optPath(i),:);
%     buf2 = nodeCoordList(optPath(i+1),:);
%     selA(1) = buf1(1); selA(2)=buf2(1);
%     selB(1) = buf1(2); selB(2)=buf2(2);
%     plot(selB,selA,'r','lineWidth',4)
% end    
    
    




% for i=1:noOfNodes
%     [row,col] = find(connNodesMatrix == i);   %find additional connections
%     if ~isempty(idx)
%         for j=1:length(idx)     %for all additional connections
%             localIdx = 1;
%             while connNodesMatrix(i,localIdx) ~= 0
%                 localIdx = localIdx + 1;
%             end     %index at first empty position
%             connNodesMatrix(i,localIdx) = idx(j);
%         end
%     end
% end


            
% ind2sub(size(           
% find(connNodesMatrix ~= 0)       
%  find(connNodesMatrix(:,1) == 4)        
%  find(connNodesMatrix(:,2) == 4)           
%  find(connNodesMatrix(:,3) == 4)            
% 

% % transform connectivity to a cell array indexing the nodes with 
% % integers instead of numbers
% connNodes = cell(noOfNodes,1);
% for i=1:noOfNodes
%     cnt = length(connectivity{i}(:,1));
%     for j=2:cnt
%         idx = find(nodeCoordList(:,1) == connectivity{i}(j,1) &...
%                    nodeCoordList(:,2) == connectivity{i}(j,2));
%         connNodes{i} = [connNodes{i},idx];
%     end
% end
% 
% 
% find(connNodes == 6)

% for i=1:noOfNodes
%     if isempty(connectivity{i}(2,:))
%         connList(i).nodes = [];
%     else
%         for j=1:length(connectivity{i}(:,1))
%     
% for i=1:8
%     %actNode = connectivity{i}
%     
%     connectivity{i}
% end
% 














