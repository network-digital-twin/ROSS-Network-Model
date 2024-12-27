#!/bin/bash
CUR_PATH=$(pwd)
BASE_PATH="/data/input_data"
HOST_FILE_PATH="${BASE_PATH}/hostfiles"

if [ ! -d "$BASE_PATH" ]; then
    echo "Error: BASE_PATH does not exist. Current BASE_PATH is: $BASE_PATH"
    echo "Please set BASE_PATH in this script to be the full path of 'ROSS-Network-Model/'."
    exit 1
fi

OUT_PATH=$(pwd)
PARTITION_PATH="${BASE_PATH}/zte_data/metis/graph_metis.txt"
ROUTE_PATH="${BASE_PATH}/topology/"
HOST_FILE="${HOST_FILE_PATH}/hostfile.txt"

BUILD_PATH="${MODELDIR}/build"
EXE_PATH="${MODELDIR}/build/model/network"
# PROFILE_PATH="${OUT_PATH}/profile"

cd ${BUILD_PATH}/model

sync=5
gvtinterval=512
#nkp=128

np=128

nkp=$((16384 / np))

for i in 2 3 4 5
do 
    # real-time sync  
    mpirun --prefix /usr/local --mca btl_tcp_if_include eth0 -np $np -hostfile ${HOST_FILE} \
                    --map-by core --bind-to core --report-bindings \
                    ./network \
                    --partition-path=${PARTITION_PATH}.part.${np} \
                    --switch-to-lp-file=${BASE_PATH}/zte_data/lp_to_switch_mapping.txt \
                    --route-path=${BASE_PATH}/zte_data/switches_data \
                    --sync=${sync} \
                    --end=1000000 \
                    --nkp=${nkp} \
                    --gvt-interval=${gvtinterval} \
                    --clock-rate=2100000000 \
                    --traffic-gen-load=0.9 \
                    --model-home=${BASE_PATH} 2>&1 | tee ${BUILD_PATH}/model/log-$np-$gvtinterval-$i.txt
done
exit
