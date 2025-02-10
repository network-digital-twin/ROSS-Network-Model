#!/bin/bash
# Load variables
. ./cluster.conf

# Build Simulation Model image on top of ROSS image
docker build --build-arg "VERSION=${BASE_IMAGE_VERSION}" -t ${IMAGE_TAG} -f ../Dockerfile ../

