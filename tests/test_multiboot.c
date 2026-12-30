#include "multiboot.h"

#include <stdio.h>

static unsigned int failures;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__,          \
                    #condition);                                                \
            ++failures;                                                         \
        }                                                                       \
    } while (0)

static void write_le32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static void write_le64(uint8_t *bytes, uint64_t value)
{
    write_le32(bytes, (uint32_t)value);
    write_le32(bytes + 4, (uint32_t)(value >> 32));
}

static void append_entry(uint8_t *map,
                         size_t *used,
                         uint32_t payload_size,
                         uint64_t base,
                         uint64_t length,
                         uint32_t type)
{
    write_le32(map + *used, payload_size);
    write_le64(map + *used + 4, base);
    write_le64(map + *used + 12, length);
    write_le32(map + *used + 20, type);
    *used += (size_t)payload_size + 4U;
}

static void test_valid_standard_and_extended_entries(void)
{
    uint8_t map[52] = {0};
    size_t used = 0;
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    append_entry(map, &used, 20, UINT64_C(0), UINT64_C(0x9FC00), 1);
    append_entry(map, &used, 24, UINT64_C(0x9FC00), UINT64_C(0x400), 2);

    CHECK(multiboot_memory_map_next(map, (uint32_t)used, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_ENTRY);
    CHECK(offset == 24U);
    CHECK(region.base_address == 0U);
    CHECK(region.length == UINT64_C(0x9FC00));
    CHECK(region.type == MULTIBOOT_MEMORY_TYPE_USABLE);

    CHECK(multiboot_memory_map_next(map, (uint32_t)used, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_ENTRY);
    CHECK(offset == (uint32_t)used);
    CHECK(region.base_address == UINT64_C(0x9FC00));
    CHECK(region.length == UINT64_C(0x400));
    CHECK(region.type == 2U);

    CHECK(multiboot_memory_map_next(map, (uint32_t)used, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_END);
}

static void test_empty_map(void)
{
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    CHECK(multiboot_memory_map_next(NULL, 0, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_END);
}

static void test_invalid_arguments(void)
{
    uint8_t map[4] = {0};
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    CHECK(multiboot_memory_map_next(map, 4, NULL, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
    CHECK(multiboot_memory_map_next(map, 4, &offset, NULL)
          == MULTIBOOT_MEMORY_MAP_INVALID);
    CHECK(multiboot_memory_map_next(NULL, 4, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
    offset = 5;
    CHECK(multiboot_memory_map_next(map, 4, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
}

static void test_truncated_size_and_entry(void)
{
    uint8_t map[24] = {0};
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    CHECK(multiboot_memory_map_next(map, 3, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
    write_le32(map, 20);
    CHECK(multiboot_memory_map_next(map, 23, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
}

static void test_short_and_oversized_payloads(void)
{
    uint8_t map[24] = {0};
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    write_le32(map, 19);
    CHECK(multiboot_memory_map_next(map, 24, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
    write_le32(map, UINT32_MAX);
    CHECK(multiboot_memory_map_next(map, 24, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
}

static void test_zero_length_region(void)
{
    uint8_t map[24] = {0};
    size_t used = 0;
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    append_entry(map, &used, 20, UINT64_C(0x1000), UINT64_C(0), 1);
    CHECK(multiboot_memory_map_next(map, (uint32_t)used, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
}

static void test_region_address_overflow(void)
{
    uint8_t map[24] = {0};
    size_t used = 0;
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    append_entry(map, &used, 20, UINT64_MAX - UINT64_C(1), UINT64_C(2), 1);
    CHECK(multiboot_memory_map_next(map, (uint32_t)used, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
}

static void test_trailing_bytes_after_valid_entry(void)
{
    uint8_t map[27] = {0};
    size_t used = 0;
    uint32_t offset = 0;
    struct multiboot_memory_region region;

    append_entry(map, &used, 20, UINT64_C(0x1000), UINT64_C(0x1000), 1);
    CHECK(multiboot_memory_map_next(map, 27, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_ENTRY);
    CHECK(offset == 24U);
    CHECK(multiboot_memory_map_next(map, 27, &offset, &region)
          == MULTIBOOT_MEMORY_MAP_INVALID);
}

static void test_inactive_module_fields_are_ignored(void)
{
    struct multiboot_info info = {0};

    info.mods_count = 7;
    info.mods_addr = UINT32_C(0xDEADBEEC);
    CHECK(!multiboot_has_modules(&info));

    info.flags = MULTIBOOT_INFO_FLAG_MODULES;
    CHECK(multiboot_has_modules(&info));
    info.mods_count = 0;
    CHECK(!multiboot_has_modules(&info));
}

int main(void)
{
    test_valid_standard_and_extended_entries();
    test_empty_map();
    test_invalid_arguments();
    test_truncated_size_and_entry();
    test_short_and_oversized_payloads();
    test_zero_length_region();
    test_region_address_overflow();
    test_trailing_bytes_after_valid_entry();
    test_inactive_module_fields_are_ignored();

    if (failures != 0U) {
        fprintf(stderr, "%u Multiboot parser checks failed\n", failures);
        return 1;
    }

    puts("PASS: Multiboot memory-map parser unit tests");
    return 0;
}
