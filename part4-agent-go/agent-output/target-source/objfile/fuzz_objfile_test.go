// Copyright 2024 The GoReSym Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license.

package objfile

import (
	"bytes"
	"testing"
)

// FuzzObjfile exercises the low-level binary format parsers inside the objfile
// package directly: ELF, PE, and Mach-O open + pclntab scan + module data scan.
// Using the internal (unexported) entry points lets the fuzzer reach deeper
// parsing code than the public Open() API.
func FuzzObjfile(f *testing.F) {
	// ELF64 LE magic
	f.Add([]byte("\x7fELF\x02\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00"))
	// ELF32 BE magic
	f.Add([]byte("\x7fELF\x01\x02\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00"))
	// PE/COFF magic
	f.Add([]byte("MZ\x90\x00\x03\x00\x00\x00\x04\x00\x00\x00\xff\xff"))
	// Mach-O 64-bit LE magic
	f.Add([]byte("\xcf\xfa\xed\xfe\x07\x00\x00\x01"))
	// Mach-O 32-bit LE magic
	f.Add([]byte("\xce\xfa\xed\xfe\x07\x00\x00\x00"))
	// Mach-O 64-bit BE magic
	f.Add([]byte("\xfe\xed\xfa\xcf\x00\x00\x00\x07"))
	// empty / random bytes
	f.Add([]byte{})
	f.Add([]byte{0xde, 0xad, 0xbe, 0xef})

	f.Fuzz(func(t *testing.T, data []byte) {
		r := bytes.NewReader(data)

		// Try ELF
		if ef, err := openElf(r); err == nil {
			ch, err := ef.pcln_scan()
			if err == nil {
				for candidate := range ch {
					// drain — exercise pclntab scanning
					_ = candidate
				}
			}
			// Try module data scan with zero VA (safe default)
			_, _ = ef.moduledata_scan(0, true, true, nil)
		}

		// Try PE
		r.Seek(0, 0)
		if pf, err := openPE(r); err == nil {
			ch, err := pf.pcln_scan()
			if err == nil {
				for candidate := range ch {
					_ = candidate
				}
			}
			_, _ = pf.moduledata_scan(0, true, true, nil)
		}

		// Try Mach-O
		r.Seek(0, 0)
		if mf, err := openMacho(r); err == nil {
			ch, err := mf.pcln_scan()
			if err == nil {
				for candidate := range ch {
					_ = candidate
				}
			}
			_, _ = mf.moduledata_scan(0, true, true, nil)
		}
	})
}
