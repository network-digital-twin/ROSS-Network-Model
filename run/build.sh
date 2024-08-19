#!/bin/bash

BASE_PATH=$(dirname $(pwd))
BUILD_PATH="${BASE_PATH}/build"

mkdir ${BUILD_PATH}
cd ${BUILD_PATH} && cmake .. && make
