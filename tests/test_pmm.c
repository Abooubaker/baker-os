#include "pmm.h"

#include <stdio.h>

struct test_map {
    uint8_t bytes[512];
    size_t length;
};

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

static void add_region(struct test_map *map,
                       uint64_t base,
                       uint64_t length,
                       uint32_t type)
{
    size_t offset = map->length;

    write_le32(map->bytes + offset, 20);
    write_le64(map->bytes + offset + 4, base);
    write_le64(map->bytes + offset + 12, length);
    write_le32(map->bytes + offset + 20, type);
    map->length += 24U;
}

static enum pmm_status initialize(struct pmm *pmm,
                                  const struct test_map *map,
                                  const struct pmm_range *reservations,
                                  size_t reservation_count)
{
    return pmm_initialize(pmm, map->bytes, (uint32_t)map->length,
                          reservations, reservation_count);
}

static void test_valid_initialization(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    add_region(&map, 0x1000, 0x4000, 1);
    add_region(&map, 0x2000, 0x1000, 2);
    add_region(&map, 0x4000, 0x1000, 99);

    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 2U);
    CHECK(pmm_free_frame_count(&pmm) == 2U);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0x1000U);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0x3000U);
}

static void test_empty_map(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_ERROR_EMPTY_MAP);
    CHECK(pmm_total_usable_frames(&pmm) == 0U);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_ERROR_NOT_INITIALIZED);
}

static void test_overlapping_regions(void)
{
    struct test_map map = {0};
    struct pmm pmm;

    /* Reserved entries win even when they appear before usable entries. */
    add_region(&map, 0x3000, 0x2000, 2);
    add_region(&map, 0, 0x5000, 1);
    add_region(&map, 0x2000, 0x5000, 1);

    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 5U);
    CHECK(pmm_free_frame_count(&pmm) == 5U);
}

static void test_adjacent_regions(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;
    uint32_t index;

    add_region(&map, 0x1000, 0x1000, 1);
    add_region(&map, 0x2000, 0x2000, 1);

    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 3U);
    for (index = 0; index < 3U; ++index) {
        CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
        CHECK(address == ((uint64_t)index + 1U) * PMM_FRAME_SIZE);
    }
}

static void test_unaligned_regions(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    add_region(&map, 0x1800, 0x4800, 1);
    add_region(&map, 0x2800, 0x1800, 2);
    add_region(&map, 0x6800, 0x0800, 1);

    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 2U);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0x4000U);
}

static void test_reserved_and_unknown_regions(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    add_region(&map, 0, 0x4000, 1);
    add_region(&map, 0x1000, 0x1000, 2);
    add_region(&map, 0x2000, 0x1000, 0);
    add_region(&map, 0x3000, 0x1000, 99);

    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 1U);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0U);
    CHECK(pmm_free_frame(&pmm, 0x1000) == PMM_ERROR_RESERVED_FRAME);
    CHECK(pmm_free_frame(&pmm, 0x2000) == PMM_ERROR_RESERVED_FRAME);
    CHECK(pmm_free_frame(&pmm, 0x3000) == PMM_ERROR_RESERVED_FRAME);
}

static void test_kernel_exclusion(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    struct pmm_range kernel = {0x1000, 0x2000};
    pmm_physical_address address = 0;

    add_region(&map, 0, 0x10000, 1);
    CHECK(initialize(&pmm, &map, &kernel, 1) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 14U);
    CHECK(pmm_free_frame(&pmm, 0x1000) == PMM_ERROR_RESERVED_FRAME);
    CHECK(pmm_free_frame(&pmm, 0x2000) == PMM_ERROR_RESERVED_FRAME);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0U);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0x3000U);
}

static void test_allocate_one_frame(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    add_region(&map, 0x1000, 0x1000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0x1000U);
    CHECK((address & (PMM_FRAME_SIZE - 1U)) == 0U);
    CHECK(pmm_free_frame_count(&pmm) == 0U);
}

