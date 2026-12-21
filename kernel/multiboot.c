#include "multiboot.h"

#define ENTRY_SIZE_BYTES UINT32_C(4)
#define MINIMUM_ENTRY_PAYLOAD UINT32_C(20)

static uint32_t read_le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0]
        | ((uint32_t)bytes[1] << 8)
        | ((uint32_t)bytes[2] << 16)
        | ((uint32_t)bytes[3] << 24);
}

static uint64_t read_le64(const uint8_t *bytes)
{
    return (uint64_t)read_le32(bytes)
        | ((uint64_t)read_le32(bytes + 4) << 32);
}

enum multiboot_memory_map_result multiboot_memory_map_next(
    const uint8_t *map,
    uint32_t map_length,
    uint32_t *offset,
    struct multiboot_memory_region *region)
{
    const uint8_t *entry;
    uint32_t remaining;
    uint32_t payload_size;

    if (offset == NULL || region == NULL || (map == NULL && map_length != 0U)) {
        return MULTIBOOT_MEMORY_MAP_INVALID;
    }
    if (*offset > map_length) {
        return MULTIBOOT_MEMORY_MAP_INVALID;
    }
    if (*offset == map_length) {
        return MULTIBOOT_MEMORY_MAP_END;
    }

    remaining = map_length - *offset;
    if (remaining < ENTRY_SIZE_BYTES) {
        return MULTIBOOT_MEMORY_MAP_INVALID;
    }

    entry = map + *offset;
    payload_size = read_le32(entry);
    if (payload_size < MINIMUM_ENTRY_PAYLOAD
        || payload_size > remaining - ENTRY_SIZE_BYTES) {
        return MULTIBOOT_MEMORY_MAP_INVALID;
    }

    region->base_address = read_le64(entry + 4);
    region->length = read_le64(entry + 12);
    region->type = read_le32(entry + 20);

    if (region->length == 0U
        || region->length > UINT64_MAX - region->base_address) {
        return MULTIBOOT_MEMORY_MAP_INVALID;
    }

    /* The bounds check above proves this addition cannot exceed map_length. */
    *offset += ENTRY_SIZE_BYTES + payload_size;
    return MULTIBOOT_MEMORY_MAP_ENTRY;
}
