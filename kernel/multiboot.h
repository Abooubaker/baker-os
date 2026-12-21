#ifndef BAKER_MULTIBOOT_H
#define BAKER_MULTIBOOT_H

#include <stddef.h>
#include <stdint.h>

#define MULTIBOOT_BOOTLOADER_MAGIC UINT32_C(0x2BADB002)
#define MULTIBOOT_INFO_FLAG_MEMORY_MAP (UINT32_C(1) << 6)
#define MULTIBOOT_MEMORY_TYPE_USABLE UINT32_C(1)

/* Multiboot v1 information layout through the memory-map fields. */
struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
};

_Static_assert(offsetof(struct multiboot_info, mmap_length) == 44U,
               "Multiboot mmap_length must be at byte offset 44");
_Static_assert(offsetof(struct multiboot_info, mmap_addr) == 48U,
               "Multiboot mmap_addr must be at byte offset 48");
_Static_assert(sizeof(struct multiboot_info) == 52U,
               "Multiboot information prefix must be 52 bytes");

struct multiboot_memory_region {
    uint64_t base_address;
    uint64_t length;
    uint32_t type;
};

enum multiboot_memory_map_result {
    MULTIBOOT_MEMORY_MAP_INVALID = -1,
    MULTIBOOT_MEMORY_MAP_ENTRY = 0,
    MULTIBOOT_MEMORY_MAP_END = 1
};

/*
 * Decode one variable-sized Multiboot memory-map entry.
 * The caller owns the buffer and cursor; map_length must be the exact number of
 * accessible bytes. No allocation or libc is required.
 */
enum multiboot_memory_map_result multiboot_memory_map_next(
    const uint8_t *map,
    uint32_t map_length,
    uint32_t *offset,
    struct multiboot_memory_region *region);

#endif
