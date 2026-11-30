function [tour,tourDistance]  = two_opt_search(tour,tourDistance, noOfCities, neighboursToCheck)

global increasingDistMatrix
global increasingDistIdxMatrix
global shortestPathMatrix
%noOfCities = length(shortestPathMatrix(:,1));


% for i=1:noOfCities
%     [B,IX] = sort(shortestPathMatrix(:,i));
%     increasingDistMatrix(i,:) = B(2:noOfCities);
%     increasingDistIdxMatrix(i,:) = IX(2:noOfCities);
% end
% tour = dataTSP.optimalPath;
% % 
% tic
%tour = fliplr(tour)
%neighboursToCheck = 5;

%tourDistance = getTruckPathLength2(tour);

%lastDist = tourDistance;
%currentDist = tourDistance-1;
bufDist = tourDistance+1;
flipFlag = 0;
counter = 0;

while tourDistance < bufDist  | flipFlag == 0;
    
    if tourDistance >= bufDist & flipFlag == 0;
        %disp(['now flipping'])
        tour = fliplr(tour);
        flipFlag = 1;
    end
    
    bufDist = tourDistance;
    for i=1:noOfCities-1
        % get edge
        t1 = i;     %index in tour
        t2 = i+1;

        % get candidate for t3
        neighbourDist = increasingDistMatrix(tour(t2),1:neighboursToCheck) ;   
        neighbourCities = increasingDistIdxMatrix(tour(t2),1:neighboursToCheck);
        dist = shortestPathMatrix(tour(t1),tour(t2));
        cnt = 1;
        while cnt <= neighboursToCheck & neighbourDist(cnt) < dist 
            buf = tour;
            t4City = neighbourCities(cnt);
            t4 = find(tour == t4City);
            t3 = t4+1;
            if t3<=noOfCities            
                % rearrange tour
                % (t1, t2), (t4, t3) --> (t1, t4), (t2, t3)     % indices in tour
                % ... translate to cities
                buf(t1:t2) = [tour(t1),tour(t4)];
                buf(t4:t3) = [tour(t2),tour(t3)];
                %plotTSP_LOS(buf) 
                % evaluate tour distance
                currentDist = getTruckPathLength(buf);
                %pause
                if currentDist < tourDistance
                    % swap is successfull
                    tour = buf;
                    tourDistance = currentDist;
                    flipFlag = 0;
                    break
                end
            end
            cnt = cnt + 1;
        end
    end
    counter = counter + 1;
%     turn = 1
%     plotTSP_LOS(tour) 
    
end
% toc
% tourDistance
% counter    
% %plotTSP_LOS(buf) 
% plotTSP_LOS(tour) 
% %plotTSP_LOS(dataTSP.optimalPath)    
