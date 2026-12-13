// Dumps one file out of an MPQ archive. Built against the mpqfs that the game uses, so it
// understands the PKWARE imploded and encrypted entries that tools/mpqpack.py refuses.
//
// Usage: dump_mpq_file.exe <archive.mpq> <name\in\archive> <out.bin>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mpqfs/mpqfs.h>

int main(int argc, char **argv)
{
	if (argc != 4) {
		fprintf(stderr, "usage: %s <archive.mpq> <name> <out.bin>\n", argv[0]);
		return 1;
	}

	mpqfs_archive_t *archive = NULL;
	mpqfs_error_code rc = mpqfs_open(argv[1], &archive);
	if (rc != MPQFS_OK) {
		fprintf(stderr, "open failed: %s\n", mpqfs_error_message(rc));
		return 2;
	}

	void *data = NULL;
	size_t size = 0;
	rc = mpqfs_read_file(archive, argv[2], &data, &size);
	if (rc != MPQFS_OK) {
		fprintf(stderr, "read failed: %s\n", mpqfs_error_message(rc));
		mpqfs_close(archive);
		return 3;
	}

	FILE *out = fopen(argv[3], "wb");
	if (out == NULL) {
		fprintf(stderr, "cannot write %s\n", argv[3]);
		free(data);
		mpqfs_close(archive);
		return 4;
	}
	fwrite(data, 1, size, out);
	fclose(out);

	printf("%s: %zu bytes\n", argv[2], size);
	free(data);
	mpqfs_close(archive);
	return 0;
}
