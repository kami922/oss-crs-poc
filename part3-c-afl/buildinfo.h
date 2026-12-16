#ifndef BUILDINFO_H
#define BUILDINFO_H

#include <stddef.h>
#include <stdint.h>

#define BI_HEADER_SIZE 32
#define BI_FLAG_INLINE 0x2 /* flags bit 1: strings stored right after the header */

struct buildinfo {
	int ptr_size;      /* 4 or 8 */
	char version[32];  /* e.g. "go1.27.3" */
	char path[64];     /* main module path, e.g. "cmd/go" */
};

/* Parse a Go build-info block (the .go.buildinfo section of a Go binary).
 * Returns 0 on success, -1 if the data is not a build-info block we support. */
int parse_buildinfo(const uint8_t *data, size_t len, struct buildinfo *bi);

#endif
