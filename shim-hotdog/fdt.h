#pragma once
#include <stdint.h>

/* Read a u32/u64 (cell-size agnostic) property of /chosen. Returns 0 if absent. */
int fdt_chosen_u64(uintptr_t fdt, const char *prop, uint64_t *out);

/* Bytes from 'base' to the end of the /memory range containing it (0: none). */
uint64_t fdt_mem_from(uintptr_t fdt, uint64_t base);

/* Call cb(addr, size, arg) for every /memory range; returns how many. */
uint64_t fdt_mem_walk(uintptr_t fdt, uint64_t base, void (*cb)(uint64_t, uint64_t, void *), void *arg);

/* Overwrite an existing /chosen property in place (same 4- or 8-byte length). */
int fdt_chosen_set_u64(uintptr_t fdt, const char *prop, uint64_t v);
