# Part 2: semgrep rule for the PR #38 bug

Written 16 December 2026, while preparing the OSS-CRS LFX application.

## Why

GoReSym PR #38 was merged and then reverted (revert commit `402bbea`). One of its
bugs was `if flag[0] == 3 {` in `objfile/objfile.go`. `flag[0]` is a byte of
bit flags. `== 3` is true only when bits 0 and 1 are both set and no other bit
is. A struct field that has a tag but is unexported has a different bit
pattern, so the check failed and the tag was skipped. The correct test is a
mask, `flag[0]&(1<<1) != 0`, which is what GoReSym master uses now.

The bug is a pattern, not a one-off: "a flags value compared with == against a
non-zero number". So it can be written as a static-analysis rule that finds it
before review.

## Files

| File | What it is |
|---|---|
| `flag-byte-equality.yaml` | The semgrep rule |
| `flag-byte-equality.go` | semgrep test file: 3 `ruleid` cases that must be flagged, 4 `ok` cases that must not |
| `NOTES.md` | This file |

## How the rule works

1. Match `X == N`, `X != N`, `X[i] == N`, `X[i] != N`.
2. Keep only matches where `X` is named like a flag value: the name ends in
   `flag` or `flags`, case ignored (`flag`, `tflag`, `typeFlags`, `_type.flags`).
3. Keep only matches where `N` is a non-zero integer literal. `flags == 0`
   ("no flag set") is a valid exact test, so it is not flagged.

Mask tests like `flags&bit != 0` do not match, because the left side of `!=`
is the expression `flags&bit`, whose name does not end in `flag`/`flags`.

## Results

| Run | Files scanned | Findings | Notes |
|---|---|---|---|
| `semgrep --test` on the test file | 1 | 7/7 cases correct | all `ruleid` flagged, no `ok` flagged |
| GoReSym at `49f4186` (PR #38 merged) | 87 | 2 | `objfile/objfile.go:934` and `:972`, both `flag[0] == 3`: the real bug |
| GoReSym master | 89 | 0 | master uses masks everywhere |
| Go 1.27.3 standard library (non-test, no testdata) | 3,947 | 1 | `cmd/link/internal/loadelf/ldelf.go:484`, `initEhdrFlags == 0x5000002`: a deliberate check that the whole ARM ELF header flags word equals one default value. Not a bug, so a false positive. |

The stdlib run took 30 s on 4 cores.

Limits seen:
- semgrep skips `*_test.go` by default. None of GoReSym's test files compare flags, so nothing was missed.
- 3 very large generated stdlib files timed out (`rewriteARM64.go`, `rewritegeneric.go`, `md5block.go`).
- semgrep 1.189.0 cannot parse Go's new generic methods (`math/rand/v2/rand.go:213`, `func (r *Rand) N[Int intType](n Int) Int`), so that file was only partly scanned.
- The rule works by name. A flags byte stored in a variable called `b` or `attr` is not caught.
- It will flag any deliberate exact comparison of a flags word, like the stdlib one above. Silence those with `// nosemgrep: flag-byte-equality`.

## Commands

```bash
cd /home/kami/OS/lfx/oss-crs-poc/part2-semgrep
semgrep --test --metrics=off .

# PR #38 and master, exported so the GoReSym checkout is not touched
S=/tmp/goresym-scan; mkdir -p $S/pr38 $S/master
git -C /home/kami/OS/GoReSym archive 49f4186 | tar -x -C $S/pr38
git -C /home/kami/OS/GoReSym archive master  | tar -x -C $S/master
semgrep --metrics=off --config flag-byte-equality.yaml $S/pr38
semgrep --metrics=off --config flag-byte-equality.yaml $S/master

# Go standard library
semgrep --metrics=off --config flag-byte-equality.yaml --exclude testdata "$(go env GOROOT)/src"
```

`--metrics=off` stops semgrep from sending usage data.

## Status

Nothing here touches GoReSym or any other repo; it is a standalone folder.
To remove it: `rm -rf /home/kami/OS/lfx/oss-crs-poc/part2-semgrep`.
