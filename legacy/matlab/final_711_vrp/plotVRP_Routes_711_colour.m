function plotVRP_Routes_711_colour(h,map,storeList,routesSolution)
%==========================================================================
% Plot the path of the truck on the map
%==========================================================================
global shortestPathMatrix 
global shortestPathPredMatrix
global storeCoordMapping
%global optPathData
global nodeCoordList
global storeCoord


% line width
lw1 = 4;
lw1 = 3;
lw2 = 1.5;

noOfStores = length(storeList)-1;
idxDepot = length(shortestPathMatrix(:,1));


figure(h)
if ~strcmp(map, 'none')
    imshow(map), hold on
else
    hold off
end

colorsVect = {'g' 'r' 'b' 'w' 'c' 'm'};
colorsStyleVect = {'g' 'r' 'b' 'w' 'c' 'm' 'g-.' 'r-.' 'b-.' 'c-.' 'm-.'};

lineWidth = lw1;
for k=1:length(routesSolution)

    storeList = routesSolution{k};
    %==========================================================================
    % Plot the path from depot to first store
    %==========================================================================
    source = storeCoordMapping(idxDepot);
    dest = storeCoordMapping(storeList(1));
    % get the shortest path coordinates
    optPathPred = shortestPathPredMatrix(idxDepot,:);
    %optPath = constructShortestPath(source,dest, optPathData);
    optPath = constructShortestPathV2(source,dest, optPathPred);
    for i=1:length(optPath)-1 
        buf1 = nodeCoordList(optPath(i),:);
        buf2 = nodeCoordList(optPath(i+1),:);
        %selA(1) = buf1(1); selA(2)=buf2(1);
        %selB(1) = buf1(2); selB(2)=buf2(2);
        %plot(selB,selA,'k','lineWidth',1.5)
        plot([buf1(2),buf2(2)],[buf1(1),buf2(1)],'k','lineWidth',lineWidth)
        hold on
    end    

    scatter(storeCoord(storeList(1),2),storeCoord(storeList(1),1),'ro',...
                            'filled','SizeData',40), hold on
    %pause
    %==========================================================================
    % Plot the paths between the stores
    %==========================================================================
    for i=1:length(storeList)-1
        source = storeCoordMapping(storeList(i));
        dest   = storeCoordMapping(storeList(i+1));

        optPathPred = shortestPathPredMatrix(storeList(i),:);
        optPath = constructShortestPathV2(source,dest, optPathPred);

        for j=1:length(optPath)-1 
            buf1 = nodeCoordList(optPath(j),:);
            buf2 = nodeCoordList(optPath(j+1),:);
            %selA(1) = buf1(1); selA(2)=buf2(1);
            %selB(1) = buf1(2); selB(2)=buf2(2);
            %plot(selB,selA,'k','lineWidth',1.5)
            plot([buf1(2),buf2(2)],[buf1(1),buf2(1)],'k','lineWidth',lineWidth)
        end 

        scatter(storeCoord(storeList(i+1),2),storeCoord(storeList(i+1),1),'ro',...
                            'filled','SizeData',40)

        %pause
    end

    
    %==========================================================================
    % Plot the path from the last store to the depot
    %==========================================================================
    source = storeCoordMapping(storeList(i+1)); 
    dest   = storeCoordMapping(idxDepot);
    % get the shortest path coordinates
    optPathPred = shortestPathPredMatrix(storeList(i+1),:);
    %optPath = constructShortestPath(source,dest, optPathData);
    optPath = constructShortestPathV2(source,dest, optPathPred);
    for i=1:length(optPath)-1 
        buf1 = nodeCoordList(optPath(i),:);
        buf2 = nodeCoordList(optPath(i+1),:);
        %selA(1) = buf1(1); selA(2)=buf2(1);
        %selB(1) = buf1(2); selB(2)=buf2(2);
        %plot(selB,selA,'k','lineWidth',1.5)
        plot([buf1(2),buf2(2)],[buf1(1),buf2(1)],'k','lineWidth',lineWidth)
    end    

%     %==========================================================================
%     % Plot store tags
%     %==========================================================================    
%     for i=1:length(storeList)
%         scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),'ro',...
%                             'filled','SizeData',40)
%     end
end

