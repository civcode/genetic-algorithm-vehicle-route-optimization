
%dat = round(shortestPathMatrix);
dat = storeCoord

fid = fopen('storeCoord.txt', 'w');

%count = fwrite(fid, shortestPathMatrix, 'integer*4')
for i=1:length(dat(:,1))
    
    for j=1:length(dat(1,:))
        fprintf(fid, '%d ', dat(i,j));
    end
    fprintf(fid, '\n', 1);
end
    

fclose(fid);