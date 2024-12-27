#!/bin/bash
. ../cluster.conf
docker build -t ${CLUSTER_IMAGE_TAG} .