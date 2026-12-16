#!/bin/bash -eu
# OSS-Fuzz build script for the Part 3 practice parser.
# It builds the ORIGINAL version (buildinfo.c.orig), which still has the three
# bugs, so that a CRS run through OSS-CRS has something real to find.

cd part3-c-afl

$CC $CFLAGS -x c -c buildinfo.c.orig -o buildinfo.o
$CC $CFLAGS -c fuzz_buildinfo.c -o fuzz_buildinfo.o
$CXX $CXXFLAGS $LIB_FUZZING_ENGINE fuzz_buildinfo.o buildinfo.o -o $OUT/fuzz_buildinfo

# Seed: the real .go.buildinfo section of the go command
zip -j $OUT/fuzz_buildinfo_seed_corpus.zip seeds/*
