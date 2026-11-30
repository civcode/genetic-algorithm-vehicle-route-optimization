clear
skel = imread('skeleton.bmp');
nodeCoord = imread('node_coord.bmp');
%nodeCoord = imread('node_coord_small_edit.bmp');
% skel = bitxor(skel,ones(size(skel)));

% skel = imread('skeleton_small.bmp');
% nodeCoord = imread('node_coord_small.bmp');
% 
% nodeCoord = imread('node_coord_small_edit.bmp');

global maskNewNodes

[m,n,dim] = size(skel);


% param
% =========================================================================
showImage = 1;
stepSize = 20;


% pixel values
% =========================================================================
skelCol = 1;
visited = 10;
nodeCol = 25;


% clear borders of the skeleton image
% =========================================================================
mask = zeros(m,n);
width = 10;
mask(width:m-width, width:n-width) = 1;
skel = bitand(skel,mask);



% figure
% imshow(nodeCoord)
% figure
% imshow(skel)

[m,n,dim] = size(skel);


% coordinates of the nodes
% =========================================================================
[row,col] = find(nodeCoord == 255);
nod = [row, col];

% take first node and find the connected roads
% maskSkel = zeros(m,n);
% idx = find(skel == 1);
% maskSkel(idx) = 1;

mask = zeros(m,n);
idx = find(skel == 1);
mask(idx) = 1;
idx = find(nodeCoord == 255);
mask(idx) = 25;


win = 3;    %window size
if showImage == 1
    h = figure;
end

% conn = {};
conn = [];

for i=1:length(nod(:,1))
    roadPoints(i).val = [];
end

counter = 1;
for k=1:length(nod(:,1))
% for k=4
    
%     conn{k} = [];
    pointList = [];
 
    nodM = nod(k,1);    % coordinates of the actual node
    nodN = nod(k,2);

    conn{k} = [nodM, nodN];
    
 
    
    mask(nodM-win:nodM+win, nodN-win:nodN+win) = ...
        skel(nodM-win:nodM+win, nodN-win:nodN+win) * 10;

    % find the outermost road pixels in the window
    buf = zeros(m,n);
    buf(nodM-win:nodM+win, nodN-win:nodN+win) = ...
        skel(nodM-win:nodM+win, nodN-win:nodN+win);
    buf(nodM-win+1:nodM+win-1, nodN-win+1:nodN+win-1) = 0;

    % get coorinates of first pixel of connected roads
    [row,col] = find(buf == 1);
    
    % number of connections for each node
    noOfConnections(k) = length(row);
    
    % save first node in point list
    pointList = [pointList; [nodM,nodN]];
    bufferPointList = pointList;
    
    for i=1:length(row)     % for all connected roads
        
        next = [row(i),col(i)];
        
        % save next point in node list
        pointList = [pointList; next];      

        cnt = 1;
        while true

        %     bufR = mask(row(i)-1:row(i)+1, col(i)-1:col(i)+1)
        
            % buffer a window to find the next pixel of the road
            bufR = mask(next(1)-1:next(1)+1, next(2)-1:next(2)+1);
            % buffer a larger window to find the next node
            bufN = mask(next(1)-2:next(1)+2, next(2)-2:next(2)+2);
            
            if ~isempty(find(bufN == nodeCol))
                % arrived at a node
               [indm,indn] = find(bufN == nodeCol);    % coord in window
               [mNode] = next + [indm-3,indn-3];       % coord in map
               % save second node in point list
               pointList = [pointList; mNode];
               
               disp(['node (',num2str(nodM),', ',num2str(nodN),')', ...
                   ' --> (' ,num2str(mNode(1)),', ',num2str(mNode(2)),')'])
                
               conn{k}= [conn{k}; mNode(1), mNode(2)];
               %conn{k}= mNode;
                
               %save all the nodes of this road-part
               if isempty(roadPoints(k).val)
                   roadPoints(k).val{1} = pointList;
               else 
                   roadPoints(k).val{length(roadPoints(k).val)+1} = pointList;
               end
               %pointList = [];
               %testVector(counter).val = pointList;
               roadVector(counter).val = pointList;
               counter = counter + 1;
               
               pointList = bufferPointList;
               
               break
            end

        %     if ~isempty(find(bufR == nodeCol))
        %         [indm,indn] = find(bufR == nodeCol);
        %         [mNode] = next + [indm-2,indn-2];
        %         disp(['node (',num2str(nodM),', ',num2str(nodN),')', ...
        %            ' --> (' ,num2str(mNode(1)),', ',num2str(mNode(2)),')'])
        %         break
        %     end

            if isempty(find(bufR == skelCol))
                disp(['dead end encountered'])
                
                %pointList = [];
                pointList = bufferPointList;
                break
            end
            [im,in] = find(bufR == skelCol);

            next = next + [im(1)-2,in(1)-2];
            mask(next(1),next(2)) = visited; 
            
            % save next point in node list
            pointList = [pointList; next];  

            if showImage == 1
                if mod(cnt,stepSize) == 0
                    figure(h)
                    imagesc(mask)
                end
            end

            cnt = cnt+1;   
        end
        
        pointList = bufferPointList;

    end

