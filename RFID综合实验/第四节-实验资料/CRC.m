clear all
L=16;                       %一帧中的消息比特个数
  
poly=[1 1 0 0 1];         %%注释：此参数代表的含义 
N1=length(poly)-1;          %%注释：此参数代表的含义

%msg = randi([0 1], 1, L);      %消息比特
msg = [1,1,0,1,0,1,0,1,1,0,0,0,0,1,0,0];
msg1=[msg zeros(1,N1)];     %消息比特左移
[q,r]=deconv(msg1,poly);    %%注释：此过程的含义
r=mod(abs(r),2);            %%注释：此过程的含义
crc=r(L+1:end);             %%注释：此参数的含义
frame=[msg crc];            %%注释：此参数的含义

%frame(1) = 0   %补全代码后，修改某一位，观察实验结果
%frame(2) = 0   %补全代码后，修改某一位，观察实验结果
%frame(13) = 1   %补全代码后，修改某一位，观察实验结果

%%请在此处添加代码，根据编码过程的代码，编写CRC解码代码，并将解码的余数保存在r1中。


msg
frame
r1

%画图显示
subplot(2, 1, 1)
stem(msg)
title('编码器输入信号')
subplot(2, 1, 2)
stem(frame)
title('编码器输出信号')

if(all(r1(:) == 0))     %
  disp("接收码字没有错误！") 
else
  disp("接收码字中有误码！")  
end