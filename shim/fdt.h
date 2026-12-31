#pragma once
#include <stdint.h>

/* Read a u32/u64 (cell-size agnostic) property of /chosen. Returns 0 if absent. */
int fdt_chosen_u64(uintptr_t fdt, const char *prop, uint64_t *out);

/* Find the size of the /memory bank matching base. Returns 1 if found. */
int fdt_mem_bank_size(uintptr_t fdt, uint64_t base, uint64_t *size_out);
