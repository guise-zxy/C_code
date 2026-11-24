clear all
EbNo=0:1:10;                  %SNR的范围
ber=berawgn(EbNo,'qam',16);
for ii=1:length(EbNo)
    BER=ber(ii);            %赋值给BSC信道模块中的BER
    sim('CRC3');             %运行仿真模型
    pmissed(ii)=MissedFrame(end)/length(MissedFrame);       %本次仿真得到的漏检概率
end
semilogy(EbNo,pmissed,'-ko');
title('CRC检错性能')
xlabel('Eb/No');ylabel('漏检概率')
axis([0 8 10.^(-6) 10.^(-3)])