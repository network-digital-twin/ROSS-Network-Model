测试了ib和tcp+ethernet条件下仿真运行zte网络的时间。

由于ib硬件的原因，四台generic服务器的ib带宽并不相同，因此运行了两次，一次是generic 2和3是56Gbps、其他两台是40Gbps，另一次是只有generic 3是56Gbps、其他四台都是40Gbps。这两次的输出标注为 log-128-ib-40G-20240925.txt 和 log-128-ib-40G-and56G-20240925.txt。

发现tcp和两次ib的运行时间相差不大，均在250-260秒左右。原因可能是进程间通信过少，网络带宽不是决定性影响因素。

需要确认是否目前的workload是真实反映现实的workload。