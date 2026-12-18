/*
 * Read-only PMIC key state for the boot menu (PM8150, SPMI observer EXT_READL,
 * as bsd/dev/sweet_keys.c in the kernel): power = PON RT_STS bit 0,
 * volume up = PM8150 GPIO6 (active low), volume down = PM8150 GPIO7 (active low,
 * OnePlus) or PON RESIN (bit 1). MMU off: plain physical MMIO.
 */
#include <stdint.h>
#include "keys.h"

#define SP_CORE	0x0c440000UL
#define SP_CFG	0x0c40a000UL
#define SP_OBS	0x0e600000UL
#define NO_APID	0xffffu

static uint32_t rd(uintptr_t a) { uint32_t v = *(volatile uint32_t *)a; __asm__ volatile("dmb oshld" ::: "memory"); return v; }

static uint64_t now(void) { uint64_t t; __asm__ volatile("isb; mrs %0, cntpct_el0" : "=r"(t)); return t; }

static unsigned n_apid;
static uint16_t ap_pon = NO_APID, ap_g6 = NO_APID, ap_g7 = NO_APID;

static uint16_t find_apid(unsigned ppid)
{
	uint16_t found = NO_APID;
	for (unsigned i = 0; i < n_apid; i++) {
		uint32_t map = rd(SP_CORE + 0x900 + 4 * i);
		if (!map || ((map >> 8) & 0xfff) != ppid)
			continue;
		unsigned owner = rd(SP_CFG + 0x700 + 4 * i) & 7;
		if (found == NO_APID || owner == 0)
			found = (uint16_t)i;
	}
	return found;
}

static int spmi_read(uint16_t apid, unsigned addr, uint8_t *out)
{
	if (apid == NO_APID)
		return -1;
	uintptr_t ch = SP_OBS + 0x80UL * apid;
	*(volatile uint32_t *)ch = (1u << 27) | ((addr & 0xff) << 4);	/* EXT_READL, 1 byte */
	__asm__ volatile("dsb osh" ::: "memory");
	uint64_t t0 = now();
	while (now() - t0 < 19200 * 2) {	/* 2 ms */
		uint32_t st = rd(ch + 0x08);
		if (st & 1) {
			if (st & 0x0e)
				return -1;
			*out = (uint8_t)rd(ch + 0x18);
			return 0;
		}
	}
	return -1;
}

int keys_init(void)
{
	uint32_t ver = rd(SP_CORE);
	n_apid = rd(SP_CORE + 4) & 0x7ff;
	if (ver < 0x50000000u || ver >= 0x70000000u || !n_apid || n_apid > 512)
		return -1;
	ap_pon = find_apid(0x008);	/* SID 0, PON 0x0800 */
	ap_g6 = find_apid(0x0c5);	/* SID 0, GPIO6 0xc500 */
	ap_g7 = find_apid(0x0c6);	/* SID 0, GPIO7 0xc600 */
	return ap_pon == NO_APID ? -2 : 0;
}

unsigned keys_read(void)
{
	unsigned k = 0;
	uint8_t v;
	if (!spmi_read(ap_pon, 0x10, &v)) {
		if (v & 1)
			k |= KEY_POWER;
		if (v & 2)
			k |= KEY_DOWN;
	}
	if (!spmi_read(ap_g6, 0x10, &v) && !(v & 1))
		k |= KEY_UP;
	if (!spmi_read(ap_g7, 0x10, &v) && !(v & 1))
		k |= KEY_DOWN;
	return k;
}
