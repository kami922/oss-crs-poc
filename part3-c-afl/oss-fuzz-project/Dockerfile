FROM ghcr.io/aixcc-finals/base-builder:v1.3.0

RUN git clone --depth 1 https://github.com/kami922/oss-crs-poc $SRC/oss-crs-poc

WORKDIR $SRC/oss-crs-poc

COPY build.sh $SRC/
