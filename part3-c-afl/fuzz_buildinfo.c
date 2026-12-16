/* Fuzz harness: libFuzzer calls this function once per generated input.
 * The same file also builds for AFL++ (afl-clang-fast -fsanitize=fuzzer). */
#include <stddef.h>
#include <stdint.h>

#include "buildinfo.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	struct buildinfo bi;

	parse_buildinfo(data, size, &bi);
	return 0;
}
