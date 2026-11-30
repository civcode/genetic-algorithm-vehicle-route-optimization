function skel = getRoadSkeleton(img)

%==========================================================================
% Plot the skeleton of the map-image to test the 
% manual enhancement of the road-net
%==========================================================================


%==========================================================================
% load data of map-image
%==========================================================================
% img = imread('test_nodes.bmp');
%==========================================================================
% examples: img = imread('my_map.bmp');
%           img = imread('myFolder\test_nodes.bmp');
%==========================================================================


% params
RGBRoad = [255, 250, 115];
RGBHighway = [235, 230, 80];


% get the image size 
[m,n,depth] = size(img);

% create a mask to work on
mask = zeros(m,n);


% display the image
% figure
% imshow(img)



%==========================================================================
% find roads
%==========================================================================
% find all pixels that are road-color or highway-color
idx = find((img(:,:,1) == RGBRoad(1) | img(:,:,1) == RGBHighway(1)) & ...
          (img(:,:,2) == RGBRoad(2) | img(:,:,2) == RGBHighway(2)) & ...
          (img(:,:,3) == RGBRoad(3) | img(:,:,3) == RGBHighway(3)));

mask(idx) = 255;

% figure
% imshow(mask)


%==========================================================================
% close holes and remove noise
%==========================================================================
% use morphological methods to close holes in the mask
S = bwmorph(mask, 'close');

% define a structuring element for the dilation and erosion
se = strel('disk', 3, 0);

% perform erosion and dilation
% --> remove noise from the image
S =  imdilate(S,se);
S = imerode(S,se);

% figure
% subplot(1,2,1)
% imshow(mask)
% subplot(1,2,2)
% imshow(S)

%==========================================================================
% generate the skeleton of the road-net
%==========================================================================
maskB = im2bw(mask,0.5);

% call the skeleton method
skel = bwmorph(S, 'skel', inf);


% %==========================================================================
% % display the results
% %==========================================================================
% % show the road-net and the skeleton overlayed
% figure
% imshow(bitxor(S,skel))
% 
% % show the skeleton
% figure
% imshow(skel)
       
        


