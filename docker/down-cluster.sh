#!/bin/bash
. ./cluster.conf

ssh 10.16.89.188 "docker stop master && docker rm master" &
ssh 10.16.89.219 "docker stop worker1 && docker rm worker1" &
ssh 10.16.89.215 "docker stop worker2 && docker rm worker2" &
ssh 10.16.89.198 "docker stop worker3 && docker rm worker3" &

wait 
echo "done"
