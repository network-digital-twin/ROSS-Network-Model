#!/bin/bash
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
# PROFILE_PATH="${OUT_PATH}/profile"

mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${BUILD_PATH}/model

sync=5
gvtinterval=512
nkp=128

np=128
lookahead=4000

for lookahead in 2000
do 
    for np in 64
    do
        nkp=$((16384 / np))
        for i in 1 2 3 4 5
        do

            # real-time sync withOUT-profiling
            mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} --map-by socket --bind-to core --report-bindings ./network \
                            --partition-path=${PARTITION_PATH}.part.${np} \
                            --sync=${sync} \
                            --end=1000000 \
                            --nkp=${nkp} \
                            --gvt-interval=${gvtinterval} \
                            --clock-rate=2100000000 \
                            --traffic-gen-load=0.9 \
                            --max-opt-lookahead=${lookahead} \
                            --model-home=${BASE_PATH} 2>&1 | tee ${OUT_PATH}/log-$np-$gvtinterval-$lookahead-$i.txt
            sleep 2
        done
    done
done
exit
