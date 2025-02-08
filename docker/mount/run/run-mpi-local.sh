#!/bin/bash
BASE_PATH="/data/input"

if [ ! -d "$BASE_PATH" ]; then
    echo "Error: BASE_PATH does not exist. Current BASE_PATH is: $BASE_PATH"
    exit 1
fi

PARTITION_PATH="${BASE_PATH}/zte_data/metis/graph_metis.txt"
HOST_FILE="${BASE_PATH}/run/hostfiles/hostfile_local.txt"
TRAFFIC_CONFIG_FILE="${BASE_PATH}/zte_data/traffic_flow_config/traffic_flows_config.csv"

BUILD_PATH="${MODELDIR}/build"
EXE_PATH="${MODELDIR}/build/model/network"
OUT_PATH="${BUILD_PATH}/model/output"

mkdir -p ${OUT_PATH}
cd ${OUT_PATH}

sync=5
gvtinterval=128

np=32
nkp=$((16384 / np))

# real-time sync  
mpirun --prefix /usr/local --mca btl_tcp_if_include eth0 -np $np -hostfile ${HOST_FILE} \
                ${BUILD_PATH}/model/network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --switch-to-lp-file=${BASE_PATH}/zte_data/lp_to_switch_mapping.txt \
                --route-path=${BASE_PATH}/zte_data/switches_data \
                --traffic-config-file=${TRAFFIC_CONFIG_FILE} \
                --sync=${sync} \
                --end=1000000 \
                --nkp=${nkp} \
                --gvt-interval=${gvtinterval} \
                --clock-rate=2100000000 \
                --traffic-gen-load=0.9 \
                --event-trace=3 --model-stats=3 --vt-interval=1000 \
                --model-home=${BASE_PATH} 2>&1 | tee ${OUT_PATH}/log-$np-$gvtinterval.txt

# If the above command has any problem, please first try to remove this line: --event-trace=3 --model-stats=3 --vt-interval=1000 \
# And then re-run.

exit
