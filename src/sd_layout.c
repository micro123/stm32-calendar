#include "sd_layout.h"
#include <stddef.h>
#include <string.h>

static uint32_t le32(const uint8_t *p)
{
	return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Recognize boot sector signatures only. Do not mount, repair, or format media. */
static const char *volume(const uint8_t *s)
{
	if (s[510] != 0x55 || s[511] != 0xaa || (s[0] != 0xeb && s[0] != 0xe9)) {
		return NULL;
	}
	if (!memcmp(s + 3, "EXFAT   ", 8)) {
		return "exFAT";
	}
	if (!memcmp(s + 3, "NTFS    ", 8)) {
		return "NTFS";
	}
	if (s[11] || s[12] != 2 || !s[13] || (s[13] & (s[13] - 1)) || !s[16]) {
		return NULL;
	}
	if (!memcmp(s + 82, "FAT32   ", 8)) {
		return "FAT32";
	}
	if (!memcmp(s + 54, "FAT16   ", 8)) {
		return "FAT16";
	}
	if (!memcmp(s + 54, "FAT12   ", 8)) {
		return "FAT12";
	}
	return NULL;
}

int sd_layout_read(struct sd_layout *info, uint32_t count, uint8_t *sector, sector_reader read,
		   void *ctx)
{
	*info = (struct sd_layout){.table = "UNKNOWN", .fs = "UNKNOWN"};
	int rc = read(ctx, 0, sector);
	if (rc) {
		return rc;
	}
	const char *fs = volume(sector);
	if (fs) {
		info->table = "DIRECT";
		info->fs = fs;
		return 0;
	}
	if (sector[510] != 0x55 || sector[511] != 0xaa) {
		return 0;
	}
	for (int i = 0; i < 4; i++) {
		const uint8_t *entry = sector + 446 + 16 * i;
		uint32_t start = le32(entry + 8), length = le32(entry + 12);
		if ((entry[0] && entry[0] != 0x80) || !entry[4] || !start || start >= count ||
		    !length || length > count - start) {
			continue;
		}
		if (entry[4] == 0xee) {
			info->table = "PROTECTIVE_MBR";
			return 0;
		}
		info->table = "MBR";
		info->start = start;
		rc = read(ctx, start, sector);
		if (rc) {
			return rc;
		}
		fs = volume(sector);
		if (fs) {
			info->fs = fs;
		}
		break;
	}
	return 0;
}
