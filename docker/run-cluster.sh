#!/bin/bash
# This script is used to set up a cluster in a docker swarm.
# Each swarm node should have one container running
# INPUT: 
#    number of swarm nodes
#    hostname of each docker swarm node
#    docker network name
#    name of each container (master, worker1, worker2, etc.)

. ./cluster.conf

# Create a local registry, such that all swarm nodes can access this
# https://docs.docker.com/engine/swarm/stack-deploy/
echo "Start a local registry in the current docker swarm ..."
if docker service ls --filter name=registry | grep -q registry; then
    echo "Registry service already exists."
else
    echo "Creating new registry service..."
    # Create the registry service
    docker service create --name registry --publish published=5000,target=5000 registry:2
    echo "Registry created"
fi

# Then we push our docker image to the local registry, so every swarm node can access it
SWARM_IMAGE_TAG=127.0.0.1:5000/${CLUSTER_IMAGE_TAG}
docker image tag ${CLUSTER_IMAGE_TAG} ${SWARM_IMAGE_TAG}
docker push ${SWARM_IMAGE_TAG}

# Get the parent directory path
CURRENT_DIR=$(pwd)
PARENT_DIR="$CURRENT_DIR/.."
# 使用readlink -f 来解析符号链接并规范化路径。
ABSOLUTE_PARENT_DIR=$(readlink -f "$PARENT_DIR")

# Notice here the following binds are mostly readonly ("ro")
# Actually in docker we use a customised user, either use "ro" or not, it has no right to write any of the host files.
mount_args="-v ${ABSOLUTE_PARENT_DIR}/docker/mount/run/:/data/input/run/:ro \
    -v ${ABSOLUTE_PARENT_DIR}/data/zte_parsed_data_06242024/:/data/input/zte_data/:ro \
    -v ${ABSOLUTE_PARENT_DIR}/WL_generation/topologies/final_topology_0/:/data/input/topology/:ro"

# The mounted directories in the docker container is as follows:
# /data/
# ├── input/
# │   ├── run/
# │   │   └── hostfiles/
# │   ├── topology/
# │   └── zte_data/


# Create a docker network (if this network already exists, then there will be an error, just ignore it)
docker network create --driver=overlay --attachable ${DOCKER_NET}

# Start all containers, one per swarm node
ssh 10.16.89.188 docker run -d --network ${DOCKER_NET} --name master ${mount_args} ${SWARM_IMAGE_TAG} &
ssh 10.16.89.219 docker run -d --network ${DOCKER_NET} --name worker1 ${mount_args} ${SWARM_IMAGE_TAG} &
ssh 10.16.89.215 docker run -d --network ${DOCKER_NET} --name worker2 ${mount_args} ${SWARM_IMAGE_TAG} &
ssh 10.16.89.198 docker run -d --network ${DOCKER_NET} --name worker3 ${mount_args} ${SWARM_IMAGE_TAG} &

wait 
echo "done"

docker exec -it master bash -c 'echo "To run the simulator: /bin/bash /data/input/run/run-mpi-cluster.sh" && su $USER'

# After manually exit from the above container, 
# copy files to host
echo "Copying model output files from Docker container 'master' to local './output/cluster/' directory..."
mkdir -p ./output/cluster/
docker cp master:/project/ROSS-Network-Model/build/model/output/ ./output/cluster/