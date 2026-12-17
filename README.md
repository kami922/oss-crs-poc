# OSS-CRS proofs of concept

Small fuzzing and static-analysis exercises I did in December 2026 while applying
to the OpenSSF OSS-CRS mentorship (LFX, Winter 2027). Each part has a notes file
with the commands, the results and the limits.

| Part | What | Where |
|---|---|---|
| 1 | A native Go fuzz test for GoReSym's `parseRtypeGeneric` found a panic on a 1-byte input; fixed with a length check | [kami922/GoReSym, branch `fuzz-poc`](https://github.com/kami922/GoReSym/tree/fuzz-poc), see `FUZZ_POC_NOTES.md` |
| 2 | A semgrep rule for the flags comparison bug that got GoReSym PR #38 reverted | [`part2-semgrep/`](part2-semgrep/) |
| 3 | A small C parser fuzzed with libFuzzer and AFL++, crashes debugged in GDB, three bugs fixed; then packaged as an OSS-Fuzz project and run through OSS-CRS, whose crs-libfuzzer found 216 crash inputs that all replay clean on the fixed code | [`part3-c-afl/`](part3-c-afl/) |
| 4 | An LLM agent (Claude Code in crs-harness-gen-claude-code, with Go support I added) wrote two fuzz harnesses for GoReSym inside OSS-CRS; crs-libfuzzer then found an out-of-memory crash with one of them, a known bug in GoReSym's old copy of `debug/pe` | [`part4-agent-go/`](part4-agent-go/) |

Part 1 lives in my GoReSym fork because Mandiant archived the upstream repository
in December 2026.

The parser in Part 3 is a practice target written for this exercise. Its first
version, kept as `buildinfo.c.orig`, trusts length fields read from the file.

Tools: Go 1.27.3, semgrep 1.189.0, clang 21 with libFuzzer and AddressSanitizer,
AFL++ and GDB 17.1, and in Part 4 Claude Code 2.1.92 with Claude Sonnet 4.6, on
Ubuntu 26.04.
