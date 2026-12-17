#!/bin/bash -eu
# GoReSym has no fuzz harnesses yet.
# Native Go fuzz targets are built with compile_native_go_fuzzer, which needs the
# go-118-fuzz-build testing shim in the module.
go get github.com/AdamKorcz/go-118-fuzz-build/testing
