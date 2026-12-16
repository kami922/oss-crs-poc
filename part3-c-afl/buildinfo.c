/*
 * Parse the build-info block that the Go linker writes into every Go binary
 * (ELF section .go.buildinfo). Layout, Go 1.18 and later:
 *
 *   0..13   magic "\xff Go buildinf:"
 *   14      pointer size (4 or 8)
 *   15      flags; bit 1 (0x2) set = strings stored inline after the header
 *   16..31  unused in the inline format
 *   32..    varint length + Go version, then varint length + module info
 *
 * Module info is text between two 16-byte markers. Its line "path\t<module>\n"
 * names the main module.
 *
 * PRACTICE TARGET for learning AFL++, libFuzzer and GDB (see NOTES.md).
 * buildinfo.c.orig is the first version, written the quick way: it trusted
 * lengths read from the file. This version has the three fixes (marked
 * "fix 1" to "fix 3") that the fuzzers led to.
 */
#include <string.h>

#include "buildinfo.h"

static const uint8_t magic[14] = "\xff Go buildinf:";

/* Read an unsigned varint (same encoding as Go's binary.Uvarint).
 * Returns the position after it, or NULL if the input ends first. */
static const uint8_t *read_uvarint(const uint8_t *p, const uint8_t *end, uint64_t *out)
{
	uint64_t x = 0;

	for (int shift = 0; p < end && shift < 64; shift += 7) {
		uint8_t b = *p++;

		x |= (uint64_t)(b & 0x7f) << shift;
		if (b < 0x80) {
			*out = x;
			return p;
		}
	}
	return NULL;
}

int parse_buildinfo(const uint8_t *data, size_t len, struct buildinfo *bi)
{
	const uint8_t *p, *end = data + len;
	uint64_t n;

	memset(bi, 0, sizeof(*bi));
	if (len < BI_HEADER_SIZE || memcmp(data, magic, sizeof(magic)) != 0)
		return -1;
	bi->ptr_size = data[14];
	if (!(data[15] & BI_FLAG_INLINE))
		return -1; /* pre-1.18 format stores pointers instead: not supported */

	/* Go version */
	p = read_uvarint(data + BI_HEADER_SIZE, end, &n);
	if (p == NULL || n >= sizeof(bi->version) || n > (uint64_t)(end - p))
		return -1; /* fix 1: the length must fit in what is left of the input */
	memcpy(bi->version, p, n);
	p += n;

	/* Module info: skip the 16-byte start marker, then find "path\t" */
	p = read_uvarint(p, end, &n);
	if (p == NULL)
		return 0; /* no module info, e.g. built outside a module */
	if (n > (uint64_t)(end - p))
		return -1; /* fix 2: same check for the module info length */
	const uint8_t *mod_end = p + n;

	for (const uint8_t *q = p + 16; q + 5 < mod_end; q++) {
		if (memcmp(q, "path\t", 5) == 0) {
			size_t i = 0;

			/* fix 3: stop at the buffer size, keeping a byte for '\0';
			 * a longer path is cut short instead of overflowing */
			for (q += 5; q < mod_end && *q != '\n' && i < sizeof(bi->path) - 1; q++)
				bi->path[i++] = *q;
			bi->path[i] = '\0';
			break;
		}
	}
	return 0;
}
