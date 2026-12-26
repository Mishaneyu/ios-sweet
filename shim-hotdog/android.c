/*
 * Boot an Android boot image (header v0-v2, arm64 Image) from a UFS
 * partition, as ABL would have: kernel at a 2 MB-aligned base + text_offset,
 * ramdisk behind it, and ABL's own device tree (stock DTB with dtbo_a merged,
 * /memory, and /chosen bootargs built from this shim's header cmdline, which
 * is the stock OOS cmdline) with only linux,initrd-start/end moved.
 *
 * Everything lands at 0xc0000000+, which is plain RAM on the 7T Pro and
 * nowhere near ABL's carve-outs below 4 GB. MMU and caches are off here.
 */
#include <stdint.h>
#include "console.h"
#include "fdt.h"
#include "ufs.h"
#include "android.h"

/* Set by the caller: put shared hardware back as ABL left it. */
void (*android_pre_jump_hook)(void);
static void android_pre_jump(void) { ufs_release(); if (android_pre_jump_hook) android_pre_jump_hook(); }

#define STAGE		0xd0000000UL	/* the whole boot image is read here first */
#define STAGE_MAX	(256UL << 20)
#define KERNEL_BASE	0xc0000000UL	/* 2 MB aligned */
#define RAMDISK_PA	0xcc000000UL

struct boot_hdr {
	char magic[8];
	uint32_t kernel_size, kernel_addr, ramdisk_size, ramdisk_addr;
	uint32_t second_size, second_addr, tags_addr, page_size;
	uint32_t header_version, os_version;
};

static void copy(uintptr_t dst, uintptr_t src, uint64_t n)
{
	uint64_t i = 0;
	for (; i + 8 <= n; i += 8)
		*(volatile uint64_t *)(dst + i) = *(volatile uint64_t *)(src + i);
	for (; i < n; i++)
		*(volatile uint8_t *)(dst + i) = *(volatile uint8_t *)(src + i);
}

static uint64_t up(uint64_t v, uint64_t a) { return (v + a - 1) & ~(a - 1); }

static int is_android(const struct boot_hdr *h)
{
	static const char m[8] = { 'A', 'N', 'D', 'R', 'O', 'I', 'D', '!' };
	for (int i = 0; i < 8; i++)
		if (((volatile const char *)h->magic)[i] != m[i])
			return 0;
	return 1;
}

/* Size check only: is the kernel in this boot image the (small) shim itself? */
int android_kernel_size(const char *part, uint32_t *ksize)
{
	return android_kernel_size_at(part, 0, ksize);
}

int android_kernel_size_at(const char *part, uint32_t blk, uint32_t *ksize)
{
	unsigned lun;
	uint64_t first, last;
	if (ufs_find_part_any(part, &lun, &first, &last))
		return -1;
	if (first + blk > last)
		return -1;
	first += blk;
	if (ufs_read_lun(lun, first, 1, STAGE))
		return -2;
	const struct boot_hdr *h = (const struct boot_hdr *)STAGE;
	if (!is_android(h))
		return -3;
	*ksize = h->kernel_size;
	return 0;
}

const char *android_boot(uintptr_t dtb, const char *part)
{
	return android_boot_at(dtb, part, 0);
}

/* As android_boot, for a boot image that starts `blk` 4K blocks into the partition. */
const char *android_boot_at(uintptr_t dtb, const char *part, uint32_t blk)
{
	unsigned lun;
	uint64_t first, last;
	con_hex2("DTB", "at=", (uint32_t)dtb, "hi=", (uint32_t)(dtb >> 32));
	if (dtb >= KERNEL_BASE && dtb < STAGE + STAGE_MAX)
		return "ABL's device tree sits where the kernel goes";
	if (ufs_find_part_any(part, &lun, &first, &last))
		return "boot partition not found";
	if (first + blk > last)
		return "boot image offset past the partition";
	first += blk;
	con_hex2(part, "lun=", lun, "lba=", (uint32_t)first);
	if (ufs_read_lun(lun, first, 1, STAGE))
		return "boot image read error";
	const struct boot_hdr *h = (const struct boot_hdr *)STAGE;
	if (!is_android(h))
		return "no Android boot image there";
	uint32_t ps = h->page_size;
	if (h->header_version > 2 || (ps != 2048 && ps != 4096))
		return "unsupported boot header";
	uint64_t k_off = ps, r_off = ps + up(h->kernel_size, ps);
	uint64_t total = r_off + up(h->ramdisk_size, ps);
	if (total > STAGE_MAX || (total + 4095) / 4096 > last - first + 1)
		return "boot image larger than expected";
	if (ufs_read_lun(lun, first, (total + 4095) / 4096, STAGE))
		return "boot image read error";

	uintptr_t img = STAGE + k_off;
	if (*(volatile uint32_t *)(img + 0x38) != 0x644d5241)	/* "ARM\x64" */
		return "kernel is not an arm64 Image (compressed?)";
	uint64_t text_offset = *(volatile uint64_t *)(img + 8);
	uint64_t image_size = *(volatile uint64_t *)(img + 16);
	if (!image_size)
		image_size = h->kernel_size;
	/*
	 * A text_offset that is itself a RAM address is a UEFI FD behind a
	 * Linux header: its stub copies the FD there and jumps, so it can be
	 * loaded anywhere.
	 */
	uintptr_t kpa = text_offset >= 0x80000000UL ? KERNEL_BASE : KERNEL_BASE + text_offset;
	if (text_offset >= 0x80000000UL)
		image_size = h->kernel_size;
	if (kpa + image_size > RAMDISK_PA || RAMDISK_PA + h->ramdisk_size > STAGE)
		return "kernel or ramdisk too big for the layout";
	con_hex2("KERNEL", "size=", h->kernel_size, "text_off=", (uint32_t)text_offset);
	con_hex2("RAMDISK", "size=", h->ramdisk_size, "at=", (uint32_t)RAMDISK_PA);

	copy(kpa, img, h->kernel_size);
	copy(RAMDISK_PA, STAGE + r_off, h->ramdisk_size);
	if (!fdt_chosen_set_u64(dtb, "linux,initrd-start", RAMDISK_PA) ||
	    !fdt_chosen_set_u64(dtb, "linux,initrd-end", RAMDISK_PA + h->ramdisk_size))
		return "could not update /chosen initrd";

	con_str("BOOT", "jumping to the kernel");
	android_pre_jump();
	__asm__ volatile("dsb sy; ic iallu; dsb sy; isb" ::: "memory");
	__asm__ volatile("msr daifset, #0xf");
	register uint64_t x0 __asm__("x0") = dtb;
	register uint64_t x1 __asm__("x1") = 0;
	register uint64_t x2 __asm__("x2") = 0;
	register uint64_t x3 __asm__("x3") = 0;
	register uint64_t x4 __asm__("x4") = kpa;
	__asm__ volatile("br x4" :: "r"(x0), "r"(x1), "r"(x2), "r"(x3), "r"(x4) : "memory");
	__builtin_unreachable();
}
