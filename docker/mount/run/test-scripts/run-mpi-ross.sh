#!/bin/bash

cd /project/ROSS-Network-Model/build/model
mkdir output
cd output

sync=5
gvtinterval=128

np=32
nkp=$((1024 / np))

mpirun --prefix /usr/local \
                -np $np \
                --map-by ppr:8:socket --bind-to socket:1,3 \
                --report-bindings \
                /project/build-ross/models/phold/phold \
                --sync=${sync} \
                --nkp=${nkp} \
                --clock-rate=2100000000 \
                --gvt-interval=${gvtinterval} \
                --extramem=1000000 2>&1 | tee test-ross.log

exit

