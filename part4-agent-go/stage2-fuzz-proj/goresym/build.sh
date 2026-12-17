#!/bin/bash -eu
# GoReSym fuzz harnesses.

cd $SRC/GoReSym

# compile_native_go_fuzzer requires the go-118-fuzz-build testing shim.
go get github.com/AdamKorcz/go-118-fuzz-build/testing

# Harness 1: objfile package — ELF/PE/Mach-O parsers + pclntab scan + moduledata scan
compile_native_go_fuzzer github.com/mandiant/GoReSym/objfile FuzzObjfile fuzz_objfile

# Harness 2: buildinfo package — format detection + Go build info magic parsing
compile_native_go_fuzzer github.com/mandiant/GoReSym/buildinfo FuzzBuildInfo fuzz_buildinfo
