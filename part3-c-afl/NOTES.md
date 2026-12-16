# Part 3: fuzzing a C parser with libFuzzer, AFL++ and GDB

Written 16 December 2026, while preparing the OSS-CRS LFX application.

## Why

The OSS-CRS listing asks for experience with fuzzers (AFL++, libFuzzer), C and
GDB. Parts 1 and 2 were in Go. This part does the C workflow end to end on a
small parser: build with AddressSanitizer, fuzz with both libFuzzer and AFL++,
debug the crashes in GDB, fix them, and fuzz again until it is clean.

The target is a practice program written for this, like OSS-CRS's own
`mock-c-repo`. It parses the build-info block that the Go linker writes into
every Go binary (section `.go.buildinfo`), which is the same kind of metadata
GoReSym reads. Its first version trusted length fields read from the file, the
same mistake as the Part 1 GoReSym bug.

## Files

| File | What it is |
|---|---|
| `buildinfo.c`, `buildinfo.h` | The parser, with the three fixes (marked `fix 1` to `fix 3`) |
| `buildinfo.c.orig` | The first version, before the fixes, to reproduce the crashes |
| `cli.c` | `buildinfo-dump FILE`: reads a file and prints pointer size, Go version and module path |
| `fuzz_buildinfo.c` | libFuzzer harness: calls `parse_buildinfo` on each input |
| `build.sh` | Builds the 4 binaries below into `bin/` |
| `seeds/go-cmd.bin` | Seed input: the real 272-byte `.go.buildinfo` section of the Go 1.27.3 `go` command |
| `round1-crashes/` | The 6 crash inputs found against `buildinfo.c.orig` |
| `round2-crashes/` | The 3 crash inputs found after fixes 1 and 2 |

`build.sh` builds:

1. `bin/buildinfo-dump`: plain debug build.
2. `bin/buildinfo-dump-asan`: debug build with AddressSanitizer (ASan), which
   stops at the first bad memory access. Used to replay crashes and in GDB.
3. `bin/fuzz-libfuzzer`: the harness with `-fsanitize=fuzzer,address`.
4. `bin/buildinfo-dump-afl`: the CLI built with `afl-clang-fast` and `AFL_USE_ASAN=1`.

## The bugs

| # | Line in `.orig` | Kind | Cause | Fix |
|---|---|---|---|---|
| 1 | 57, `memcpy(bi->version, p, n)` | heap over-read | `n` was checked against the size of `version`, not against the bytes left in the input | `n > end - p` returns an error |
| 2 | 67 and 70, the scan for `path\t` | heap over-read | `mod_end = p + n` used the module-info length from the file without checking it | same check for the module-info length |
| 3 | 71, `bi->path[i++] = *q` | stack buffer overflow (write) | the module path was copied until the newline, with no limit on `i`; `path` has 64 bytes | stop at `sizeof(bi->path) - 1`, so a long path is cut short |

## Results

**Round 1, original code, 1 to 2 minutes:**
- libFuzzer crashed within its first mutations, on bug 2 (`READ of size 5` at line 67).
- AFL++ ran for 120 s: 15,569 executions and 5 crashes. The first came after 1.2 s.
  - 3 were bug 2 at line 67 and 1 was bug 2 at line 70.
  - 1 was bug 1 at line 57 (`READ of size 8`).
- Neither fuzzer reached bug 3. Every input with a long path first hit one of the over-reads.

**Round 2, fixes 1 and 2 applied, 2 minutes each:**
- Both fuzzers found bug 3 (`stack-buffer-overflow`, `WRITE of size 1`):
  - libFuzzer after 1,438 runs;
  - AFL++ after 9.3 s (2,413 executions), and once more later.
- The shallow bugs had been hiding the deeper one. This is why a crash is fixed
  and the fuzzer is run again, rather than fixing only the first report.

**Round 3, all three fixes, 5 minutes each:**
- libFuzzer: 59,225,590 runs, 0 crashes.
- AFL++: 153,596 executions, 0 crashes, 0 hangs.
- All 9 saved crash inputs replay with no ASan report:
  - the round-1 files are rejected as invalid;
  - the round-2 files parse, with the path cut at 63 characters.
- The real seed still parses to `go1.27.3` and `cmd/go`.

AFL++ is much slower than libFuzzer here (about 130 to 520 runs a second
against about 197,000) because it starts the whole CLI program for each input
file. libFuzzer calls the parser function in a loop inside one process.

## GDB triage

Round 1 crash file `round1-crashes/crash-6c3ffb52...`, in GDB at frame
`parse_buildinfo`:

- `len = 130`, but the module-info length read from the file was `n = 214`.
- So `mod_end - end = 127`: the loop limit was 127 bytes past the end of the buffer.
- `q - end = -4`: the 5-byte `memcmp` at `q` reads 1 byte past the end.

