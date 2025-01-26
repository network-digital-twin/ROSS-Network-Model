VERSION: 2025-01-26

本文件夹包含不同的网络流量生成方式。其中traffic.c是主要的入口，会根据参数调用其他文件生成不同的网络流量。

## 1. 全局变量简介

`g_traffic_config_file_name`全局变量定义了配置文件名，可从命令行`--traffic-config-file`传入。根据是否传入配置文件名，会将全局变量`g_traffic_config_flag`设定为0或1。

当传入配置文件时，`g_traffic_config_flag`会被自动设为1，同时程序会运行`traffic_from_file.c`中的相关函数，读取配置文件，生成网络流量。

当未传入配置文件时，`g_traffic_config_flag`会被自动设为0，程序会运行`traffic_random.c`中的相关函数，在switch_prerun阶段随机生成网络流量。

## 2. 配置文件简介

目前支持的配置文件应为csv格式，且逗号之间不能包含空格。只要表头开头包含`src_switch_id,dest_switch_ip`即可，比如：
```
src_switch_id,dest_switch_ip,<xxx>,<xxx>,...
8,8.25.212.212,<xxx>,<xxx>,...
```

目前`traffic_from_file.c`代码仅会读取前两列，即`src_switch_id`和`dest_switch_ip`。

## 3. 设计思路

下面介绍从配置文件中读取网络流量的思路。

当需要读取配置文件时，由于是多个进程（称为PE, Physical Process）并行、分布式初始化，所以需要每个PE读取各自的相关配置。

当初始化时，每个PE会查看自己包含哪些LP，并查看这些LP所代表的网元ID。每个PE读取同一个配置文件，但仅将自己所包含的网元ID的行读取出来，然后暂时存储在全局变量`g_traffic_config_pe`中。

随后，在对每个LP进行初始化时，会查看该LP所代表的网元ID是否在`g_traffic_config_pe`存储的流量配置中，如果在，则该LP会从中读取其自身的流量配置，并存储在该网元的state结构体的`flow_config_lp *flow_config`中。

之后，我们在`switch_prerun()`中，令每个LP生成最初始的kickoff事件。之后free每个PE的`g_traffic_config_pe`，来节省内存，因为此后LP只需要访问自己的`flow_config`即可。

注意：通过文件读取和随机生成这两种流量生成方式所运行的仿真结果不一样！虽然我们保证两种方式生成的网络流量的“source
-destination"是相同的，但是因为随机生成流量时用到了随机数生成器，而文件读取时未使用，导致priority变量不同、仿真过程中两个相邻数据包的随机间隔时间也不同，因此仿真结果会有差异。




