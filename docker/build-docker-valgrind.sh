#!/bin/bash
# Load variables
. ./cluster.conf

# Build Simulation Model image on top of ROSS image
docker build --build-arg "VERSION=${BASE_IMAGE_VERSION_VALGRIND}" -t ${IMAGE_TAG_VALGRIND} -f ../Dockerfile ../ 2>&1 | tee build.log
