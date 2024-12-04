#!/bin/bash

BASE_PATH=$(dirname $(pwd))

OUT_PATH="${BASE_PATH}/run"
PARTITION_PATH="${BASE_PATH}/data/zte_parsed_data_06242024/metis/graph_metis.txt"
ROUTE_PATH="${BASE_PATH}/WL_generation/topologies/final_topology_0"
HOST_FILE="${BASE_PATH}/experiments/hostfile-star256"

BUILD_PATH="${BASE_PATH}/build"
EXE_PATH="${BASE_PATH}/build/model/network"
PROFILE_PATH="${OUT_PATH}/profile"


# export TAU_TRACE=1
export TAU_CALLPATH=1


np=128


# Infiniband in UCX
mpirun --prefix /opt/openmpi-4.1.6 -mca pml ucx -x UCX_NET_DEVICES=mlx4_0:2 --mca btl ^openib -np $np -hostfile ${HOST_FILE} \
                ${BUILD_PATH}/model/network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --synch=5 \
                --gvt-interval=32 \
                --clock-rate=2100000000 \
                --traffic-gen-load=0.9 \
                --end=1000000 \
                --event-trace=3 --model-stats=3 --vt-interval=1000 \
                --port-stat=1 \
                --model-home=${BASE_PATH} 2>&1 | tee ${OUT_PATH}/log-$np-port-stats.txt

exit