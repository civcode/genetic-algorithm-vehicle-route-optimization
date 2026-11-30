function [trips,routesSolution,tourDistances,tourDuration] = extractVRP_Solution(n,P,S,T,k1,k2)
%==========================================================================
% Extract VRP solution
%==========================================================================
noOfStores = n;

for i=1:n
    trip{i} = [noOfStores+1];
end
t = 0;
j = n+1;
while i ~= 0
    t = t+1;
    i = P(j);
    for k=i+1:j
        trip{t} = [trip{t},S(k)];
    end
    j = i;
end

% for i=1:t-1
%     routesSolution{i} = trip{i}(2:length(trip{i}));
% end
for i=1:t-1
    routesSolution{i} = trip{i};
end
trips = trip(1:t-1);

for i=1:t-1
    tourDistances(i) = getTruckPathLength(trip{i});
end

for i=1:t-1
    tourDuration(i) = tourDistances(i)*k1 + length(routesSolution{i})*k2;
end