end



test = zeros(m,n);

% figure
% imshow(test)
hold

for i=1:length(conn)
    buf = conn{i}
    for j=2:length(buf(:,1))
        selA(1) = buf(1,1); selA(2)=buf(j,1);
        selB(1) = buf(1,2); selB(2)=buf(j,2);
        %plot(fliplr(buf(1,:)), fliplr(buf(j,:)))
        plot(selB,selA,'r','lineWidth',2)
    end
end


% figure
% hold on
% for i=1:length(conn)
%     buf = conn{i}
%     for j=2:length(buf(:,1))
%         selA(1) = buf(1,1); selA(2)=buf(j,1);
%         selB(1) = buf(1,2); selB(2)=buf(j,2);
%         %plot(fliplr(buf(1,:)), fliplr(buf(j,:)))
%         plot(selB,selA,'r','lineWidth',2)
%     end
% end
% axis ij



for i=1:length(conn)
    conn{i}
end


% structure of roadPoints
% =========================================================================
% roadData.noNodes
% roadData.noConnRoads

roadData.noNodes = length(roadPoints);
for i=1:roadData.noNodes
    noConnRoads = length(roadPoints(i).val);
    roadData.noConnRoads(i) = noConnRoads;
    for j=1:noConnRoads
        roadData.node(i).points{j} = roadPoints(i).val{j};
    end
end
roadData;


% maskNewNodes = zeros(m,n);
% maxDist = 1;
% %for i=1:roadData.noNodes
% for i=1:7
%    
%     for j=1:roadData.noConnRoads(i)-1
%         actPoints = roadData.node(i).points{j};
%         getNewNodePositions(actPoints, maxDist)
%     end
% end
% figure
% imagesc(maskNewNodes+mask)

maskNewNodes = zeros(m,n);
maxNormDist = 1;
minNodeDist = 4;
for i=1:length(roadVector)
    actPoints = roadVector(i).val;
    getNewNodePositions(actPoints, maxNormDist, minNodeDist);
end
figure
imagesc(maskNewNodes+mask)

%imwrite(nodeCoord+uint8(maskNewNodes),'node_coord_small_edit.bmp','bmp');


% maskNewNodes = zeros(m,n);
% k=5;
% for i=1:length(roadData.node(k).points{1})
%     row = roadData.node(k).points{1}(i,1); 
%     col = roadData.node(k).points{1}(i,2); 
%     maskNewNodes(row,col) = 255;
% end
% %figure
% imagesc(maskNewNodes+mask)
%    
% actPoints = roadData.node(7).points{1} 



% maskNewNodes = zeros(m,n);
% k=6;
% for i=1:length(roadVector(k).val)
%     row = roadVector(k).val(i,1); 
%     col = roadVector(k).val(i,2); 
%     maskNewNodes(row,col) = 255;
% end
% %figure
% imagesc(maskNewNodes+mask)


        
% maskNewNodes = zeros(m,n);
% actPoints = roadData.node(7).points{1};
% maxDist = 1;
% getNewNodePositions(actPoints, maxDist);
% 
% figure
% imagesc(maskNewNodes+mask)



% figure
% vec1 = roadPoints(4).val{1};
% scatter(vec1(:,2),vec1(:,1))
% axis([1 m 1 n])
% axis ij
% 
% 
% P1 = vec1(1,:)
% len = length(vec1(:,1))
% P2 = vec1(len,:)
% 
% % find best position for new node to fit in
% for i=1:len
%     dist(i)=getDistance(P1,P2,vec1(i,:));
% end
% [C,I]=max(dist)
% 
% newNode = vec1(I,:)
% 
% nodeCoord(newNode(1), newNode(2)) = 255;
% % 
% figure
% plot(dist)
% 
% [C,I]=max(dist)
% 
% 
% roadPoints(2).val{1}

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
% 
% 
% 
% % figure
% % imagesc(buf)
% % axis equal
% % 
% % 
% % 
% % 
% % figure
% % imagesc(mask)
% % axis equal
% % 
% % 




















