# Readme for docker setup
Requirement
Make sure when you run the scripts in this directory, always run WITHIN this directory and use `./xxxx`.
Do not run these scripts from other directory.

## Build 
To build the images, run `./build-docker.sh`

## Run in a single container
To run a single container and run distributed simulation within this container, run `./run-local.sh`


## Run on multiple containers

To run multiple containers and run distributed simulation in multiple containers, 
please first set up docker swarm, 
then make sure the directory `docker` is shared between all the nodes (e.g. NFS bind mounts).
Finally run `./run-cluster.sh`


## Analysis

When running either in a single or multiple containers, when you exit the container, the output files will be collected to `output/local/` or `output/cluster` directory.

If the anlaysis lp is used to sample the statistics (something like `--event-trace=3 --model-stats=3 --vt-interval=1000` is used in the run script),
then there would be a `stats-output` or `stats-output-xxxx` directory in the output directory. In the stats, there will be three binary files:

```
ross-stats-analysis-lps.bin
ross-stats-evtrace.bin
ross-stats-model.bin
```
`ross-stats-analysis-lps.bin` is the statistics sampled by the analysis lp.
`ross-stats-model.bin` should be empty, which is the correct behaviour.

We can use `analysis-lp-reader.ipynb` in `../run-analysis/` to convert `ross-stats-analysis-lps.bin` to two csv file in the same folder. Then we can also use `plot_flow.ipynb` and `plot-overall-count.ipynb` to analyse and visualise the csv data.

Notice that the content in the csv files are collected from each LP and only LP ID is recoreded (the csv header column is `LP`). To get its corresponding switch ID, please refer to the mapping file: `../data/zte_parsed_data_06242024/lp_to_switch_mapping.txt`. In the header of the csv, `src_id` refers to the switch id, not the LP id.

## Cleanup

`down-local.sh` can be used to tear down the container created by `./run-local.sh`.

`down-cluster.sh` can be used to tear down all containers created by `./run-cluster.sh`, but it will not delete the docker network and the registry.
