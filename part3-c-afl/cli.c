/* buildinfo-dump: print the Go version and module path from a build-info block.
 * Usage: buildinfo-dump FILE
 * Make FILE with: objcopy -O binary --only-section=.go.buildinfo GO_BINARY FILE
 * AFL++ can fuzz this program as it is, by passing each test input as FILE. */
#include <stdio.h>
#include <stdlib.h>

#include "buildinfo.h"

int main(int argc, char **argv)
{
	static uint8_t buf[1 << 20];
	struct buildinfo bi;
	size_t len;
	FILE *f;

	if (argc != 2) {
		fprintf(stderr, "usage: %s FILE\n", argv[0]);
		return 2;
	}
	f = fopen(argv[1], "rb");
	if (f == NULL) {
		perror(argv[1]);
		return 2;
	}
	len = fread(buf, 1, sizeof(buf), f);
	fclose(f);

	/* Copy into a buffer of the exact size, so a read past the end of the
	 * data is a read past the end of an allocation, which ASan can see. */
	uint8_t *data = malloc(len ? len : 1);
	if (data == NULL)
		return 2;
	for (size_t i = 0; i < len; i++)
		data[i] = buf[i];

	if (parse_buildinfo(data, len, &bi) != 0) {
		printf("not a supported Go build-info block\n");
		free(data);
		return 1;
	}
	printf("pointer size: %d\ngo version:   %s\nmodule path:  %s\n",
	       bi.ptr_size, bi.version, bi.path);
	free(data);
	return 0;
}
