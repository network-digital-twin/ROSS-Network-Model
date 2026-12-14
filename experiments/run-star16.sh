#!/bin/bash

BASE_PATH=$(dirname $(pwd))

OUT_PATH="${BASE_PATH}/experiments/star16"
PARTITION_PATH="${BASE_PATH}/partition/star16/star16.txt.2hop"
TRACE_PATH="${BASE_PATH}/WL_generation/traces/star16/trace_star16workload"
ROUTE_PATH="${BASE_PATH}/WL_generation/topologies/star16"

BUILD_PATH="${BASE_PATH}/build"
EXE_PATH="${BASE_PATH}/build/model/network"

mkdir ${OUT_PATH}
mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${BUILD_PATH}/model

for np in 3
do
    for i in 0 1 2 3 4
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --trace-path=${TRACE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=100000000 --sync=3 --avl-size=23 --extramem=10000000 --max-opt-lookahead=1000000 | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done
exit

for np in 9
do
    for i in 0 
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --trace-path=${TRACE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=100000000 --sync=3 --avl-size=23 --extramem=10000000 --max-opt-lookahead=4000150 | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done
exit

for np in 17
do
    for i in 0 
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --trace-path=${TRACE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=1000000000 --sync=3 --avl-size=24 --extramem=8000000 | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done

exit


for np in 9
do
    for i in 0 
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --trace-path=${TRACE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=1000000000 --sync=3 --avl-size=24 --extramem=10000000| tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done

exit

