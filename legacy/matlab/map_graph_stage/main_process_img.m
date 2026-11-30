clear

% load saved data
load color_range.mat;

img = imread('map.bmp');
% img = imread('test-photoshop.bmp');
% img = imread('test-photoshop-road.bmp');
%img = imread('map.bmp');

% image size
[m,n,depth] = size(img);

% figure
% imshow(img)

% extract 7-eleven tags
%==========================================================================
% red circles marking 7-eleven stores
% isolate corresponding color in each layer
mask = zeros(m,n);

idx = find(img(:,:,1) >= colorRange.Rmin & img(:,:,1) <= colorRange.Rmax & ...
           img(:,:,2) >= colorRange.Gmin & img(:,:,2) <= colorRange.Gmax & ...
           img(:,:,3) >= colorRange.Bmin & img(:,:,3) <= colorRange.Bmax);

mask(idx) = 255;

% figure
% imshow(mask)

% morphological operations to remove noise
%==========================================================================
se = strel('disk', 1, 0);
erodeImg = imerode(mask,se);
dilateImg = imdilate(erodeImg,se);

figure
imshow(dilateImg)


% compute centroid of each tag
%==========================================================================
[L,num] = bwlabel(dilateImg,4);
tagCoord = zeros(num,2);
for i=1:num
    maskTag = zeros(m,n);
    idx = find(L == i);
    maskTag(idx) = 1;
    [row,col] = center(maskTag);
    tagCoord(i,:) = [row,col]; 
end


% figure
% hold
% for i=1:num
%     scatter(tagCoord(i,2),tagCoord(i,1))
% end
% axis ij




% % copy the locations to the original map
% idx = find(dilateImg == 255);
% col = [87, 97, 172];
% %col = [121, 179, 225];
% 
% for i=1:3
%     buffer = img(:,:,i); 
%     buffer(idx) = col(i); 
%     img(:,:,i) = buffer;
% end
% 
% figure
% imshow(img)
% 






