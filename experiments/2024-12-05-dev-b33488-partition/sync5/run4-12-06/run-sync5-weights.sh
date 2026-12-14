#!/bin/bash
BASE_PATH="/home/nan42/codes-dev/ROSS-Network-Model"
HOST_FILE_PATH="${BASE_PATH}/experiments/hostfiles"

if [ ! -d "$BASE_PATH" ]; then
    echo "Error: BASE_PATH does not exist. Current BASE_PATH is: $BASE_PATH"
    echo "Please set BASE_PATH in this script to be the full path of 'ROSS-Network-Model/'."
    exit 1
fi

OUT_PATH=$(pwd)
PARTITION_PATH="${BASE_PATH}/experiments/2024-12-05-dev-b33488-partition/metis/graph_metis_with_weights.txt"
ROUTE_PATH="${BASE_PATH}/WL_generation/topologies/final_topology_0"
HOST_FILE="${HOST_FILE_PATH}/hostfile-128"

BUILD_PATH="${BASE_PATH}/build"
EXE_PATH="${BASE_PATH}/build/model/network"
# PROFILE_PATH="${OUT_PATH}/profile"

mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${BUILD_PATH}/model

sync=5
gvtinterval=32
nkp=128

np=128

for i in 2 3 4 5
do 
    for np in 64 32 16
    do
        nkp=$((16384 / np))
        for gvtinterval in 32 64 128 256 512
        do

            # real-time sync withOUT-profiling
            mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} ./network \
                            --partition-path=${PARTITION_PATH}.part.${np} \
                            --sync=${sync} \
                            --end=1000000 \
                            --nkp=${nkp} \
                            --gvt-interval=${gvtinterval} \
                            --clock-rate=2100000000 \
                            --traffic-gen-load=0.9 \
                            --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$gvtinterval-$i.txt
            sleep 2
        done
    done
done
exit
