#!/bin/bash

BASE_PATH=$(dirname $(pwd))

OUT_PATH="${BASE_PATH}/experiments/star256"
PARTITION_PATH="${BASE_PATH}/partition/star256/star256.txt"
TRACE_PATH="${BASE_PATH}/WL_generation/traces/star256/trace_star256workload"
ROUTE_PATH="${BASE_PATH}/WL_generation/topologies/star256"
HOST_FILE="${BASE_PATH}/experiments/hostfile-star256"

BUILD_PATH="${BASE_PATH}/build"
EXE_PATH="${BASE_PATH}/build/model/network"

mkdir ${OUT_PATH}
mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${BUILD_PATH}/model


for np in 16
do
    for i in 1 2
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --trace-path=${TRACE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=10000000 --sync=3 --avl-size=24 --extramem=20000000 | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done
exit

for np in 1
do
    for i in 0
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --trace-path=${TRACE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=10000000 --sync=3 --avl-size=23 --extramem=10000000 | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done
exit

