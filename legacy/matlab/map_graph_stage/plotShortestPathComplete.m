%==========================================================================
% Compute the shortest path
%==========================================================================
% source = 1000
% idx1 = ceil(noOfStores*rand);
% idx2 = ceil(noOfStores*rand);
map = imread('data\final_edit_map_area.bmp');

figure
imshow(map), hold on
%     for i=1:noOfStores
%         scatter(storeCoord(i,2),storeCoord(i,1),'ro',...
%                         'filled','SizeData',40)
%     end

src = 1;
source = storeCoordMapping(src);
for k=1:21
%for k=1:noOfStores
    
    dest = storeCoordMapping(k);

    %connNodesMatrix = connNodesMatrix2;
    if isempty(find(connNodesMatrix(source,:)~=0))
        disp(['the selected destination node is a dead-end'])
    else
        optPathData = getShortestPath(source,connNodesMatrix,nodeCoordList); 
        if isempty(find(connNodesMatrix(dest,:)~=0))
        %disp(['the selected destination node is a dead-end'])
        disp(['the selected destination node [',num2str(dest),'] is a dead-end'])
        else
            optPath = constructShortestPath(source,dest, optPathData);
            %imshow(orig)
%             scatter(nodeCoordList(source,2),nodeCoordList(source,1),'bs',...
%                 'filled','SizeData',50)
%             scatter(nodeCoordList(dest,2),nodeCoordList(dest,1),'bs',...
%                 'filled','SizeData',50)


            for i=1:length(optPath)-1
                buf1 = nodeCoordList(optPath(i),:);
                buf2 = nodeCoordList(optPath(i+1),:);
                selA(1) = buf1(1); selA(2)=buf2(1);
                selB(1) = buf1(2); selB(2)=buf2(2);
                plot(selB,selA,'k','lineWidth',1.5)
            end    

        end

    end
    
end

    for i=1:noOfStores
        scatter(storeCoord(i,2),storeCoord(i,1),'ro',...
                        'filled','SizeData',40)
    end

        scatter(nodeCoordList(source,2),nodeCoordList(source,1),'ko',...
                        'filled','SizeData',190)
        scatter(nodeCoordList(source,2),nodeCoordList(source,1),'go',...
                        'filled','SizeData',80)
    
%         scatter(storeCoord(src,2),storeCoord(src,1),'ko',...
%                         'filled','SizeData',190)
%         scatter(storeCoord(src,2),storeCoord(src,1),'go',...
%                         'filled','SizeData',80)
 
nodeCoordList(source,:)




% 
%         figure(2)
%         imshow(original), hold on
% 
% for j=1:10:noOfNodes
%     dest = j
%     if isempty(find(connNodesMatrix(dest,:)~=0))
%         disp(['the selected destination node is a dead-end'])
%     else
%         optPath = constructShortestPath(source,dest, optPathData);
% %         figure(2)
% %         imshow(roadSkeleton), hold on
%         scatter(nodeCoordList(source,2),nodeCoordList(source,1),'gs','LineWidth',4)
%         %scatter(nodeCoordList(dest,2),nodeCoordList(dest,1),'bs','LineWidth',4)
%         for i=1:length(optPath)-1
%             buf1 = nodeCoordList(optPath(i),:);
%             buf2 = nodeCoordList(optPath(i+1),:);
%             selA(1) = buf1(1); selA(2)=buf2(1);
%             selB(1) = buf1(2); selB(2)=buf2(2);
%             plot(selB,selA,'r','lineWidth',3)
%         end 
%         %drawnow expose
%         pause(0.01)
%     end
% end


