#!/bin/bash
# Load variables
. ./cluster.conf

# Build ROSS image
docker build -t "ross-builder:v1.1" -f ../Dockerfile.build ../

# Build Simulation Model image on top of ROSS image
docker build -t ${IMAGE_TAG} -f ../Dockerfile ../

# Build the image used for cluster deployment
cd cluster_image
./build.sh