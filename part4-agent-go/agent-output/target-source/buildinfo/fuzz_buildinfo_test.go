// Copyright 2024 The GoReSym Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license.

package buildinfo

import (
	"bytes"
	"testing"
)

// FuzzBuildInfo exercises the buildinfo.Read parser with arbitrary bytes.
// This targets the format-detection logic (ELF/PE/Mach-O/Plan9/XCOFF) and
// the Go build info magic scan + varint string decoding path.
func FuzzBuildInfo(f *testing.F) {
	// Seed: Go build info magic with 8-byte pointer size, little-endian flag
	f.Add([]byte("\xff Go buildinf:\x08\x00"))
	// Seed: ELF64 little-endian
	f.Add([]byte("\x7fELF\x02\x01\x01\x00"))
	// Seed: PE/COFF magic
	f.Add([]byte("MZ\x90\x00\x03\x00\x00\x00"))
	// Seed: Mach-O 64-bit little-endian
	f.Add([]byte("\xcf\xfa\xed\xfe"))
	// Seed: Plan9 obj magic
	f.Add([]byte("\x00\x00\x01\xeb"))
	// Seed: empty
	f.Add([]byte{})

	f.Fuzz(func(t *testing.T, data []byte) {
		r := bytes.NewReader(data)
		// Ignore all errors — we only care about panics / crashes.
		_, _ = Read(r)
	})
}
