#!/bin/bash
FILE="graph_metis_weights_traces_in+out.txt"
PART=128
for PART in 128 64 32 16 8
do
    /home/nan42/codes-dev/metis-5.1.0/build/Linux-x86_64/programs/gpmetis $FILE $PART 2>&1 | tee metis-log-$PART.txt
done