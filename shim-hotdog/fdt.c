/*
 * Just enough flattened-device-tree parsing to find what ABL put in
 * /chosen (initrd location). Big-endian, 4-byte aligned tokens.
 */
#include "fdt.h"

#define FDT_MAGIC	0xd00dfeed
#define FDT_BEGIN_NODE	1
#define FDT_END_NODE	2
#define FDT_PROP	3
#define FDT_NOP		4
#define FDT_END		9

static uint32_t be32(uintptr_t a)
{
	return __builtin_bswap32(*(volatile uint32_t *)a);
}

static int streq(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

static uintptr_t align4(uintptr_t a)
{
	return (a + 3) & ~3UL;
}

static uintptr_t skip_str(uintptr_t p)
{
	/* byte loads are fine on Device memory as long as they are aligned to 1 */
	while (*(volatile char *)p)
		p++;
	return p + 1;
}

int fdt_chosen_u64(uintptr_t fdt, const char *prop, uint64_t *out)
{
	if (!fdt || be32(fdt) != FDT_MAGIC)
		return 0;
	uintptr_t p = fdt + be32(fdt + 8);		/* off_dt_struct */
	uintptr_t strings = fdt + be32(fdt + 12);	/* off_dt_strings */
	int depth = 0, in_chosen = 0;

	for (;;) {
		uint32_t tok = be32(p);
		p += 4;
		switch (tok) {
		case FDT_BEGIN_NODE: {
			const char *name = (const char *)p;
			depth++;
			in_chosen = depth == 2 && streq(name, "chosen");
			p = align4(skip_str(p));
			break;
		}
		case FDT_END_NODE:
			if (in_chosen)
				return 0;
			depth--;
			break;
		case FDT_PROP: {
			uint32_t len = be32(p), nameoff = be32(p + 4);
			uintptr_t val = p + 8;
			if (in_chosen && streq((const char *)(strings + nameoff), prop)) {
				if (len == 4)
					*out = be32(val);
				else if (len == 8)
					*out = (uint64_t)be32(val) << 32 | be32(val + 4);
				else
					return 0;
				return 1;
			}
			p = align4(val + len);
			break;
		}
		case FDT_NOP:
			break;
		default:	/* FDT_END or garbage */
			return 0;
		}
	}
}

static int starts_with(const char *s, const char *prefix)
{
	while (*prefix)
		if (*s++ != *prefix++)
			return 0;
	return 1;
}

static uint64_t cells(uintptr_t p, uint32_t n)
{
	uint64_t v = 0;
	for (uint32_t i = 0; i < n; i++)
		v = v << 32 | be32(p + 4 * i);
	return v;
}

/*
 * The memory range (from ABL's /memory reg, all memory@ nodes) that contains
 * 'base': returns the bytes from base to the end of that range, 0 if none.
 */
uint64_t fdt_mem_from(uintptr_t fdt, uint64_t base)
{
	return fdt_mem_walk(fdt, base, 0, 0);
}

/*
 * Walk ABL's /memory ranges: with cb, call it for each (a, s) and return the
 * count; without, as fdt_mem_from.
 */
uint64_t fdt_mem_walk(uintptr_t fdt, uint64_t base, void (*cb)(uint64_t, uint64_t, void *), void *arg)
{
	uint64_t n = 0;
	if (!fdt || be32(fdt) != FDT_MAGIC)
		return 0;
	uintptr_t p = fdt + be32(fdt + 8);
	uintptr_t strings = fdt + be32(fdt + 12);
	uint32_t ac = 2, sc = 2;
	int depth = 0, in_mem = 0;

	for (;;) {
		uint32_t tok = be32(p);
		p += 4;
		switch (tok) {
		case FDT_BEGIN_NODE: {
			const char *name = (const char *)p;
			depth++;
			in_mem = depth == 2 && starts_with(name, "memory");
			p = align4(skip_str(p));
			break;
		}
		case FDT_END_NODE:
			depth--;
			in_mem = 0;
			if (depth == 0)
				return cb ? n : 0;
			break;
		case FDT_PROP: {
			uint32_t len = be32(p), nameoff = be32(p + 4);
			uintptr_t val = p + 8;
			const char *pn = (const char *)(strings + nameoff);
			if (depth == 1 && streq(pn, "#address-cells") && len == 4)
				ac = be32(val);
			else if (depth == 1 && streq(pn, "#size-cells") && len == 4)
				sc = be32(val);
			else if (in_mem && streq(pn, "reg") && ac && sc && ac <= 2 && sc <= 2) {
				uint32_t step = 4 * (ac + sc);
				for (uint32_t off = 0; off + step <= len; off += step) {
					uint64_t a = cells(val + off, ac);
					uint64_t s = cells(val + off + 4 * ac, sc);
					if (cb) {
						cb(a, s, arg);
						n++;
					} else if (base >= a && base < a + s)
						return a + s - base;
				}
			}
			p = align4(val + len);
			break;
		}
		case FDT_NOP:
			break;
		default:
			return 0;
		}
	}
}

/*
 * Overwrite a /chosen property in place, keeping its length (4 or 8 bytes).
 * Used to point linux,initrd-start/end at the ramdisk the menu loaded.
 */
int fdt_chosen_set_u64(uintptr_t fdt, const char *prop, uint64_t v)
{
	if (!fdt || be32(fdt) != FDT_MAGIC)
		return 0;
	uintptr_t p = fdt + be32(fdt + 8);
	uintptr_t strings = fdt + be32(fdt + 12);
	int depth = 0, in_chosen = 0;

	for (;;) {
		uint32_t tok = be32(p);
		p += 4;
		switch (tok) {
		case FDT_BEGIN_NODE: {
			const char *name = (const char *)p;
			depth++;
			in_chosen = depth == 2 && streq(name, "chosen");
			p = align4(skip_str(p));
			break;
		}
		case FDT_END_NODE:
			if (in_chosen)
				return 0;
			depth--;
			break;
		case FDT_PROP: {
			uint32_t len = be32(p), nameoff = be32(p + 4);
			uintptr_t val = p + 8;
			if (in_chosen && streq((const char *)(strings + nameoff), prop)) {
				volatile uint32_t *w = (volatile uint32_t *)val;
				if (len == 4) {
					if (v >> 32)
						return 0;
					w[0] = __builtin_bswap32((uint32_t)v);
				} else if (len == 8) {
					w[0] = __builtin_bswap32((uint32_t)(v >> 32));
					w[1] = __builtin_bswap32((uint32_t)v);
				} else {
					return 0;
				}
				return 1;
			}
			p = align4(val + len);
			break;
		}
		case FDT_NOP:
			break;
		default:
			return 0;
		}
	}
}
