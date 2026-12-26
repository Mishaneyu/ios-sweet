#pragma once
#include <stdint.h>
/* Boot the Android boot image in a GPT partition (any LUN); returns only on error. */
const char *android_boot(uintptr_t dtb, const char *part);
/* Kernel size in a boot image partition (to tell the shim from a real kernel). */
int android_kernel_size(const char *part, uint32_t *ksize);
const char *android_boot_at(uintptr_t dtb, const char *part, uint32_t blk);
int android_kernel_size_at(const char *part, uint32_t blk, uint32_t *ksize);
extern void (*android_pre_jump_hook)(void);
