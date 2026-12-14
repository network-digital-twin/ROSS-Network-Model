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
PROFILE_PATH="${OUT_PATH}/profile"

mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make

cd ${BUILD_PATH}/model

# export TAU_TRACE=1
export TAU_CALLPATH=1

np=128
export PROFILEDIR=$PROFILE_PATH$np
# export TRACEDIR=$PROFILE_PATH$np/traces
mkdir -p $PROFILEDIR
# mkdir -p $TRACEDIR
# Parallel - Real-time schedulling 
echo $PROFILEDIR
echo $TRACEDIR




# real-time sync withOUT-profiling gvt-interval=32
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=5 \
                --end=1000000 \
                --nkp=90 \
                --gvt-interval=32 \
                --clock-rate=2100000000 \
                --traffic-gen-load=0.9 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit

# Sequential
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np 1  ./network \
                --end=1000000 \
                --traffic-gen-load=0.9 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit

# non-real-time with-profiling
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} \
                -x PATH -x PROFILEDIR \
                tau_exec ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=3 \
                --end=1000000 \
                --nkp=90 \
                --traffic-gen-load=0.9 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit

# real-time sync with-profiling gvt-interval=32
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} \
                -x PATH -x PROFILEDIR \
                tau_exec ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=5 \
                --end=1000000 \
                --nkp=90 \
                --gvt-interval=32 \
                --clock-rate=2100000000 \
                --traffic-gen-load=0.9 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit

# non-real-time with-profiling
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} \
                -x PATH -x PROFILEDIR \
                tau_exec ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=3 \
                --end=1000000 \
                --nkp=90 \
                --traffic-gen-load=0.9 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit

# Sequential
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np 1  ./network \
                --end=1000000 \
                --traffic-gen-load=0.9 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit

np=32
# Parallel
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --sync=3 \
                --end=1000000 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit


# Sequential
mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np 1  ./network \
                --end=1000000 \
                --model-home=${BASE_PATH} | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt

exit


for np in 16
do
    for i in 1 
    do
        mpirun --prefix /opt/openmpi-4.1.6 --mca btl ^openib -np $np -hostfile ${HOST_FILE} ./network \
                --partition-path=${PARTITION_PATH}.part.${np} \
                --model-home=${BASE_PATH} \
                --route-path=${ROUTE_PATH} \
                --end=10000000 --sync=3 --avl-size=24 --extramem=20000000 | tee 2>&1 ${OUT_PATH}/log-$np-$i.txt
        sleep 2
    done
done


