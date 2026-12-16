#!/usr/bin/env bash
# Build every variant of the practice target into ./bin.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p bin

# 1. Plain debug build: the normal program, no checks added.
clang -g -O0 -o bin/buildinfo-dump cli.c buildinfo.c

# 2. Debug build with AddressSanitizer (ASan): stops at the first bad memory access.
#    Used to replay crashes and to debug them in GDB.
clang -g -O0 -fsanitize=address -o bin/buildinfo-dump-asan cli.c buildinfo.c

# 3. libFuzzer: the harness, plus coverage feedback and ASan.
clang -g -O1 -fsanitize=fuzzer,address -o bin/fuzz-libfuzzer fuzz_buildinfo.c buildinfo.c

# 4. AFL++: the ordinary CLI program, compiled with AFL++'s coverage
#    instrumentation and ASan. AFL++ runs it once per input file.
AFL_USE_ASAN=1 afl-clang-fast -g -O1 -o bin/buildinfo-dump-afl cli.c buildinfo.c

echo "built: $(ls bin | tr '\n' ' ')"
