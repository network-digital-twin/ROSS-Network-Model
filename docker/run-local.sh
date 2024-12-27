#!/bin/bash
#### This is used to run the distributed simulation in a single container. 
#### For this script, no need to set up the docker swarm
#### After finishing the run, output data will be generated to `docker/mount/` on the host file system.
. ./cluster.conf

# Get the parent directory path
CURRENT_DIR=$(pwd)
PARENT_DIR="$CURRENT_DIR/.."
# 使用readlink -f 来解析符号链接并规范化路径。
ABSOLUTE_PARENT_DIR=$(readlink -f "$PARENT_DIR")

# Notice here the following binds are mostly readonly ("ro")
# Actually in docker we use a customised user, either use "ro" or not, it has no right to write any of the host files.
docker run \
    --name local-container \
    -v ${ABSOLUTE_PARENT_DIR}/docker/mount/run/:/data/input/run/:ro \
    -v ${ABSOLUTE_PARENT_DIR}/data/zte_parsed_data_06242024/:/data/input/zte_data/:ro \
    -v ${ABSOLUTE_PARENT_DIR}/WL_generation/topologies/final_topology_0/:/data/input/topology/:ro \
    -it ${IMAGE_TAG} \
    /bin/bash -c 'echo "To run the simulator: /data/input/run/run-mpi-local.sh" && bash'


# The mounted directories in the docker container is as follows:
# /data/
# ├── input/
# │   ├── run/
# │   │   └── hostfiles/
# │   ├── topology/
# │   └── zte_data/


# After manually exit from the above container, 
# copy files to host
echo "Copying model output files from Docker container 'local-container' to local './output/local/' directory..."
mkdir -p ./output/local/
docker cp local-container:/project/ROSS-Network-Model/build/model/output/ ./output/local/
