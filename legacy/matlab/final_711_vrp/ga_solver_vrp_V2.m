function data = ga_solver_vrp_V2(p, param, benchmarkData, shortestPathMatrix,optimalPath)
%==========================================================================
% Homework 4 - Application of Artificial Intelligence in Engineering
% April 8th, 2009
% Christian Ivancsits
% M9715806
%==========================================================================
%
% Genetic Algorithm for the optimization of a two dimensional objective
% function. 
%
% Chromosome
% The cromosome is represented by a binary number.
%
% Tuning Parameters:    -Population Size
%                       -Crossover Rate
%                       -Mutation Rate
%                       -Number of Generations
%                       -Free Ticket Rate
%                       -Periodicity of Parameter alternation
%                           -Mutation Rate Delta
%                           -Free Ticket Rate High
%  
%==========================================================================


%==========================================================================
% Load the Problem Parameters
%==========================================================================
% The function 'problemParameters' returns the problem parameters.
% Function Parameters:  -['f1', 'f2, ... , 'f5']    ... test cases
%                       -'schaffer'                 ... Schaffer's function
%==========================================================================
%p = problemParameters('f5');

% plot the objective function
% param.plotFunction = 0;
% param.plotResults = 1;
% p.noOfStoresToVisit = 10;
% p.storeToVisitIndexList = [1 2 3 4 5 6 7 8 9 10]
p.sumIdxStoreToVisit = sum(p.storeToVisitIndexList);
p.noOfStoresToVisit = length(p.storeToVisitIndexList);

% if param.plotFunction == 1
%     h1 = figure(1);
%     plotObjectFunction(p, h1)
% end
% 
% if param.plotResults ==1
%     h2 = figure(3);
% end
%==========================================================================
% Tuning Parameters of the Algorithm
%==========================================================================
% p.population = 20;
% p.crossoverRate = 0.8;
% p.mutationRateInit = 0.025; 
% p.mutationDelta = 0.01;
% 
% p.periodAlt = 5;
% p.generations =50;
% 
% p.ticketRateInit = 0.1;
% p.ticketRateHigh = 0.2;

% if p.periodAlt == 0
%     p.periodAlt = p.generations;
% end
p.mutationProbSwap = p.mutationProbSwapInit;
p.ticketRate = p.ticketRateInit;

% if p.setSeedFlag == 1
%     rand('seed', p.seed);
% end
%==========================================================================

%==========================================================================
% Init Cromosome
%==========================================================================
% Generate random number and convert to binary space

%p.mutationProb = p.mutationProbInit;    % initial mutation probability   

% % generate a vector of random numbers and scale it to the parameter range
% decimal.x = p.range(1)*rand(p.population,1)+p.xMinMax(1);
% decimal.y = p.range(2)*rand(p.population,1)+p.yMinMax(1);
% 
% binary.x = decimal2binary(decimal.x, p.xMinMax, p.precision);
% binary.y = decimal2binary(decimal.y, p.yMinMax, p.precision);

% generate chromosome
%p.noOfStoresToVisit = 10

% generate a random vector and sort it in ascending order
% the index of the random number in the new array is the chosen store 
for i=1:p.population
    if i==1
        p.chrom(i).data = optimalPath.optimalPath;        
%     elseif i<p.population/3 & i<=length(optimalPath.finalChrom) 
    elseif i<p.population+1 & i<=length(optimalPath.finalChrom) 
        p.chrom(i).data = optimalPath.finalChrom(i).data;
    else        
        [B,IX] = sort(rand(p.noOfStoresToVisit,1));
        %p.chrom(i).data = p.storeToVisitIndexList(IX);
        p.chrom(i).data = IX;
    end

end
%p.chrom(i).data = optimalPath;
%p.chrom = optimalPath.finalChrom;


%==========================================================================
% Evaluate Objective Function
%==========================================================================
%objVal = getObjVal(p, p.objFunc);
noOfStores = p.noOfStoresToVisit-1;
objVal = zeros(p.population,1);
for k=1:p.population
    % map chromosome index to store index
    storeIdx = p.storeToVisitIndexList(p.chrom(k).data);

    %======================================================================
    % Splitting Algrithm
    %======================================================================
    n = noOfStores;
    qVect = benchmarkData.demandData(2:noOfStores+1);    % depot position is at index 1
%     notDepIdx = find(storeIdx ~= noOfStores+1);
%     depIdx = find(storeIdx == noOfStores+1);
%     
%     S = [storeIdx(depIdx),storeIdx(notDepIdx)];%[data.optimalPath(n+1),data.optimalPath(1:n)];
%         % S ... TSP solution starting from the depot at index 1
    W = benchmarkData.capacity;
    
    cumCost = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
    
    
%     % set up shortest path-cost vector
%     V = 1e100 * ones(n+1,1); 
%     V(1) = 0;
% 
%     % set up shortest path-cost vector
%     P = zeros(n+1,1);
% 
%     for i=2:n+1
%         loadVal = 0;
%         cost = 0;
%         j = i;
%         while j<=n+1 & loadVal<W
%             loadVal = loadVal + q(S(j));
%             if i==j
%                 %travelCost
%                 cost = 2*shortestPathMatrix(n+1,S(j));
%             else
%                 travelCostPred = shortestPathMatrix(n+1,S(j-1));
%                 travelCostArc = shortestPathMatrix(S(j-1),S(j));
%                 travelCostDepot = shortestPathMatrix(n+1,S(j));
%                 cost = cost - travelCostPred + travelCostArc + travelCostDepot;
%             end
%             %loadVal
%             if loadVal <= W 
%                 if V(i-1) + cost < V(j)
%                     V(j) = V(i-1) + cost;
%                     P(j) = i-1;
%                 end
%                 j = j+1;
%             end
%         end
%     end
    
    objVal(k) = cumCost;
end


% set up vectors for plotting the results later
minObjVal = zeros(p.generations,1);
maxObjVal = zeros(p.generations,1);
meanObjVal = zeros(p.generations,1);
objValChangedFlag = zeros(p.generations,1);


mutationRate = zeros(p.generations,1);
bestParamOfGen = zeros(p.generations,2);    % best pair (x,y) in generation

%tic
%==========================================================================
% Main Loop of the Genetic Algorihm
%==========================================================================
for q=1:p.generations
    
    % keep chromosome of best solution
    if strcmp(p.objective, 'minimize')
        idx = find(objVal==min(objVal));      
        bufChrom = p.chrom(idx(1));
%         bestParamOfGen(q,:) = ...
%                [binary2decimal(bufChrom.bin{1}, p.xMinMax, p.precision),...
%                 binary2decimal(bufChrom.bin{2}, p.xMinMax, p.precision)];
    else
        if strcmp(p.objective, 'maximize')
            idx = find(objVal==max(objVal));
            bufChrom = p.chrom(idx(1));
%             bestParamOfGen(q,:) = ...
%                    [binary2decimal(bufChrom.bin{1}, p.xMinMax, p.precision),...
%                     binary2decimal(bufChrom.bin{2}, p.xMinMax, p.precision)];
        end
    end
    
    

    % save values for plotting later
    minObjVal(q) = min(objVal);
    maxObjVal(q) = max(objVal);
    meanObjVal(q) = mean(objVal);
%    mutationRate(q) = p.mutationProb;

    %======================================================================
    % Set up the Selection of the Parents
    %======================================================================
    % The parents are selected according to the 'Roulette wheel' method.
    % The individual and cummulative probability for each chromosome are
    % computed like derived in the lecture slides.
    % For the evaluation of a minimization problem the individual prob. is
    % "inverted" and normalized
    
    if strcmp(p.objective, 'minimize')
        buf = objVal./sum(objVal);  % individual prob. for each chromosome
        %prob = max(buf)-(buf); 
        prob = buf.^(-1);           % "inverse" of the individual prob.
        prob = prob/sum(prob);      % normalize
    else
        if strcmp(p.objective, 'maximize')
            prob = objVal./sum(objVal);
        end
    end
    
    % compute accumulative probability
    accProb = zeros(p.population,1);
    accProb(1) = prob(1);
    for i=2:p.population
        accProb(i) = accProb(i-1)+prob(i);
    end


    %======================================================================
    % Select the Parents
    %======================================================================
    crossProb = rand(p.population,1);   % vector of cross-over probabilies
    idxCross = find(crossProb<=p.crossoverRate);     
        % select parents for cross-over
        % indices in the p.chrom vector that are selected
        % as the parentes and which will be replaced 
        % by the children

    if mod(length(idxCross),2) == 1         
        % if number of parents is odd, delete last parent to make the 
        % number of parents even
        idxCross = idxCross(1:length(idxCross)-1);
    end

    r = rand(length(idxCross),1);
    for i=1:length(idxCross)   
        idxCross(i) = min(find(accProb>=r(i)));
    %     idx = min(find(accProb>=r(i)));
    %     idxCross(i) = idx;
    %     p.parents(k).bin = p.chrom(idx).bin;
    %     k=k+1;
    end

    %======================================================================
    % Perform the Cross-Over
    %======================================================================
    % variable x - one point crossover
%     XPnt = [ceil(rand(length(idxCross)/2,1)*(p.noOfBits(1)-1)),...
%                 ceil(rand(length(idxCross)/2,1)*(p.noOfBits(2)-1))];
%     p.noOfStoresToVisit-1
%     ceil(1+rand(length(idxCross)/2,1)*(p.noOfStoresToVisit-2))
%     [B,IX] = sort(rand(length(idxCross)/2,1))
    %XPnt = ceil(1+rand(length(idxCross)/2,1)*(p.noOfStoresToVisit-2));
        % number of points is half the number of parents
        % range of the points is 1 to (noOfBits-1)
    XO = ceil(1+rand(length(idxCross)/2,2)*(p.noOfStoresToVisit-2));    
        
    k=1;
    for i=1:2:length(idxCross)
        parent1 = p.chrom(idxCross(i)).data;
        parent2 = p.chrom(idxCross(i+1)).data;
        
        % Crossover
        %==============================================================
        pos = sort(XO(k,:));
        child1 = zeros(p.noOfStoresToVisit,1);      
        child1(pos(1):pos(2)) = parent2(pos(1):pos(2));        
        child2 = zeros(p.noOfStoresToVisit,1);
        child2(pos(1):pos(2)) = parent1(pos(1):pos(2));  
        
        buf1 = zeros(p.noOfStoresToVisit-(pos(2)-pos(1)+1),1);
        cnt = 1;
        for j=pos(2)+1:p.noOfStoresToVisit
            if isempty(find(child1 == parent1(j)))
                buf1(cnt) = parent1(j);
                cnt = cnt+1;
            end
        end
        for j=1:pos(2)
            if isempty(find(child1 == parent1(j)))
                buf1(cnt) = parent1(j);
                cnt = cnt+1;
            end
        end 
        idx = pos(2)+1:p.noOfStoresToVisit;
        child1(idx) = buf1(1:length(idx));
        child1(1:pos(1)-1) = buf1(length(idx)+1:length(buf1));
        
                
        buf1 = zeros(p.noOfStoresToVisit-(pos(2)-pos(1)+1),1);
        cnt = 1;
        for j=pos(2)+1:p.noOfStoresToVisit
            if isempty(find(child2 == parent2(j)))
                buf1(cnt) = parent2(j);
                cnt = cnt+1;
            end
        end
        for j=1:pos(2)
            if isempty(find(child2 == parent2(j)))
                buf1(cnt) = parent2(j);
                cnt = cnt+1;
            end
        end 
        idx = pos(2)+1:p.noOfStoresToVisit;
        child2(idx) = buf1(1:length(idx));
        child2(1:pos(1)-1) = buf1(length(idx)+1:length(buf1));
         
       
        
        

%         % cross-over 
%         child1 = [parent1(1:XPnt(k,1)); parent2(XPnt(k,1)+1:p.noOfStoresToVisit)];
% %         child1 = {[parent1{1}(1:XPnt(k,1)), parent2{1}(XPnt(k,1)+1:p.noOfBits(1))];...
% %                   [parent1{2}(1:XPnt(k,2)), parent2{2}(XPnt(k,2)+1:p.noOfBits(2))]};
%         child2 = [parent2(1:XPnt(k,1)); parent1(XPnt(k,1)+1:p.noOfStoresToVisit)];
% %         child2 = {[parent2{1}(1:XPnt(k,1)), parent1{1}(XPnt(k,1)+1:p.noOfBits(1))];...
% %                   [parent2{2}(1:XPnt(k,1)), parent1{2}(XPnt(k,1)+1:p.noOfBits(2))]}; 
        
%         % check for nodes that are visited more that one time
%         %==============================================================
%         %if sum(child1) ~= p.sumIdxStoreToVisit  % some nodes appear often
%             % find missing stores
%             check = zeros(p.noOfStoresToVisit,1);
%             check(child1) = 1;
%             idxMissingStore = find(check == 0);
%             
%             % find multiple store
%             [B,IX] = sort(child1);
%             buf = find((B-[B(2:p.noOfStoresToVisit);0]) == 0);
%             posMultipleStore = IX(buf);
%             %idxMultipleStore = B(posMultipleStore);
%             %posMultipleStore = 
%             for j=1:length(idxMissingStore)
%                 child1(posMultipleStore(j)) = idxMissingStore(j);
%             end
%             
%         %end
%         
%         %if sum(child2) ~= p.sumIdxStoreToVisit  % some nodes appear often
%             % find missing stores
%             check = zeros(p.noOfStoresToVisit,1);
%             check(child2) = 1;
%             idxMissingStore = find(check == 0);
%             
%             % find multiple store
%             [B,IX] = sort(child2);
%             buf = find((B-[B(2:p.noOfStoresToVisit);0]) == 0);
%             posMultipleStore = IX(buf);
%             %idxMultipleStore = B(posMultipleStore);
%             %posMultipleStore = 
%             for j=1:length(idxMissingStore)
%                 child2(posMultipleStore(j)) = idxMissingStore(j);
%             end
%         %end
         
        if length(find(sort(child1)-(1:length(child1))'==0)) ~= length(child1)
                disp(['error - multiple stores'])
        end
        if length(find(sort(child2)-(1:length(child2))'==0)) ~= length(child2)
                disp(['error - multiple stores'])
        end
         
        % evaluate fitness of parent and child
        %==============================================================      
        %storeIdx = p.storeToVisitIndexList(parent1)
        %======================================================================
        % Splitting Algrithm
        %======================================================================        
        %n = noOfStores;
        %q = benchmarkData.demandData(2:noOfStores+1);    % depot position is at index 1
        storeIdx = p.storeToVisitIndexList(parent1);
        objParent1 = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
        storeIdx = p.storeToVisitIndexList(parent2);
        objParent2 = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
        
        
        %objVal(idxCross(i))
        %objVal(idxCross(i+1))
        
        
        storeIdx = p.storeToVisitIndexList(child1);
        objChild1 = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
        storeIdx = p.storeToVisitIndexList(child2);
        objChild2 = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
        
%         objParent1 = getTruckPathLength(p.storeToVisitIndexList(parent1));
%         objParent2 = getTruckPathLength(p.storeToVisitIndexList(parent2));
%         objChild1  = getTruckPathLength(p.storeToVisitIndexList(child1));
%         objChild2  = getTruckPathLength(p.storeToVisitIndexList(child2)); 
        

        % Replace parent by child in the population if the fitness of
        % the child is better.  
        %==================================================================
        if strcmp(p.objective, 'minimize') 
                setPosOne = false;
                if objChild1<min(objParent1,objParent2) | rand<=p.ticketRate
                    if objParent1<objParent2
                        p.chrom(idxCross(i+1)).data = child1;
                        objVal(idxCross(i+1)) = objChild1;
                    else
                        p.chrom(idxCross(i)).data = child1;
                        objVal(idxCross(i)) = objChild1;
                        setPosOne = true;
                    end                  
                end

                if objChild2<min(objParent1,objParent2) | rand<=p.ticketRate
                    if setPosOne == true
                        p.chrom(idxCross(i+1)).data = child2;
                        objVal(idxCross(i+1)) = objChild2;
                    else
                        p.chrom(idxCross(i)).data = child2;
                        objVal(idxCross(i)) = objChild2;
                    end
                        
                end

        end

%         if strcmp(p.objective, 'maximize')  
%                 setPosOne = false;    
%                 if objChild1>max(objParent1,objParent2) | rand<=p.ticketRate
%                     if objParent1>objParent2
%                         p.chrom(idxCross(i+1)).data = child1;
%                     else
%                         p.chrom(idxCross(i)).data = child1;
%                         setPosOne = true;
%                     end                
%                 end 
%                 
%                 if objChild2>max(objParent1,objParent2) | rand<=p.ticketRate
%                     if setPosOne == true
%                         p.chrom(idxCross(i+1)).data = child2;
%                     else
%                         p.chrom(idxCross(i)).data = child2;
%                     end
%                 end
% 
%         end

        k=k+1;
    end    

    %======================================================================
    % Mutation of the Chromosome
    %======================================================================
    for i=1:p.population
        %mutProb.x = rand(p.noOfBits(1),1);
        %mutProb.y = rand(p.noOfBits(2),1);
        
        % Swap the position of two stores
        %==================================================================
        
        
        if p.mutationSwap == 1
            mutProb = rand(p.noOfStoresToVisit,1);
            idx = find(mutProb <= p.mutationProbSwap);
            if ~isempty(idx)
                %noOfMutations = length(idx);              
                %val = p.chrom(i).data(idx);
                idxSwap = ceil(1+rand(length(idx),1)*(p.noOfStoresToVisit-1));
                for j=1:length(idx) 
                    val1 = p.chrom(i).data(idx(j));
                    val2 = p.chrom(i).data(idxSwap(j));
                    p.chrom(i).data(idx(j))     = val2;
                    p.chrom(i).data(idxSwap(j)) = val1;
                end
                
                % map chromosome index to store index
                storeIdx = p.storeToVisitIndexList(p.chrom(i).data);
                cumCost = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
                objVal(i) = cumCost;

            end
            
        end
        
        % Inversion
        %================================================================== 
        if p.mutationInversion == 1
            mutProb = rand;
            %idx = find(mutProb <= p.mutationProbInversion);
            if mutProb <= p.mutationProbInversion
                idx = sort(ceil(rand(2,1)*(p.noOfStoresToVisit)));               
                p.chrom(i).data(idx(1):idx(2)) = ...
                    flipud(p.chrom(i).data(idx(1):idx(2)));
                %disp(['inv'])
                 % map chromosome index to store index
                storeIdx = p.storeToVisitIndexList(p.chrom(i).data);
                cumCost = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
                objVal(i) = cumCost;
               
            end           
        end
        
        
        
%          % Mutation Algorithm Version 1
%         %==================================================================
%         if strcmp(p.mutationAlgorithm, 'standard')
%             % switch the value of each bit accroding to the mutation
%             % probability
%             idx = find(mutProb.x <= p.mutationProb);
%             if ~isempty(idx)
%                 val = p.chrom(i).bin{1};
%                 for i=1:length(idx)         
%                     if val(idx(i))=='0'
%                         val(idx(i)) = '1';
%                     else
%                         val(idx(i)) = '0';
%                     end
%                 end
%                 p.chrom(i).bin{1} = val;
%             end
% 
%             % switch the value of each bit accroding to the mutation
%             % probability
%             idx = find(mutProb.y <= p.mutationProb);
%             if ~isempty(idx)
%                 val = p.chrom(i).bin{2};
%                 for i=1:length(idx)         
%                     if val(idx(i))=='0'
%                         val(idx(i)) = '1';
%                     else
%                         val(idx(i)) = '0';
%                     end
%                 end
%                 p.chrom(i).bin{2} = val;
%             end
%         end
        
       
        
%         % Mutation Algorithm Version 2
%         %==================================================================
%         if strcmp(p.mutationAlgorithm, 'special')
%             idx = find(mutProb.x <= p.mutationProb);
%             if rand<=0.5
%                 if ~isempty(idx)
%                     val = p.chrom(i).bin{1};
%                     if val(idx)=='1'
%                         val(idx) = '0';
%                     else
%                         val(idx) = '1';
%                     end
%                     p.chrom(i).bin{1} = val;
%                 end
%             else
%                 if ~isempty(idx)
%                     val = p.chrom(i).bin{1};
%                     if val(idx)=='0'
%                         val(idx) = '1';
%                     else
%                         val(idx) = '0';
%                     end
%                     p.chrom(i).bin{1} = val;
%                 end           
%             end
% 
%             idx = find(mutProb.y <= p.mutationProb);
%             if rand<=0.5
%                 if ~isempty(idx)
%                     val = p.chrom(i).bin{2};
%                     if val(idx)=='1'
%                         val(idx) = '0';
%                     else
%                         val(idx) = '1';
%                     end
%                     p.chrom(i).bin{2} = val;
%                 end
%             else
%                 if ~isempty(idx)
%                     val = p.chrom(i).bin{2};
%                     if val(idx)=='0'
%                         val(idx) = '1';
%                     else
%                         val(idx) = '0';
%                     end
%                     p.chrom(i).bin{2} = val;
%                 end 
%             end
%         end
%         
        
%         % Mutation Algorithm Version 1
%         %==================================================================
%         if strcmp(p.mutationAlgorithm, 'standard')
%             % switch the value of each bit accroding to the mutation
%             % probability
%             idx = find(mutProb.x <= p.mutationProb);
%             if ~isempty(idx)
%                 val = p.chrom(i).bin{1};
%                 for i=1:length(idx)         
%                     if val(idx(i))=='0'
%                         val(idx(i)) = '1';
%                     else
%                         val(idx(i)) = '0';
%                     end
%                 end
%                 p.chrom(i).bin{1} = val;
%             end
% 
%             % switch the value of each bit accroding to the mutation
%             % probability
%             idx = find(mutProb.y <= p.mutationProb);
%             if ~isempty(idx)
%                 val = p.chrom(i).bin{2};
%                 for i=1:length(idx)         
%                     if val(idx(i))=='0'
%                         val(idx(i)) = '1';
%                     else
%                         val(idx(i)) = '0';
%                     end
%                 end
%                 p.chrom(i).bin{2} = val;
%             end
%         end
%         
        
        
        
    end
    %======================================================================

    
    %======================================================================
    % Evaluate the objective function and replce the worst individual with 
    % the chromosome of the fitttest individual of the last generation
    %======================================================================
%     for i=1:p.population
%         % map chromosome index to store index
%         storeIdx = p.storeToVisitIndexList(p.chrom(i).data);
%         cumCost = splittingAlgorithm(n,qVect,storeIdx,W,shortestPathMatrix);
%         objVal(i) = cumCost;
%         %objVal(i) = getTruckPathLength(p.storeToVisitIndexList(p.chrom(i).data));
%     end
   
    
    if strcmp(p.objective, 'minimize') 
        idxWorst = find(objVal==max(objVal));
        p.chrom(idxWorst(1)) = bufChrom;
        objVal(idxWorst(1)) = minObjVal(q);
    end
    if strcmp(p.objective, 'maximize') 
        idxWorst = find(objVal==min(objVal));
        p.chrom(idxWorst(1)) = bufChrom;
        objVal(idxWorst(1)) = maxObjVal(q);
    end

    if strcmp(p.objective, 'minimize')
        p.idxFittest = find(objVal == min(objVal));
    end
    if strcmp(p.objective, 'maximize') 
        p.idxFittest = find(objVal == max(objVal));
    end
    
   if q > 1
        if minObjVal(q-1) ~= minObjVal(q)
            % objective value changed
            objValChangedFlag(q) = 1;
        end
    end

   
    %======================================================================
    % Increase of Mutation Rate 
    %======================================================================
    % If there is no improvement in the best objective value over a 
    % period of generations, then the mutation rate is increased.
    % If there happens to be a fitter individual after the increase,
    % the mutation rate is set back to the initial value
    
%     if mod(q,p.periodAlt) == 0
%         if strcmp(p.objective, 'minimize')  
%             if sum(minObjVal(q-(p.periodAlt-1):q)) == p.periodAlt*minObjVal(q)
%                 p.mutationProb = p.mutationProb + p.mutationDelta;
%                 p.ticketRate = p.ticketRateHigh;
%                 p.mutationProbSwap = p.mutationProbSwap + p.mutationProbSwapDelta;
%             end
%         end
%         if strcmp(p.objective, 'maximize')  
%             if sum(maxObjVal(q-(p.periodAlt-1):q)) == p.periodAlt*maxObjVal(q)
%                 p.mutationProb = p.mutationProb + p.mutationDelta;
%                 p.ticketRate = p.ticketRateHigh;
%             end
%         end   
%     end
% 
%     if q>p.periodAlt
%         if strcmp(p.objective, 'minimize')  
%             if minObjVal(q-1)>minObjVal(q)
%                 p.mutationProb = p.mutationProbInit;
%                 p.ticketRate = p.ticketRateInit;
%                 p.mutationProbSwap = p.mutationProbSwapInit;
%             end
%         end
%         if strcmp(p.objective, 'maximize')  
%             if maxObjVal(q-1)<maxObjVal(q)
%                 p.mutationProb = p.mutationProbInit;
%                 p.ticketRate = p.ticketRateInit;
%             end
%         end
%     end
    %======================================================================

end     % end main loop
%==========================================================================
%==========================================================================



% %==========================================================================
% % Plot Results
% %==========================================================================
% if param.plotResults == 1
%     figure(h2)
% 
%     % Objective Value VS Generation
%     subplot(4,1,1:3)
%     if p.objective == 'minimize'
%         plot(1:p.generations,minObjVal,...
%              1:p.generations,meanObjVal,'-.','LineWidth',2), grid
%         legend('record', 'mean',1)
% 
%     else
%         if p.objective == 'maximize'
%         plot(1:p.generations,maxObjVal,...
%              1:p.generations,meanObjVal,'-.','LineWidth',2), grid
%          legend('record', 'mean',4)
%         end
%     end
%     title([p.objFuncName,' - Objective: ''',p.objective,''''])
%     %xLabel('Generation')
%     yLabel('Objective Value')
%     if p.setAxisFlag == 1
%         axis(p.axisLimit)
%     else 
%         axis auto
%     end
%     %axis([0 p.generations 0 4e4 ])
% 
%     % Mutation Rate VS Generation
%     subplot(4,1,4)
%     plot(mutationRate); grid
%     % xLabel('Generation')
%     yLabel('Mut. Rate')
%     %legend('mut. rate', 2)
% 
% 
% %     % Optimal Value VS Generation
% %     subplot(5,1,5)
% %     plot(1:p.generations, bestParamOfGen(:,1),...
% %          1:p.generations, bestParamOfGen(:,2),'-.','LineWidth',2), grid
% %     xLabel('Generation')
% %     yLabel('Opt. Values')
% %     legend('x', 'y',-1)
% end
% %==========================================================================



% Parameters for the Performace Evaluation
%==========================================================================
% val_x = binary2decimal(p.chrom(p.idxFittest(1)).bin{1}, p.xMinMax, p.precision);
% val_y = binary2decimal(p.chrom(p.idxFittest(1)).bin{2}, p.yMinMax, p.precision);
idx = p.chrom(p.idxFittest(1)).data;

data.historyOpt = minObjVal;
data.historyMean = meanObjVal;
data.optimalPath   = p.storeToVisitIndexList(idx);
data.optPathLength = objVal(p.idxFittest(1));

data.finalChrom = p.chrom;
data.objValChangedFlag = objValChangedFlag;

%data.optSolution = p.objFunc(val_x,val_y);
%data.optVal = [val_x, val_y];

% % compute error
% data.objError = data.optSolution - p.solution.obj;
% data.paramError = data.optVal - p.solution.val;
% 
% data.paramErrorPercent = abs(data.paramError./p.solution.val);
% %error = data.paramError
% %toc
% 
% % Determin the Number of Generations until Convergence
% %==========================================================================
% if p.objective == 'minimize'
%     buf = find(minObjVal == min(minObjVal)); 
%     data.noOfGenToConv = buf(1);
% end
% if p.objective == 'maximize'
%     buf = find(maxObjVal == max(maxObjVal));
%     data.noOfGenToConv = buf(1);
% end

% function cumCost = splittingAlgorithm(n,q,storeIdx,W,shortestPathMatrix)
% 
%     %======================================================================
%     % Splitting Algrithm
%     %======================================================================
% %     n = noOfStores;
% %     q = benchmarkData.demandData(2:noOfStores+1);    % depot position is at index 1
% %     notDepIdx = find(storeIdx ~= noOfStores+1);
% %     depIdx = find(storeIdx == noOfStores+1);
% %     
% %     S = [storeIdx(depIdx),storeIdx(notDepIdx)];%[data.optimalPath(n+1),data.optimalPath(1:n)];
% %         % S ... TSP solution starting from the depot at index 1
% %     W = benchmarkData.capacity;
%      notDepIdx = find(storeIdx ~= n+1);
%      depIdx = find(storeIdx == n+1);
% 
%      S = [storeIdx(depIdx),storeIdx(notDepIdx)];%[data.optimalPath(n+1),data.optimalPath(1:n)];
% 
% 
% 
%     % set up shortest path-cost vector
%     V = 1e100 * ones(n+1,1); 
%     V(1) = 0;
% 
%     % set up shortest path-cost vector
%     P = zeros(n+1,1);
% 
%     for i=2:n+1
%         loadVal = 0;
%         cost = 0;
%         j = i;
%         while j<=n+1 & loadVal<W
%             loadVal = loadVal + q(S(j));
%             if i==j
%                 %travelCost
%                 cost = 2*shortestPathMatrix(n+1,S(j));
%             else
%                 travelCostPred = shortestPathMatrix(n+1,S(j-1));
%                 travelCostArc = shortestPathMatrix(S(j-1),S(j));
%                 travelCostDepot = shortestPathMatrix(n+1,S(j));
%                 cost = cost - travelCostPred + travelCostArc +...
%                                                         travelCostDepot;
%             end
%             %loadVal
%             if loadVal <= W 
%                 if V(i-1) + cost < V(j)
%                     V(j) = V(i-1) + cost;
%                     P(j) = i-1;
%                 end
%                 j = j+1;
%             end
%         end
%     end
%     
%     cumCost = V(n+1);
%     
    
