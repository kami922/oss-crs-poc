FROM gcr.io/oss-fuzz-base/base-builder-go
# Source comes from OSS-CRS's --target-source-path override (rsync into WORKDIR).
RUN mkdir -p $SRC/GoReSym
WORKDIR $SRC/GoReSym
COPY build.sh $SRC/
