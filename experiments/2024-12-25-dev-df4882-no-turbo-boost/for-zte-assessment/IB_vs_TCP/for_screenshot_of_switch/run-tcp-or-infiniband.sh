#!/bin/bash

CUR_PATH=$(pwd)
BASE_PATH="/home/nan42/codes-dev/ROSS-Network-Model"
HOST_FILE_PATH="${BASE_PATH}/experiments/hostfiles"

if [ ! -d "$BASE_PATH" ]; then
    echo "Error: BASE_PATH does not exist. Current BASE_PATH is: $BASE_PATH"
    echo "Please set BASE_PATH in this script to be the full path of 'ROSS-Network-Model/'."
    exit 1
fi

OUT_PATH=$(pwd)
PARTITION_PATH="${BASE_PATH}/data/zte_parsed_data_06242024/metis/graph_metis.txt"
ROUTE_PATH="${BASE_PATH}/WL_generation/topologies/final_topology_0"
HOST_FILE="${HOST_FILE_PATH}/hostfile-128"

BUILD_PATH="${BASE_PATH}/build"
EXE_PATH="${BASE_PATH}/build/model/network"

mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${CUR_PATH}

sync=5
gvtinterval=512

np=128
nkp=$((16384 / np))

# TCP 
mpirun --prefix /opt/openmpi-4.1.6 --mca pml ob1 --mca btl tcp,self,vader --mca btl_tcp_if_include eno2np1 --mca pml_base_verbose 100 -np $np -hostfile ${HOST_FILE} \
                --map-by core --bind-to core --report-bindings \
                ${BUILD_PATH}/model/network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=${sync} \
                --nkp=${nkp} \
                --gvt-interval=${gvtinterval} \
                --clock-rate=2100000000 \
                --traffic-gen-load=0.9 \
                --end=1000000 \
                --model-home=${BASE_PATH} 2>&1 | tee ${OUT_PATH}/log-$np-tcp.txt

exit

# Infiniband in UCX
mpirun --prefix /opt/openmpi-4.1.6 -mca pml ucx -x UCX_NET_DEVICES=mlx4_0:2 -x UCX_LOG_LEVEL=info --mca btl ^openib --mca pml_base_verbose 100 -np $np -hostfile ${HOST_FILE} \
                --map-by core --bind-to core --report-bindings \
                ${BUILD_PATH}/model/network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=${sync} \
                --nkp=${nkp} \
                --gvt-interval=${gvtinterval} \
                --clock-rate=2100000000 \
                --traffic-gen-load=0.9 \
                --end=1000000 \
                --model-home=${BASE_PATH} 2>&1 | tee ${OUT_PATH}/log-$np-ib.txt

exit





