function optPathData = getShortestPath(source,connNodesMatrix,nodeCoordList)


                

%source = 1;     % source node
%N = [1 2 3 4 5 6];   % all nodes 
noOfNodes = length(nodeCoordList(:,1));
N = [1:1:noOfNodes];
NCompl = [];        % compementary to N

%==========================================================================
% Initialisation
%==========================================================================
NCompl = [NCompl, source];

% Set up working array for the algorithm
% first column = dist: -1 ... out of reach
%                       0 ... node already added to NCompl
% second column = predecessor
work = zeros(length(N), 2);
work(:,1) = -1;

work(source,1) = 0;

% dx = nodeCoordList(con(i),1)-nodeCoordList(source,1);
% dy = nodeCoordList(con(i),2)-nodeCoordList(source,2);
% dist = sqrt(dx^2+dy^2);
 
con = connNodesMatrix(source,:); % neighbours of node source
for i=1:length(con)
    if con(i)~= 0     % while there is an entry
        dx = nodeCoordList(con(i),1)-nodeCoordList(source,1);
        dy = nodeCoordList(con(i),2)-nodeCoordList(source,2);
        %dist = sqrt(dx^2+dy^2);
        work(con(i),1) = sqrt(dx^2+dy^2);
        %work(con(i),1) = distMatrix(source,con(i));
        work(con(i),2) = source;
    end
end
  
%==========================================================================
% Main Loop
%==========================================================================
%buffer = work
while length(NCompl)~=length(N)
    workBuffer = work(:,1);
    workBuffer(NCompl) = 0;
    % find all nodes in NCompl and set value to 0
    
    idx = find( workBuffer(:,1)>0 );
    idxMin = find( workBuffer(idx)==min(workBuffer(idx)) );
    nextNode = idx(idxMin);
    if isempty(nextNode)
        % all connected nodes have been processes
        % dead ends are left over
        break
    end
   
    nextNode = nextNode(1);
    NCompl = [NCompl, nextNode];    % add next node to NCompl
    %buffer(nextNode,1) = 0
    %work(nextNode,1) = -2
    
    % update work array for each neighbour of nextNode
    
    con = connNodesMatrix(nextNode,:); % neighbours of nextNode
    Dn = work(nextNode,1);   % path cost to nextNode    
    for i=1:length(con)
        actNode = con(i);
        if con(i)~= 0 & isempty(find(NCompl == con(i)))    % while there is an entry
            Di = work(con(i),1);
            % Di ... cost from source to con(i)
            %dx = nodeCoordList(con(i),1)-nodeCoordList(source,1);
            %dy = nodeCoordList(con(i),2)-nodeCoordList(source,2);
            dx = nodeCoordList(con(i),1)-nodeCoordList(nextNode,1);
            dy = nodeCoordList(con(i),2)-nodeCoordList(nextNode,2);
            
            
            dist = sqrt(dx^2+dy^2);
            if Di==-1 | Dn+dist<Di
                % con(i) out of reach
                Di = Dn + dist;
                work(con(i),1) = Di;         % update path cost
                work(con(i),2) = nextNode;   % update predecessor
            end
        end
    end

%     for i=1:length(con)
%         actNode = con(i);
%         if con(i)~= 0 & isempty(find(NCompl == con(i)))    % while there is an entry
%             Di = work(con(i),1);
%             % Di ... cost from source to con(i)
%             if Di == -1 % con(i) out of reach
%                 dx = nodeCoordList(con(i),1)-nodeCoordList(nextNode,1);
%                 dy = nodeCoordList(con(i),2)-nodeCoordList(nextNode,2);
%                 dist = sqrt(dx^2+dy^2);
%                 %work(con(i),1) = sqrt(dx^2+dy^2);
%                 %Di = Dn + distMatrix(nextNode,con(i));
%                 Di = Dn + dist;
%                 work(con(i),1) = Di;         % update path cost
%                 work(con(i),2) = nextNode;   % update predecessor
%             else
%                 if Dn + distMatrix(nextNode,con(i))<Di
%                     dx = nodeCoordList(con(i),1)-nodeCoordList(nextNode,1);
%                     dy = nodeCoordList(con(i),2)-nodeCoordList(nextNode,2);
%                     dist = sqrt(dx^2+dy^2);
%                     work(con(i),1) = Dn + dist;
%                     work(con(i),2) = nextNode;
%                 end
%             end
%         end
%     end
end

%work;                 
% minPathLength = work(:,1)
% optPredecessor = work(:,2)
optPathData.minPathLength = work(:,1);
optPathData.optPredecessor = work(:,2);

%==========================================================================
% reconstruct path from source to any other node
%==========================================================================
% dest = 5
% optPath = dest
% 
% if dest>noOfNodes
%     disp(['destination node does not exist'])
% else
%     if dest==source
%         disp(['destination node is the source node'])
%     else
%         prevNode = work(dest,2)
%         while prevNode~=source
%             optPath = [optPath, prevNode]
%             prevNode = work(prevNode,2)
%         end
%         optPath = fliplr([optPath, source])
%     end
% end

        
        
        
    
        

        
    
    
                    
           
%               
%             work(con(i),1) = distMatrix(nextNode,con(i))
%             work(con(i),2) = nextNode
%         end
%     end
% 
%     
% 

        
        