static void test_allocate_multiple_frames(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;
    uint32_t index;

    add_region(&map, 0, 0x4000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    for (index = 0; index < 4U; ++index) {
        CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
        CHECK(address == (uint64_t)index * PMM_FRAME_SIZE);
        CHECK(pmm_free_frame_count(&pmm) == 3U - index);
    }
}

static void test_deallocation(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address first = 0;
    pmm_physical_address second = 0;

    add_region(&map, 0x1000, 0x2000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &first) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &second) == PMM_SUCCESS);
    CHECK(first == 0x1000U);
    CHECK(second == 0x2000U);
    CHECK(pmm_free_frame(&pmm, first) == PMM_SUCCESS);
    CHECK(pmm_free_frame_count(&pmm) == 1U);
    CHECK(pmm_allocate_frame(&pmm, &first) == PMM_SUCCESS);
    CHECK(first == 0x1000U);
    CHECK(pmm_free_frame_count(&pmm) == 0U);
}

static void test_double_free_detection(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    add_region(&map, 0, 0x1000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(pmm_free_frame(&pmm, address) == PMM_SUCCESS);
    CHECK(pmm_free_frame(&pmm, address) == PMM_ERROR_DOUBLE_FREE);
    CHECK(pmm_total_usable_frames(&pmm) == 1U);
    CHECK(pmm_free_frame_count(&pmm) == 1U);
}

static void test_invalid_free_detection(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    struct pmm_range reserved = {0x1000, 0x1000};

    add_region(&map, 0, 0x2000, 1);
    CHECK(initialize(&pmm, &map, &reserved, 1) == PMM_SUCCESS);
    CHECK(pmm_free_frame(&pmm, 1) == PMM_ERROR_INVALID_ADDRESS);
    CHECK(pmm_free_frame(&pmm, PMM_PHYSICAL_LIMIT)
          == PMM_ERROR_INVALID_ADDRESS);
    CHECK(pmm_free_frame(&pmm, 0x1000) == PMM_ERROR_RESERVED_FRAME);
    CHECK(pmm_free_frame(&pmm, 0) == PMM_ERROR_DOUBLE_FREE);
    CHECK(pmm_free_frame_count(&pmm) == 1U);
}

static void test_allocation_exhaustion(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;

    add_region(&map, 0, 0x2000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_ERROR_OUT_OF_MEMORY);
    CHECK(pmm_free_frame_count(&pmm) == 0U);
    CHECK(pmm_free_frame(&pmm, 0x1000) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == 0x1000U);
}

static void test_allocation_cycles(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    pmm_physical_address address = 0;
    uint32_t cycle;

    add_region(&map, 0x3000, 0x1000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    for (cycle = 0; cycle < 64U; ++cycle) {
        CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
        CHECK(address == 0x3000U);
        CHECK(pmm_free_frame_count(&pmm) == 0U);
        CHECK(pmm_free_frame(&pmm, address) == PMM_SUCCESS);
        CHECK(pmm_free_frame_count(&pmm) == 1U);
    }
    CHECK(pmm_total_usable_frames(&pmm) == 1U);
}

static void test_overflow_and_physical_limits(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    struct pmm_range reservation;
    pmm_physical_address address = 0;

    add_region(&map, UINT64_MAX - 1U, 2, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_ERROR_INVALID_MAP);

    map.length = 0;
    add_region(&map, 0, 0x1000, 1);
    reservation.base = UINT64_MAX - 0x1000U;
    reservation.length = 0x2000;
    CHECK(initialize(&pmm, &map, &reservation, 1)
          == PMM_ERROR_INVALID_RESERVATION);
    reservation.length = 0;
    CHECK(initialize(&pmm, &map, &reservation, 1)
          == PMM_ERROR_INVALID_RESERVATION);

    map.length = 0;
    add_region(&map, PMM_PHYSICAL_LIMIT, 0x1000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_ERROR_NO_MEMORY);

    map.length = 0;
    add_region(&map, UINT64_MAX - 0x1000U, 0x1000, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_ERROR_NO_MEMORY);

    map.length = 0;
    add_region(&map, PMM_PHYSICAL_LIMIT - PMM_FRAME_SIZE, PMM_FRAME_SIZE, 1);
    CHECK(initialize(&pmm, &map, NULL, 0) == PMM_SUCCESS);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_SUCCESS);
    CHECK(address == PMM_PHYSICAL_LIMIT - PMM_FRAME_SIZE);
}

static void test_accounting_consistency(void)
{
    struct test_map map = {0};
    struct pmm pmm;
    struct pmm_range reservations[2] = {
        {0x2000, 0x2000},
        {0x2000, 0x2000}
    };
    pmm_physical_address frames[3] = {0};
    uint32_t index;

    add_region(&map, 0, 0xA000, 1);
    CHECK(initialize(&pmm, &map, reservations, 2) == PMM_SUCCESS);
    CHECK(pmm_total_usable_frames(&pmm) == 8U);
    CHECK(pmm_free_frame_count(&pmm) == 8U);

    for (index = 0; index < 3U; ++index) {
        CHECK(pmm_allocate_frame(&pmm, &frames[index]) == PMM_SUCCESS);
    }
    CHECK(pmm_total_usable_frames(&pmm) == 8U);
    CHECK(pmm_free_frame_count(&pmm) == 5U);
    CHECK(pmm_free_frame(&pmm, frames[1]) == PMM_SUCCESS);
    CHECK(pmm_free_frame_count(&pmm) == 6U);
    CHECK(pmm_free_frame(&pmm, frames[1]) == PMM_ERROR_DOUBLE_FREE);
    CHECK(pmm_free_frame(&pmm, 0x2000) == PMM_ERROR_RESERVED_FRAME);
    CHECK(pmm_total_usable_frames(&pmm) == 8U);
    CHECK(pmm_free_frame_count(&pmm) == 6U);
}

static void test_invalid_arguments(void)
{
    struct test_map map = {0};
    struct pmm pmm = {0};
    pmm_physical_address address = 0;

    add_region(&map, 0, 0x1000, 1);
    CHECK(pmm_initialize(NULL, map.bytes, 24, NULL, 0)
          == PMM_ERROR_INVALID_ARGUMENT);
    CHECK(pmm_initialize(&pmm, NULL, 24, NULL, 0)
          == PMM_ERROR_INVALID_ARGUMENT);
    CHECK(pmm_initialize(&pmm, map.bytes, 24, NULL, 1)
          == PMM_ERROR_INVALID_ARGUMENT);
    CHECK(pmm_allocate_frame(&pmm, NULL) == PMM_ERROR_INVALID_ARGUMENT);
    CHECK(pmm_allocate_frame(&pmm, &address) == PMM_ERROR_NOT_INITIALIZED);
    CHECK(pmm_free_frame(NULL, 0) == PMM_ERROR_INVALID_ARGUMENT);
}

static void test_full_bitmap(void)
{
    struct test_map map = {0};
    struct pmm pool;
    pmm_physical_address address = 0;
    const uint32_t holes[] = {0, 63, 64, 4095, 4096, PMM_MAX_FRAMES - 1U};
    const size_t count = sizeof holes / sizeof holes[0];

    add_region(&map, 0, PMM_PHYSICAL_LIMIT, 1);
    CHECK(initialize(&pool, &map, NULL, 0) == PMM_SUCCESS);
    for (uint32_t i = 0; i < PMM_MAX_FRAMES; ++i) {
        CHECK(pmm_allocate_frame(&pool, &address) == PMM_SUCCESS);
        CHECK(address == i * PMM_FRAME_SIZE);
    }
    CHECK(pmm_allocate_frame(&pool, &address) == PMM_ERROR_OUT_OF_MEMORY);
    for (size_t i = count; i > 0; --i) {
        CHECK(pmm_free_frame(&pool, holes[i - 1U] * PMM_FRAME_SIZE) == PMM_SUCCESS);
    }
    CHECK(pmm_free_frame_count(&pool) == count);
    for (size_t i = 0; i < count; ++i) {
        CHECK(pmm_allocate_frame(&pool, &address) == PMM_SUCCESS);
        CHECK(address == holes[i] * PMM_FRAME_SIZE);
    }
    CHECK(pmm_free_frame_count(&pool) == 0U);
    CHECK(pmm_allocate_frame(&pool, &address) == PMM_ERROR_OUT_OF_MEMORY);
}

int main(void)
{
    test_full_bitmap();
    test_valid_initialization();
    test_empty_map();
    test_overlapping_regions();
    test_adjacent_regions();
    test_unaligned_regions();
    test_reserved_and_unknown_regions();
    test_kernel_exclusion();
    test_allocate_one_frame();
    test_allocate_multiple_frames();
    test_deallocation();
    test_double_free_detection();
    test_invalid_free_detection();
    test_allocation_exhaustion();
    test_allocation_cycles();
    test_overflow_and_physical_limits();
    test_accounting_consistency();
    test_invalid_arguments();

    if (failures != 0U) {
        fprintf(stderr, "%u PMM checks failed\n", failures);
        return 1;
    }

    puts("PASS: physical memory manager unit tests");
    return 0;
}