lineWidth = lw2;
for k=1:length(routesSolution)
    
    idxCcl = mod(k,length(colorsVect));
    if idxCcl == 0; idxCcl = length(colorsVect); end
    ccl =  colorsVect{idxCcl};
    
    storeList = routesSolution{k};
    %==========================================================================
    % Plot the path from depot to first store
    %==========================================================================
    source = storeCoordMapping(idxDepot);
    dest = storeCoordMapping(storeList(1));
    % get the shortest path coordinates
    optPathPred = shortestPathPredMatrix(idxDepot,:);
    %optPath = constructShortestPath(source,dest, optPathData);
    optPath = constructShortestPathV2(source,dest, optPathPred);
    for i=1:length(optPath)-1 
        buf1 = nodeCoordList(optPath(i),:);
        buf2 = nodeCoordList(optPath(i+1),:);
        %selA(1) = buf1(1); selA(2)=buf2(1);
        %selB(1) = buf1(2); selB(2)=buf2(2);
        %plot(selB,selA,'k','lineWidth',1.5)
        plot([buf1(2),buf2(2)],[buf1(1),buf2(1)],ccl,'lineWidth',lineWidth)
        hold on
    end    

    scatter(storeCoord(storeList(1),2),storeCoord(storeList(1),1),'ro',...
                            'filled','SizeData',40)
    %pause
    %==========================================================================
    % Plot the paths between the stores
    %==========================================================================
    for i=1:length(storeList)-1
        source = storeCoordMapping(storeList(i));
        dest   = storeCoordMapping(storeList(i+1));

        optPathPred = shortestPathPredMatrix(storeList(i),:);
        optPath = constructShortestPathV2(source,dest, optPathPred);

        for j=1:length(optPath)-1 
            buf1 = nodeCoordList(optPath(j),:);
            buf2 = nodeCoordList(optPath(j+1),:);
            %selA(1) = buf1(1); selA(2)=buf2(1);
            %selB(1) = buf1(2); selB(2)=buf2(2);
            %plot(selB,selA,'k','lineWidth',1.5)
            plot([buf1(2),buf2(2)],[buf1(1),buf2(1)],ccl,'lineWidth',lineWidth)
        end 

        scatter(storeCoord(storeList(i+1),2),storeCoord(storeList(i+1),1),'ro',...
                            'filled','SizeData',40)

        %pause
    end

    
    %==========================================================================
    % Plot the path from the last store to the depot
    %==========================================================================
    source = storeCoordMapping(storeList(i+1)); 
    dest   = storeCoordMapping(idxDepot);
    % get the shortest path coordinates
    optPathPred = shortestPathPredMatrix(storeList(i+1),:);
    %optPath = constructShortestPath(source,dest, optPathData);
    optPath = constructShortestPathV2(source,dest, optPathPred);
    for i=1:length(optPath)-1 
        buf1 = nodeCoordList(optPath(i),:);
        buf2 = nodeCoordList(optPath(i+1),:);
        %selA(1) = buf1(1); selA(2)=buf2(1);
        %selB(1) = buf1(2); selB(2)=buf2(2);
        %plot(selB,selA,'k','lineWidth',1.5)
        plot([buf1(2),buf2(2)],[buf1(1),buf2(1)],ccl,'lineWidth',lineWidth)
    end    

%     %==========================================================================
%     % Plot store tags
%     %==========================================================================    
% %     for i=1:length(storeList)
% %         scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),'ro',...
% %                             'filled','SizeData',40)
% %     end
%     for i=1:length(storeList)
%         scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),...
%                     'ko','filled','SizeData',40)
%     end
% 
%     for i=1:length(storeList)
%         scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),...
%                     [ccl,'o'],'filled','SizeData',10)
%     end

end


lineWidth = lw2;
for k=1:length(routesSolution)
    
    idxCcl = mod(k,length(colorsVect));
    if idxCcl == 0; idxCcl = length(colorsVect); end
    ccl =  colorsVect{idxCcl};
    
    storeList = routesSolution{k};

    %==========================================================================
    % Plot store tags
    %==========================================================================    
%     for i=1:length(storeList)
%         scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),'ro',...
%                             'filled','SizeData',40)
%     end
    for i=1:length(storeList)
        scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),...
                    'ko','filled','SizeData',50)
    end

    for i=1:length(storeList)
        scatter(storeCoord(storeList(i),2),storeCoord(storeList(i),1),...
                    [ccl,'o'],'filled','SizeData',10)
    end
end



scatter(storeCoord(noOfStores+1,2),storeCoord(noOfStores+1,1),'ko',...
                        'filled','SizeData',120*1.5) 
                    
plot(storeCoord(noOfStores+1,2),storeCoord(noOfStores+1,1),'wx',...
        'MarkerSize',8,'LineWidth',2)
                    
% scatter(storeCoord(noOfStores+1,2),storeCoord(noOfStores+1,1),'bx',...
%                          'filled','SizeData',10*1.5)   

                     
                                        
                     
if strcmp(map, 'none')
    axis ij
    axis equal
end

hold off

% 
% for k=1:length(storeList)-1
%     
%     dest = storeCoordMapping(storeList(k));
% 
%     %connNodesMatrix = connNodesMatrix2;
%     if isempty(find(connNodesMatrix(source,:)~=0))
%         disp(['the selected destination node is a dead-end'])
%     else
%         optPathData = getShortestPath(source,connNodesMatrix,nodeCoordList); 
%         if isempty(find(connNodesMatrix(dest,:)~=0))
%         %disp(['the selected destination node is a dead-end'])
%         disp(['the selected destination node [',num2str(dest),'] is a dead-end'])
%         else
%             optPath = constructShortestPath(source,dest, optPathData);
%             %imshow(orig)
% %             scatter(nodeCoordList(source,2),nodeCoordList(source,1),'bs',...
% %                 'filled','SizeData',50)
% %             scatter(nodeCoordList(dest,2),nodeCoordList(dest,1),'bs',...
% %                 'filled','SizeData',50)
% 
% 
%             for i=1:length(optPath)-1
%                 buf1 = nodeCoordList(optPath(i),:);
%                 buf2 = nodeCoordList(optPath(i+1),:);
%                 selA(1) = buf1(1); selA(2)=buf2(1);
%                 selB(1) = buf1(2); selB(2)=buf2(2);
%                 plot(selB,selA,'k','lineWidth',1.5)
%             end    
% 
%         end
% 
%     end
%     
% end
% 
%     for i=1:noOfStores
%         scatter(storeCoord(i,2),storeCoord(i,1),'ro',...
%                         'filled','SizeData',40)
%     end
% 
%         scatter(nodeCoordList(source,2),nodeCoordList(source,1),'ko',...
%                         'filled','SizeData',190)
%         scatter(nodeCoordList(source,2),nodeCoordList(source,1),'go',...
%                         'filled','SizeData',80)
%     
% %         scatter(storeCoord(src,2),storeCoord(src,1),'ko',...
% %                         'filled','SizeData',190)
% %         scatter(storeCoord(src,2),storeCoord(src,1),'go',...
% %                         'filled','SizeData',80)
%  
% nodeCoordList(source,:)