The fuzzer had cut the seed short but kept its length field, which is how a
truncated or malformed binary would look.

Round 2 crash file `round2-crashes/crash-7452bdb3...`: `sizeof(bi->path) = 64`,
and the write was to `path[64]`, one past the end (GDB shows `i = 65` because the
`i++` had already run). `mod_end - q = 76` more bytes were waiting to be copied.

## Through OSS-CRS

The same original parser, packaged as an OSS-Fuzz project and run through OSS-CRS
with its `crs-libfuzzer` CRS (16 December 2026). The project files are in
`oss-fuzz-project/`:

| File | What it does |
|---|---|
| `project.yaml` | C, AddressSanitizer, libFuzzer |
| `Dockerfile` | OSS-Fuzz base-builder image; clones this repo |
| `build.sh` | builds `buildinfo.c.orig` with the harness into `$OUT/fuzz_buildinfo`, plus a seed corpus zip with the `go` command's build-info section |

Results:
- `oss-crs build-target`: built on the first try once the base image was pulled.
- `oss-crs run`: crs-libfuzzer wrote **216 POVs** (crash inputs) within 5 seconds; `--early-exit` then stopped the run. No LLM was used.
- The POVs were replayed against a libFuzzer build of `buildinfo.c.orig`: 62 hit bug 1 (line 57) and 154 hit bug 2 (line 67), both heap over-reads.
- As in round 1 above, none reached bug 3; the shallow bugs hide it.
- All 216 replayed against the fixed parser (`bin/fuzz-libfuzzer`) run clean, so the three fixes cover every crash OSS-CRS found.

Commands, run from an OSS-CRS checkout. `compose-libfuzzer.yaml` is the CI smoke
test's compose file sized for this machine; `oss-crs prepare` had already been run
with it.

```bash
uv run oss-crs build-target --compose-file compose-libfuzzer.yaml --work-dir WORK \
  --fuzz-proj-path PATH/part3-c-afl/oss-fuzz-project \
  --target-source-path PATH/oss-crs-poc --build-id part3
uv run oss-crs run --compose-file compose-libfuzzer.yaml --work-dir WORK \
  --fuzz-proj-path PATH/part3-c-afl/oss-fuzz-project \
  --target-source-path PATH/oss-crs-poc --target-harness fuzz_buildinfo \
  --timeout 300 --build-id part3 --run-id part3-libfuzzer --early-exit
uv run oss-crs artifacts ... --target-harness fuzz_buildinfo --build-id part3 --run-id part3-libfuzzer
```

Problems on the way, for next time:
- `--target-source-path` must be the root of a git repository (OSS-CRS reads its
  commit), so it points at the repo root and `build.sh` changes into `part3-c-afl`.
- The first build failed with `lookup ghcr.io: Temporary failure in name resolution`
  (the router's DNS is flaky inside Docker builds). Pulling the base image first with
  `docker pull ghcr.io/aixcc-finals/base-builder:v1.3.0` avoided the lookup.

## Commands

```bash
cd /home/kami/OS/lfx/oss-crs-poc/part3-c-afl
./build.sh

# Ubuntu points DEBUGINFOD_URLS at its debug-symbol server. Without unsetting it,
# ASan's symbolizer can hang for minutes on a slow network before printing a report.
unset DEBUGINFOD_URLS

# replay a crash
bin/buildinfo-dump-asan round1-crashes/crash-6c3ffb52977068da1b28c31553a9e5515be0dda6

# libFuzzer
mkdir -p corpus crashes && cp seeds/* corpus/
bin/fuzz-libfuzzer -max_total_time=120 -artifact_prefix=crashes/ corpus

# AFL++ (no sudo: core_pattern on this machine pipes to apport, so tell AFL++ to ignore it)
AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1 AFL_SKIP_CPUFREQ=1 AFL_NO_UI=1 \
  afl-fuzz -i seeds -o afl-out -V 120 -- bin/buildinfo-dump-afl @@

# GDB: abort_on_error makes ASan stop the program, so GDB catches it
ASAN_OPTIONS=abort_on_error=1 gdb --args bin/buildinfo-dump-asan CRASH_FILE
#   (gdb) run
#   (gdb) bt                       find the parse_buildinfo frame number
#   (gdb) frame N
#   (gdb) info locals
#   (gdb) print n
#   (gdb) print mod_end - end      how far past the buffer the loop limit is
```

To reproduce round 1, copy `buildinfo.c.orig` over `buildinfo.c` and rebuild.

Setup needed on Ubuntu: `clang`, `afl++`, `gdb`, and `libclang-rt-21-dev` (the
ASan and libFuzzer runtimes, packaged separately from clang).

## Status

Nothing here touches GoReSym, OSS-CRS or any other repo; it is a standalone folder.
To remove it: `rm -rf /home/kami/OS/lfx/oss-crs-poc/part3-c-afl`.
