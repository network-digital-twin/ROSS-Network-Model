FROM ross-builder:v1.1
#### This is used for building the simulation model ####

ARG MODELDIR=${WORKDIR}/ROSS-Network-Model
ENV MODELDIR=${MODELDIR}
RUN mkdir -p ${MODELDIR}
WORKDIR ${MODELDIR}

COPY model/ ./model
COPY CMakeLists.txt ./
COPY cmake/ ./cmake

RUN mkdir build
WORKDIR ${MODELDIR}/build
RUN cmake ../ && make

# Bind mount directory for data input
ARG DATA=/data
ENV DATA=${DATA}
VOLUME ${DATA}
