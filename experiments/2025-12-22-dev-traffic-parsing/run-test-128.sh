#!/bin/bash
BASE_PATH="/home/nan42/codes-dev/ROSS-Network-Model"

if [ ! -d "$BASE_PATH" ]; then
    echo "Error: BASE_PATH does not exist. Current BASE_PATH is: $BASE_PATH"
    echo "Please set BASE_PATH in this script to be the full path of 'ROSS-Network-Model/'."
    exit 1
fi

BUILD_PATH="${BASE_PATH}/build"
EXE_PATH="${BASE_PATH}/build/model/network"

CUR_PATH=$(pwd)
OUT_PATH=$(pwd)

###### Make sure this PARTITION_PATH is correct 
PARTITION_PATH="${BASE_PATH}/experiments/2025-01-03-stats-dev/metis/graph_metis_weights_traces_in+out.txt"

HOST_FILE_PATH="${BASE_PATH}/experiments/hostfiles"
HOST_FILE="${HOST_FILE_PATH}/hostfile-128"

DATA_PATH="${BASE_PATH}/data/zte_parsed_data_06242024"

SWITCH_TO_LP_FILE="${DATA_PATH}/lp_to_switch_mapping.txt"
ROUTE_DATA_PATH="${DATA_PATH}/switches_data"
TRAFFIC_CONFIG_FILE="${DATA_PATH}/traffic_flow_config/traffic_flows_config.csv"

mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${CUR_PATH}

sync=5
gvtinterval=512

np=128
nkp=$((16384 / np))


for i in 1
do
    mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} --map-by core --bind-to core --report-bindings \
                    ${BUILD_PATH}/model/network \
                    --sync=${sync} \
                    --end=1000000 \
                    --nkp=${nkp} \
                    --gvt-interval=${gvtinterval} \
                    --clock-rate=2100000000 \
                    --traffic-gen-load=0.4 \
                    --partition-path=${PARTITION_PATH}.part.${np} \
                    --switch-to-lp-file=${SWITCH_TO_LP_FILE} \
                    --route-path=${ROUTE_DATA_PATH} \
                    --traffic-config-file=${TRAFFIC_CONFIG_FILE} \
                    --model-home=${BASE_PATH} 2>&1 | tee ${OUT_PATH}/log-$np-$gvtinterval-$i.txt
    sleep 2
done
exit

#                    --event-trace=3 --model-stats=3 --vt-interval=1000 --max-sample-flows=32 \
#                    --traffic-config-file=${TRAFFIC_CONFIG_FILE} \
