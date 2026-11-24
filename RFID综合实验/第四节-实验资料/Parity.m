clear all;%清除工作空间的所有变量
m = input('请输入行:');%input(' ');用于向计算机输入一个参数 
n = input('请输入列:');
A = randi([0 1],m,n)%randint(m,n)产生的是一个m*n维的矩阵，矩阵的元素或者是0或者是1，是随机的并显示A
B=A;%A暂存在B，
while(1)
    A=B;%避免循环中A中信码改变
    sum = zeros(1,m);%zeros(1,m)创建一个1行m列的零矩阵
    l = input('请选择奇偶校验(0:偶校验 1:奇校验 9:结束校验):');%;不回显
    if l == 0 || l == 1
        for i=1:m
            for j=1:n            %%给此For循环内的语句添加注释？？？？？
                sum(i) = sum(i) + A(i,j);%
                x = sum(i);%
            end
            if l == 0             %%给此if语句添加注释？？？？？
                if rem(x,2) == 1 %
                    A(i,n+1) = 1; %
                else
                    A(i,n+1) = 0; %
                end
            end
            if l == 1              %%给此if语句添加注释？？？？？
                if rem(x,2) == 1%
                    A(i,n+1) = 0;%
                else
                    A(i,n+1) = 1;%
                end
            end
        end    
     else if l == 9
            fprintf('退出校验~\n');%设置显示格式 
            break;%跳出循环
        else
            fprintf('非法输入！！\n');
            continue;%结束本次循环
        end
    end
    fprintf('补校验位：')
    A%显示加入校验位后的矩阵
    %
    if l == 0    
       %fprintf('改动结果，人为误码（如：改动1行2列和1行3列）'); 
       %A(1,2) = ~A(1,2);
       %A(1,3)=~A(1,3);
       A%显示改动过的数据
        sum = zeros(1,m);%zeros(1,m)创建一个1行m列的零矩阵
        for i=1:m          %%给此for语句添加注释？？？？？
            for j=1:(n+1)  %
                sum(i) = sum(i) + A(i,j);
                x = sum(i);
            end
            if rem(x,2) == 0  %
                fprintf('第%d行数据正确！\n', i);
            else   %
                fprintf('第%d行数据有错！\n', i);
            end
        end
    end
    if l == 1 %
       %fprintf('改动结果，人为产生误码（如：改动1行3列和3行1列）\n'); 
       %A(1,3) = ~A(1,3);
       %A(3,1)=~A(3,1);
       A
       sum = zeros(1,m);%zeros(1,m)创建一个1行m列的零矩阵
        for i=1:m    %%给此for语句添加注释？？？？？
            for j=1:(n+1)  
                sum(i) = sum(i) + A(i,j);
                x = sum(i);
            end
            if rem(x,2) == 1%
                fprintf('第%d行数据正确！\n', i);
            else%
                fprintf('第%d行数据有错！\n', i);
            end
        end
    end                  
end
