#pragma once
#include <stdint.h>
void test_ufs(void);
/* Read-only: find a LUN 0 GPT partition by name (4K-block LBAs), read blocks to a physical address. */
int ufs_find_part(const char *name, uint64_t *first, uint64_t *last);
int ufs_read(uint64_t lba, uint64_t count, uintptr_t dst);
int ufs_find_part_any(const char *name, unsigned *lun, uint64_t *first, uint64_t *last);
int ufs_read_lun(unsigned lun, uint64_t lba, uint64_t count, uintptr_t dst);
void ufs_release(void);
