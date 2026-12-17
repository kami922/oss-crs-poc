# Part 4: an LLM agent writes Go fuzz harnesses inside OSS-CRS

Written 17 December 2026, while preparing the OSS-CRS LFX application.

## Why

My proposal is a CRS in which an LLM agent writes fuzz harnesses for Go projects
that have none, then OSS-CRS fuzzes them. No OSS-CRS CRS supported Go. This part
tests the main step with parts that already exist: give an existing harness-writing
CRS a Go project with no harness, and see whether it writes harnesses that build
and that a fuzzer then finds a crash with.

It is a feasibility check, not the CRS I propose. Most of the code is Team
Atlanta's; my changes are small (see "CRS changes"), and the hand-offs and the
triage were done by hand.

## What ran

Two OSS-CRS runs on one machine:

1. **Stage 1, harness generation.** [crs-harness-gen-claude-code](https://github.com/Team-Atlanta/crs-harness-gen-claude-code)
   with Go support added. Inside it, Claude Code 2.1.92 ran as the agent with model
   `claude-sonnet-4-6` (and `claude-haiku-4-5` for a subagent), capped at 30 minutes.
   - Target source: GoReSym at upstream commit `722897e`, saved as a one-commit
     local repository (OSS-CRS reads the target's git commit). It has no fuzz
     harness and not my Part 1 fix.
   - OSS-Fuzz project: `input-fuzz-proj/goresym/`. Its `build.sh` only adds the
     `go-118-fuzz-build` shim and builds nothing.
2. **Stage 2, fuzzing.** [crs-libfuzzer](https://github.com/Team-Atlanta/crs-libfuzzer)
   with Go added to its `crs.yaml`, fuzzing the agent's `fuzz_objfile` harness for
   300 seconds. No LLM in this stage.

## Files

| Path | What it is |
|---|---|
| `crs-changes/crs-harness-gen-claude-code-go.patch` | My Go support for the harness-generation CRS (70 lines added, 3 removed) |
| `crs-changes/crs-libfuzzer-go.patch` | One line: `go` added to crs-libfuzzer's supported languages |
| `input-fuzz-proj/goresym/` | The OSS-Fuzz project given to the agent, with no harness |
| `agent-output/fuzz-proj/` | The project files the agent submitted (`Dockerfile`, `build.sh`, `project.yaml`) |
| `agent-output/target-source/` | The two harness files the agent wrote, unchanged. They are the only files it added to the target source. |
| `stage2-fuzz-proj/goresym/` | The agent's project with one line changed for stage 2 (see "Things that went wrong") |
| `compose/` | The two OSS-CRS compose files |
| `logs/agent-transcript.md` | Every tool call the agent made, with results cut to 14 lines, rendered from Claude Code's stream-json log |
| `logs/run-harness-gen.log`, `logs/run-libfuzzer.log` | `oss-crs run` output for the two stages |
| `logs/agent-validation-build.log` | The agent's last build of its harnesses |
| `results/povs/` | The 10 crash inputs (POVs) crs-libfuzzer saved |
| `results/crash_trace_readCOFFSymbols.txt` | Full Go trace from replaying POV `e88de57a...` |
| `results/pov_replay.txt` | One replay of each POV: exit code, kind of crash, first GoReSym frame |

## CRS changes

**crs-harness-gen-claude-code** listed C, C++ and JVM targets. The patch:
- adds `go` to `oss-crs/crs.yaml`;
- adds `agents/sections/lang_go.md`, a Go section for the agent's instructions,
  which `agents/claude_code.py` loads when the target language is Go. It says:
  write a native `func FuzzXxx(f *testing.F)` test inside the package being
  fuzzed, build it with `compile_native_go_fuzzer` (not `compile_go_fuzzer`), keep
  the `go-118-fuzz-build` shim, and treat a panic inside the target package as a
  finding rather than filtering it out in the harness;
- adds a slot for that section to the agent's instructions, and rewords three lines
  that assumed C headers and `.c`/`.cc` harness files.

**crs-libfuzzer** listed only C. Adding `go` was enough, because OSS-Fuzz's Go
build already produces libFuzzer binaries.

## Results

**Stage 1** (run `agentpoc-hg2`): the agent finished in 18.7 minutes (52 turns),
exited 0 and submitted two harnesses. At API prices its model usage came to about
$1.41 (see "Usage").

| Harness | File | What it calls |
|---|---|---|
| `fuzz_objfile` | `objfile/fuzz_objfile_test.go` | the unexported `openElf`, `openPE` and `openMacho`, then `pcln_scan` and `moduledata_scan` on each result |
| `fuzz_buildinfo` | `buildinfo/fuzz_buildinfo_test.go` | `buildinfo.Read` on the input bytes |

It also added both `compile_native_go_fuzzer` lines to `build.sh` and changed the
`Dockerfile`. Its last build returned 0 with both binaries present (11 MB and 13 MB).

**Stage 2** (run `agentlf-objfile`): crs-libfuzzer saved **10 POVs** and 31 seeds
in 300 seconds. `fuzz_buildinfo` was not fuzzed.

**Triage, by hand.** `results/pov_replay.txt` replays each POV once against the
stage 2 build of `fuzz_objfile`:
- 5 of 10 crash, all out of memory. In earlier replays 4 or 5 crashed, so the
  result is flaky.
- 2 print a Go stack trace. Both fail in `readCOFFSymbols` in GoReSym's copy of
  `debug/pe`.
- The other 3 hit libFuzzer's RSS limit (`-rss_limit_mb=2560`) before Go prints a
  trace, so where they allocate is not confirmed.

The cause, at `debug/pe/symbol.go:38`:

```go
syms := make([]COFFSymbol, fh.NumberOfSymbols)
```

`NumberOfSymbols` is a 32-bit field of the PE file header, used without a limit.
POV `e88de57a...` is 121 bytes. go-118-fuzz-build turns it into a 101-byte `data`
argument, and `readCOFFSymbols` then asks for 42,681,876,460 bytes (about 42.7 GB).
The trace is in `results/crash_trace_readCOFFSymbols.txt`.

This is not a new bug. GoReSym carries an old copy of Go's `debug/pe`, and
upstream Go has since fixed this function: it sizes the slice with
`saferio.SliceCap` and returns "too many symbols; file may be corrupt". The line is
unchanged in GoReSym's last commit, `c12751d`. No GoReSym issue tracks it (#51 and
#61 are out-of-memory errors on large real binaries, a different cause), and the
repository is archived, so there is nothing to report.

## Things that went wrong, and what the agent did

From `logs/agent-transcript.md`:

1. **No source in the agent's build.** My `input-fuzz-proj/goresym/Dockerfile`
   only creates an empty `$SRC/GoReSym`, because `oss-crs build-target` copies the
   target source into it. The agent's builds go through `libCRS build-project`,
   which applies the agent's changes as a patch to the source already in the
   target image, and that image had none. The build failed with `go.mod file not
   found`. The agent changed the Dockerfile to `git clone --depth=1` GoReSym from
   GitHub, and the build got further.
   - The difference between the two build paths is worth checking with the
     OSS-CRS maintainers. I have not reported it.
   - The clone fetched GoReSym's latest commit, `c12751d`, two commits after the
     target (`fa3f057` makes a small change to each of `objfile/elf.go`, `macho.go`
     and `pe.go`; `c12751d` only edits the README). So the agent's validation build
     used slightly newer code than stage 2.
2. **First harness in package `main`.** The agent first wrote `FuzzGoReSym` in the
   `main` package, which `compile_native_go_fuzzer` cannot build because a `main`
   package cannot be imported. It moved to the `objfile` and `buildinfo` packages.
3. **Smoke run could not start.** The built harnesses need `GLIBC_2.38`, which the
   agent's container does not have, so the agent could not run them for the 20
   seconds its instructions ask. It fell back to checking that the binaries exist,
   which the CRS's instructions allow. So nothing ran the harnesses until stage 2.
4. **Wrong licence header.** The agent began both files with "Copyright 2024 The
   GoReSym Authors ... BSD-style license". GoReSym is MIT-licensed (Mandiant), and
   its `objfile` code comes from Go, which is BSD-licensed. The files are kept as
   the agent wrote them; a reviewer would need to fix this.

For stage 2 I changed the agent's `Dockerfile` from `git clone` back to `mkdir`
(`stage2-fuzz-proj/`), so the build used exactly the source given with
`--target-source-path`: the `722897e` snapshot plus the agent's two files.

## Usage

Claude Code's own count for the stage 1 agent:

| Model | Input | Output | Cache read | Cache write |
|---|---|---|---|---|
| claude-sonnet-4-6 | 54 | 20,005 | 1,989,386 | 90,879 |
| claude-haiku-4-5 | 107 | 5,051 | 653,979 | 64,400 |

At API prices that is about $1.41. The run used a Claude subscription token, so it
counted against the plan's usage limits and was not billed per token. A first
attempt, stopped early to lower the time cap from 60 to 30 minutes, used roughly
$0.25 to $0.30 more.

## Limits

- One run, with no baseline. I did not run the agent without the Go section, or
  compare it with a harness written by hand, so this does not show that the Go
  section helps.
- The hand-offs (agent output to stage 2 input) and the triage were done by hand.
  OSS-CRS's own crash reproduction (`libCRS run-pov`) was not used and is untested
  for Go.
- Only `fuzz_objfile` was fuzzed, for 5 minutes.
- The crash is a known bug, fixed in Go and left in GoReSym's old copy of
  `debug/pe`, found by fuzzing a whole-file parser. It is not a new vulnerability.
- The agent never ran its own harnesses (item 3 above).

## Commands

Run from an OSS-CRS checkout. `<agent-poc>`, `<go-probe>` and `<oss-crs>` in the
compose files and logs stand for local folders; the token is read from a file
outside any repository.

```bash
# Stage 1: harness generation
uv run oss-crs prepare --compose-file compose/compose-harness-gen.yaml --work-dir WORK
uv run oss-crs build-target --compose-file compose/compose-harness-gen.yaml --work-dir WORK \
  --fuzz-proj-path input-fuzz-proj/goresym --target-source-path GORESYM_SNAPSHOT \
  --build-id agentpoc
CLAUDE_CODE_OAUTH_TOKEN="$(cat TOKEN_FILE)" \
uv run oss-crs run --compose-file compose/compose-harness-gen.yaml --work-dir WORK \
  --fuzz-proj-path input-fuzz-proj/goresym --target-source-path GORESYM_SNAPSHOT \
  --build-id agentpoc --run-id agentpoc-hg2
# The agent's bundle is under
# WORK/crs_compose/*/address/runs/agentpoc-hg2-*/crs/crs-harness-gen-claude-code/*/LOG_DIR/OSS_CRS_UNHARNESSED/agent/

# Stage 2: GORESYM_PLUS_HARNESSES is the snapshot with the agent's two files committed
uv run oss-crs prepare --compose-file compose/compose-libfuzzer.yaml --work-dir WORK2
uv run oss-crs build-target --compose-file compose/compose-libfuzzer.yaml --work-dir WORK2 \
  --fuzz-proj-path stage2-fuzz-proj/goresym --target-source-path GORESYM_PLUS_HARNESSES \
  --build-id agentlf
uv run oss-crs run --compose-file compose/compose-libfuzzer.yaml --work-dir WORK2 \
  --fuzz-proj-path stage2-fuzz-proj/goresym --target-source-path GORESYM_PLUS_HARNESSES \
  --target-harness fuzz_objfile --timeout 300 \
  --build-id agentlf --run-id agentlf-objfile --early-exit

# Replay one POV against the stage 2 build
GOMEMLIMIT=512MiB BUILD_OUT_DIR/build/fuzz_objfile -rss_limit_mb=2560 results/povs/e88de57ab0608fcc3fad9c80b37cd397
```

Not included: Claude Code's raw stream-json log, which also holds account and
rate-limit details. `logs/agent-transcript.md` is rendered from it.
