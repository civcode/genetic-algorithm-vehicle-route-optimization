
noRows = 32;
noCols = 32;
mat = zeros(noRows,noCols);
for i=0:32^2-1    
    %row=mod(i,noCols);
    row=floor(i/(noCols));
    %row=floor((i+1)/(noRows+1));
    col=mod(i,noCols);
    idx = col*noRows+row
    %idx = col+noCols*row
    mat(i+1) = i;
end
    
    