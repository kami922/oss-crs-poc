// Test cases for flag-byte-equality.yaml. Run: semgrep --test --metrics=off .
// "ruleid" marks a line the rule must flag; "ok" marks a line it must not.
package examples

const tflagExtraStar = 1 << 1

func cases(flag []byte, typeFlags uint8, count int) {
	// The PR #38 bug: true only when exactly bits 0 and 1 are set.
	// ruleid: flag-byte-equality
	if flag[0] == 3 {
	}

	// One bit compared with == is still wrong when other bits can be set.
	// ruleid: flag-byte-equality
	if typeFlags == 2 {
	}

	// ruleid: flag-byte-equality
	if flag[0] != 0x3 {
	}

	// The fix used in GoReSym master: a mask test.
	// ok: flag-byte-equality
	if flag[0]&(1<<1) != 0 {
	}

	// ok: flag-byte-equality
	if typeFlags&tflagExtraStar != 0 {
	}

	// Comparing with 0 means "no flags set", which is a valid exact test.
	// ok: flag-byte-equality
	if typeFlags == 0 {
	}

	// Not a flag value.
	// ok: flag-byte-equality
	if count == 3 {
	}
}
