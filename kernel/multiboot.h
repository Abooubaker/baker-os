#ifndef BAKER_MULTIBOOT_H
#define BAKER_MULTIBOOT_H

#include <stddef.h>
#include <stdint.h>

#define MULTIBOOT_BOOTLOADER_MAGIC UINT32_C(0x2BADB002)
#define MULTIBOOT_INFO_FLAG_CMDLINE (UINT32_C(1) << 2)
#define MULTIBOOT_INFO_FLAG_MODULES (UINT32_C(1) << 3)
#define MULTIBOOT_INFO_FLAG_AOUT_SYMS (UINT32_C(1) << 4)
#define MULTIBOOT_INFO_FLAG_ELF_SHDR (UINT32_C(1) << 5)
#define MULTIBOOT_INFO_FLAG_MEMORY_MAP (UINT32_C(1) << 6)
#define MULTIBOOT_INFO_FLAG_DRIVES (UINT32_C(1) << 7)
#define MULTIBOOT_INFO_FLAG_CONFIG_TABLE (UINT32_C(1) << 8)
#define MULTIBOOT_INFO_FLAG_BOOT_LOADER_NAME (UINT32_C(1) << 9)
#define MULTIBOOT_INFO_FLAG_APM_TABLE (UINT32_C(1) << 10)
#define MULTIBOOT_INFO_FLAG_VBE (UINT32_C(1) << 11)
#define MULTIBOOT_INFO_FLAG_FRAMEBUFFER (UINT32_C(1) << 12)
#define MULTIBOOT_MEMORY_TYPE_USABLE UINT32_C(1)

/* Multiboot v1 information layout through the pre-framebuffer fields. */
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
    uint32_t drives_length;
    uint32_t drives_addr;
    uint32_t config_table;
    uint32_t boot_loader_name;
    uint32_t apm_table;
    uint32_t vbe_control_info;
    uint32_t vbe_mode_info;
    uint16_t vbe_mode;
    uint16_t vbe_interface_seg;
    uint16_t vbe_interface_off;
    uint16_t vbe_interface_len;
};

struct multiboot_module {
    uint32_t start;
    uint32_t end;
    uint32_t string;
    uint32_t reserved;
};

_Static_assert(offsetof(struct multiboot_info, mmap_length) == 44U,
               "Multiboot mmap_length must be at byte offset 44");
_Static_assert(offsetof(struct multiboot_info, mmap_addr) == 48U,
               "Multiboot mmap_addr must be at byte offset 48");
_Static_assert(sizeof(struct multiboot_info) == 88U,
               "Multiboot information prefix must be 88 bytes");
_Static_assert(sizeof(struct multiboot_module) == 16U,
               "Multiboot module descriptor must be 16 bytes");

static inline int multiboot_has_modules(const struct multiboot_info *info)
{
    return (info->flags & MULTIBOOT_INFO_FLAG_MODULES) != 0U
        && info->mods_count != 0U;
}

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
