function plotResultsGA(data,p,h,param)


% data = dataTSP

minObjVal = data.historyOpt;
meanObjVal = data.historyMean;
objValChangedFlag = data.objValChangedFlag;

%h = figure;

figure(h)
lwMarker = 1.5;
markerSize = 12;
fs = 11;


%==========================================================================
% Plot Results
%==========================================================================
idx = find(objValChangedFlag==1);      
idx = max(idx);                         % optimum value

% Plot history
plot(1:p.generations,minObjVal,...
             1:p.generations,meanObjVal,'-.','LineWidth',2), hold on
% Plot markter for optimum value
plot(idx, minObjVal(idx),'rx','LineWidth',lwMarker,...
                                     'MarkerSize',markerSize), grid on
legend('record', 'mean',['min. = ',num2str(minObjVal(idx))],1)

title([p.objFuncName,' - Objective: ''',p.objective,''''],'FontSize',fs)
xlabel('Generation','FontSize',fs)
ylabel('Objective Value','FontSize',fs)

if param.setAxisFlag == 1       
    axis(param.axisLimit)  
else
    axis auto    
end

hold off

% 
% 
% 
% % if param.plotResults == 1
% %     figure(h2)
% 
%     % Objective Value VS Generation
%     %subplot(4,1,1:3)
%     if p.objective == 'minimize'
%         
% 
%     else
%         if p.objective == 'maximize'
%         plot(1:p.generations,maxObjVal,...
%              1:p.generations,meanObjVal,'-.','LineWidth',2), grid
%          legend('record', 'mean',4)
%         end
%     end
%     %axis([0 p.generations 0 4e4 ])
% 
% %     % Mutation Rate VS Generation
% %     idx = find(objValChangedFlag==1);
% %     sub = subplot(4,1,4); hold off;
% %     plot(idx,0,'rx','LineWidth',lwMarker,...
% %                             'MarkerSize',markerSize,'DisplayName','test')
% %     %grid; 
% %     hold on;
% %     plot(zeros(p.generations,1)); 
% %     set(sub,'YTick',[0]);
% %     axis([0 p.generations -0.2 0.4])
% %     % xLabel('Generation')
% %     %yLabel('Mut. Rate')
% %     legend1 = legend(sub,'Objective value changed');
% %     %legend('boxoff')
% %     set(legend1,'FontSize',8);
% %     % Create legend
% %     %legend1 = legend(axes('Parent',h),'show');
% %     %set(legend1,'FontSize',8);
% 
%     
%     
% %     figure1 = subplot(4,1,4)
% % 
% %     % Create axes
% %     axes1 = axes('Child',figure1);
% %     box('on');
% %     hold('all');
% % 
% %     % Create plot
% %     plot(idx,0,'rx','LineWidth',lwMarker,'MarkerSize',markerSize,'Child',axes1,'DisplayName','test');
% % 
% %     % Create legend
% %     legend1 = legend(figure1,'show');
% %     set(legend1,'FontSize',8);
% % 
% %     
%     
%     
%     
%     
%     
%     
%     
%     
%     
%     % figure
% 
% %     % Optimal Value VS Generation
% %     subplot(5,1,5)
% %     plot(1:p.generations, bestParamOfGen(:,1),...
% %          1:p.generations, bestParamOfGen(:,2),'-.','LineWidth',2), grid
% %     xLabel('Generation')
% %     yLabel('Opt. Values')
% %     legend('x', 'y',-1)
% % end
% %==========================================================================
% 
