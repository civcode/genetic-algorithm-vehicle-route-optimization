function  [nodeCoordinates,num] = getSkeletonNodePositions(skel)


% compute the postition of the nodes in the skeleton
%==========================================================================


% image size
[m,n,dim] = size(skel);
[row,col] = find(skel == 1);

maskX = zeros(m,n);
maskBW = zeros(m,n);
idx = find(skel == 1);
maskX(idx) = 125;

% take a window of 3x3. if the number of positive pixels is
% higher than 3, then there is a crossing -> copy crossing
% to mask
border = 5;
for i=1:length(row)
    if ( row(i)>border & row(i)<m-border & col(i)>border & col(i)<n-border )
        mask = skel( row(i)-1:row(i)+1, col(i)-1:col(i)+1 );
        if sum(sum(mask))>3
            maskX(row(i),col(i)) = 255;
            maskBW(row(i),col(i)) = 1;
        end            
    end
end
       
        
% figure 
% imshow(maskX)
% colormap jet

% figure
% imagesc(maskX)
% colormap jet
% axis equal

maskMark = zeros(m,n);
maskMark(idx) = 125;
maskBW = im2bw(maskBW, 0.5);

nodeCoord = zeros(m,n);
% label all crossing in the mask and mark the center
% of each crossing to get the node position


% find the centroids of the extracted road-crossings
%==========================================================================
[L,num] = bwlabel(maskBW,4);
markCoord = zeros(num,2);
for i=1:num
    mask = zeros(m,n);
    idx = find(L == i);
    mask(idx) = 1;
    [row,col] = center(mask);
    markCoord(i,:) = [row,col]; 
    maskMark(row,col) = 255;
    nodeCoord(row,col) = 255;
end

nodeCoordinates = markCoord;

% figure 
% imagesc(maskMark)
% colormap jet
% axis equal
    

% figure
% imshow(nodeCoord)













