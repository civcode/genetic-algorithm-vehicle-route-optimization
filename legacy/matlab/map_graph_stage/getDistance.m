function d = getDistance(P1,P2,Q)

% compute the normal distance d from the 
% line given by P1 and P2 to the point Q

% coordinates in row, col

% compute the lenght of the lines
vect = Q-P1;
vect = vect.^2;
a = sqrt(vect(1)+vect(2));

vect = Q-P2;
vect = vect.^2;
b = sqrt(vect(1)+vect(2));

vect = P2-P1;
vect = vect.^2;
c = sqrt(vect(1)+vect(2));

d = sqrt((-2 * a ^ 2 * c ^ 2 + b ^ 4 - 2 * b ^ 2 * a ^ 2 - 2 * b ^ 2 * c ^ 2 + a ^ 4 + c ^ 4)) / c / 0.2e1;
d = abs(d);




