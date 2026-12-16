// SPDX-License-Identifier: BSD-3-Clause

#include <cb_sysinfo.h>
#include <net.h>
#include <linux/errno.h>

static bool cb_header_valid(const struct cb_header *header)
{
	return header->table_bytes &&
	       ip_checksum_ok(header, sizeof(*header)) &&
	       compute_ip_checksum((void *)header + sizeof(*header),
				   header->table_bytes) == header->table_checksum;
}

long detect_coreboot_table_at(ulong start, ulong size)
{
	u32 *ptr, *end;

	size /= 4;
	for (ptr = (void *)start, end = ptr + size; ptr < end; ptr += 4) {
		if (*ptr == 0x4f49424c && /* "LBIO" */
		    cb_header_valid((struct cb_header *)ptr))
			return (long)ptr;
	}

	return -ENOENT;
}
