# Readme for docker setup
Requirement
Make sure when you run the scripts in this directory, always run WITHIN this directory and use `./xxxx`.
Do not run these scripts from other directory.

## Build 
To build the images, run `./build-docker.sh`

## Run in a single container
To run a single container and run distributed simulation within this container, run `./run-local.sh`


## Run on multiple containers

To run multiple containers and run distributed simulation in multiple containers, 
please first set up docker swarm, 
then make sure the directory `docker` is shared between all the nodes (e.g. NFS bind mounts).
Finally run `./run-cluster.sh`


## Analysis

When running either in a single or multiple containers, when you exit the container, the output files will be collected to `output/local/` or `output/cluster` directory.

If the anlaysis lp is used to sample the statistics (something like `--event-trace=3 --model-stats=3 --vt-interval=1000` is used in the run script),
then there would be a `stats-output` or `stats-output-xxxx` directory in the output directory. In the stats, there will be three binary files:

```
ross-stats-analysis-lps.bin
ross-stats-evtrace.bin
ross-stats-model.bin
```
`ross-stats-analysis-lps.bin` is the statistics sampled by the analysis lp.
`ross-stats-model.bin` should be empty, which is the correct behaviour.

We can use `analysis-lp-reader.ipynb` in `../run-analysis/` to convert `ross-stats-analysis-lps.bin` to two csv file in the same folder. Then we can also use `plot_flow.ipynb` and `plot-overall-count.ipynb` to analyse and visualise the csv data.

Notice that the content in the csv files are collected from each LP and only LP ID is recoreded (the csv header column is `LP`). To get its corresponding switch ID, please refer to the mapping file: `../data/zte_parsed_data_06242024/lp_to_switch_mapping.txt`. In the header of the csv, `src_id` refers to the switch id, not the LP id.

## Cleanup

`down-local.sh` can be used to tear down the container created by `./run-local.sh`.

`down-cluster.sh` can be used to tear down all containers created by `./run-cluster.sh`, but it will not delete the docker network and the registry.


# 2025-02-10更新

本次更新主要修复了部分内存越界访问与内存泄漏问题，并添加了更详细的日志打印。

## 编译镜像

要使用本版本，需重新创建zte-sim镜像。本次创建的镜像版本号存储在`cluster.conf`中。我们仍然使用原来的基础镜像`ross-builder:v1.2`。
要创建zte-sim镜像，在本文件所在目录下运行：

```
./build-docker-ztesim.sh
```

这样会创建一个名为`zte-sim:debug-v1.2`的镜像。

## 运行容器进行仿真

这次我们额外包含了一个四个网元的小网络，其数据在`../data/simple_data/`中。可以先测试小网络是否可以正常运行，然后再运行之前的大网络。

### 小网络仿真测试


运行如下命令，启动容器：

```
./run-local-simple-data.sh
```

之后在容器中，运行如下命令即可运行仿真，该仿真使用2个进程：

```
/data/input/run/run-mpi-local-simple-data.sh
```

这个run-mpi-local-simple-data.sh可在本机的mount/run文件夹下找到，我们和原来一样直接将本机的这个文件挂载到容器中。

经过我们测试，大概3秒钟即可完成运行（包括初始化）。

最后记得运行`./down-local.sh`来彻底删除这个容器。

### 大网络仿真测试

大网络使用的网元数据和原先一样。此次我们将`--nkp`参数调小，从而减小内存占用。

使用命令`./run-local.sh`来启动容器。

此后可以有三种额外的运行选择：随机生成流量数据、从配置文件读取流量数据、从配置文件读取流量数据并统计被仿真网络的流量相关统计数据（占用内存较大）。除此之外，上一版本的运行命令`/data/input/run/run-mpi-local.sh`仍然可用。


1) 随机生成流量数据

在容器中，运行下述命令即可运行。本脚本运行32个进程，去除了前一版本的数据统计功能（即`--event-trace=3 --model-stats=3 --vt-interval=1000`），内存占用约41GB-42GB。

```
/data/input/run/run-mpi-local-no_stats-parse_traffic.sh
```

2) 从配置文件读取流量数据

运行下述命令即可运行。本脚本运行32个进程，去除了前一版本的数据统计功能（即`--event-trace=3 --model-stats=3 --vt-interval=1000`）。添加了`--traffic-config-file`，用于读取流量的配置文件，在`ROSS-Network-Model/data/zte_parsed_data_06242024/traffic_flow_config/traffic_flows_config.csv`，其中我们只读取csv的前两列，详细介绍见`ROSS-Network-Model/model/traffic/README.md`。
内存占用约41GB-42GB。

```
/data/input/run/run-mpi-local_no_stats.sh 
```


3) 从配置文件读取流量数据并统计被仿真网络的流量相关统计数据

本脚本运行的仿真和上一版本类似，包含数据统计功能，但读取流量配置文件来生成流量。内存占用较大，约>193GB。

```
/data/input/run/run-mpi-local-parse_traffic.sh 
```


