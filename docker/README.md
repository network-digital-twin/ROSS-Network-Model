# Readme for docker setup
Requirement
Make sure when you run the scripts in this directory, always run WITHIN this directory and use `./xxxx`.
Do not run these scripts from other directory.

## Build 
To build the images, run `./build-docker.sh`

## Run in a single container
To run a single container and run distributed simulation within this container, run `./run-local.sh`

`down-local.sh` can be used to tear down the container created by `./run-clocl.sh`.

## Run on multiple containers

To run multiple containers and run distributed simulation in multiple containers, 
please first set up docker swarm, 
then make sure the directory `docker` is shared between all the nodes (e.g. NFS bind mounts).
Finally run `./run-cluster.sh`

`down-cluster.sh` can be used to tear down all containers created by `./run-cluster.sh`, but it will not delete the docker network and the registry.

