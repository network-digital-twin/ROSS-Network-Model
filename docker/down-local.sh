#!/bin/bash
. ./cluster.conf

docker stop local-container && docker rm local-container
echo "done"
