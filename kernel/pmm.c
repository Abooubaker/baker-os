#include "pmm.h"

#include "multiboot.h"

#define BITMAP_BITS_PER_WORD 64U
#define FRAME_MASK (PMM_FRAME_SIZE - UINT64_C(1))

enum map_pass {
    MAP_PASS_USABLE,
    MAP_PASS_RESERVED
};

static int bitmap_test(const uint64_t *bitmap, uint32_t index)
{
    return (bitmap[index / BITMAP_BITS_PER_WORD]
            & (UINT64_C(1) << (index % BITMAP_BITS_PER_WORD))) != 0U;
}

static void bitmap_set(uint64_t *bitmap, uint32_t index)
{
    bitmap[index / BITMAP_BITS_PER_WORD]
        |= UINT64_C(1) << (index % BITMAP_BITS_PER_WORD);
}

static void bitmap_clear(uint64_t *bitmap, uint32_t index)
{
    bitmap[index / BITMAP_BITS_PER_WORD]
        &= ~(UINT64_C(1) << (index % BITMAP_BITS_PER_WORD));
}

static void clear_state(struct pmm *pmm)
{
    uint32_t index;

    for (index = 0; index < PMM_BITMAP_WORDS; ++index) {
        pmm->usable_bitmap[index] = 0;
        pmm->allocated_bitmap[index] = 0;
    }
    for (index = 0; index < PMM_BITMAP_WORDS / 64U; ++index) {
        pmm->free_words[index] = 0;
    }
    pmm->free_groups = 0;
    pmm->total_usable = 0;
    pmm->free_frames = 0;
    pmm->initialized = 0;
}

/* Convert a byte range to frame indices, clipping at PMM_PHYSICAL_LIMIT. */
static int frame_range(uint64_t base,
                       uint64_t length,
                       int reserved,
                       uint32_t *first,
                       uint32_t *last)
{
    uint64_t end;
    uint64_t aligned_base;
    uint64_t aligned_end;

    if (length == 0U || length > UINT64_MAX - base) {
        return 0;
    }

    *first = 0;
    *last = 0;
    if (base >= PMM_PHYSICAL_LIMIT) {
        return 1;
    }

    end = base + length;
    if (end > PMM_PHYSICAL_LIMIT) {
        end = PMM_PHYSICAL_LIMIT;
    }

    if (reserved) {
        aligned_base = base & ~FRAME_MASK;
        aligned_end = (end + FRAME_MASK) & ~FRAME_MASK;
    } else {
        aligned_base = (base + FRAME_MASK) & ~FRAME_MASK;
        aligned_end = end & ~FRAME_MASK;
    }

    *first = (uint32_t)(aligned_base / PMM_FRAME_SIZE);
    *last = (uint32_t)(aligned_end / PMM_FRAME_SIZE);
    return 1;
}

static void mark_usable(struct pmm *pmm, uint32_t first, uint32_t last)
{
    uint32_t index;

    for (index = first; index < last; ++index) {
        if (!bitmap_test(pmm->usable_bitmap, index)) {
            bitmap_set(pmm->usable_bitmap, index);
            ++pmm->total_usable;
            ++pmm->free_frames;
        }
    }
}

static void mark_reserved(struct pmm *pmm, uint32_t first, uint32_t last)
{
    uint32_t index;

    for (index = first; index < last; ++index) {
        if (bitmap_test(pmm->usable_bitmap, index)) {
            bitmap_clear(pmm->usable_bitmap, index);
            --pmm->total_usable;
            --pmm->free_frames;
        }
        bitmap_clear(pmm->allocated_bitmap, index);
    }
}

static enum pmm_status process_map_pass(struct pmm *pmm,
                                        const uint8_t *map,
                                        uint32_t map_length,
                                        enum map_pass pass)
{
    struct multiboot_memory_region region;
    enum multiboot_memory_map_result result;
    uint32_t offset = 0;

    for (;;) {
        uint32_t first;
        uint32_t last;
        int reserved = pass == MAP_PASS_RESERVED;

        result = multiboot_memory_map_next(map, map_length, &offset, &region);
        if (result == MULTIBOOT_MEMORY_MAP_END) {
            return PMM_SUCCESS;
        }
        if (result != MULTIBOOT_MEMORY_MAP_ENTRY) {
            return PMM_ERROR_INVALID_MAP;
        }

        if ((pass == MAP_PASS_USABLE
             && region.type != MULTIBOOT_MEMORY_TYPE_USABLE)
            || (pass == MAP_PASS_RESERVED
                && region.type == MULTIBOOT_MEMORY_TYPE_USABLE)) {
            continue;
        }

        if (!frame_range(region.base_address, region.length, reserved,
                         &first, &last)) {
            return PMM_ERROR_INVALID_MAP;
        }
        if (reserved) {
            mark_reserved(pmm, first, last);
        } else {
            mark_usable(pmm, first, last);
        }
    }
}

enum pmm_status pmm_initialize(struct pmm *pmm,
                               const uint8_t *map,
                               uint32_t map_length,
                               const struct pmm_range *reservations,
                               size_t reservation_count)
{
    enum pmm_status status;
    size_t index;

    if (pmm == NULL || (map == NULL && map_length != 0U)
        || (reservations == NULL && reservation_count != 0U)) {
        return PMM_ERROR_INVALID_ARGUMENT;
    }
    clear_state(pmm);

    if (map_length == 0U) {
        return PMM_ERROR_EMPTY_MAP;
    }

    status = process_map_pass(pmm, map, map_length, MAP_PASS_USABLE);
    if (status != PMM_SUCCESS) {
        return status;
    }
    status = process_map_pass(pmm, map, map_length, MAP_PASS_RESERVED);
    if (status != PMM_SUCCESS) {
        return status;
    }

    for (index = 0; index < reservation_count; ++index) {
        uint32_t first;
        uint32_t last;

        if (!frame_range(reservations[index].base, reservations[index].length,
                         1, &first, &last)) {
            clear_state(pmm);
            return PMM_ERROR_INVALID_RESERVATION;
        }
        mark_reserved(pmm, first, last);
    }

    if (pmm->total_usable == 0U) {
        clear_state(pmm);
        return PMM_ERROR_NO_MEMORY;
    }

    _Static_assert(PMM_BITMAP_WORDS == 64U * 64U, "unexpected summary size");
    for (uint32_t word = 0; word < PMM_BITMAP_WORDS; ++word) {
        if (pmm->usable_bitmap[word] != 0U) {
            bitmap_set(pmm->free_words, word);
            bitmap_set(&pmm->free_groups, word / BITMAP_BITS_PER_WORD);
        }
    }
    pmm->initialized = 1;
    return PMM_SUCCESS;
}

enum pmm_status pmm_allocate_frame(struct pmm *pmm,
                                   pmm_physical_address *address)
{
    uint32_t index;

    if (pmm == NULL || address == NULL) {
        return PMM_ERROR_INVALID_ARGUMENT;
    }
    if (!pmm->initialized) {
        return PMM_ERROR_NOT_INITIALIZED;
    }

    if (pmm->free_groups == 0U) {
        return PMM_ERROR_OUT_OF_MEMORY;
    }

    /* Descend through nonempty words, choosing the lowest bit at each level. */
    uint32_t group = (uint32_t)__builtin_ctzll(pmm->free_groups);
    uint32_t word = group * BITMAP_BITS_PER_WORD
                    + (uint32_t)__builtin_ctzll(pmm->free_words[group]);
    uint64_t available = pmm->usable_bitmap[word] & ~pmm->allocated_bitmap[word];
    index = word * BITMAP_BITS_PER_WORD + (uint32_t)__builtin_ctzll(available);
    bitmap_set(pmm->allocated_bitmap, index);
    if ((available & (available - 1U)) == 0U) {
        bitmap_clear(pmm->free_words, word);
        if (pmm->free_words[group] == 0U) {
            bitmap_clear(&pmm->free_groups, group);
        }
    }
    --pmm->free_frames;
    *address = (pmm_physical_address)index * PMM_FRAME_SIZE;
    return PMM_SUCCESS;
}

enum pmm_status pmm_free_frame(struct pmm *pmm, pmm_physical_address address)
{
    uint32_t index;

    if (pmm == NULL) {
        return PMM_ERROR_INVALID_ARGUMENT;
    }
    if (!pmm->initialized) {
        return PMM_ERROR_NOT_INITIALIZED;
    }
    if ((address & FRAME_MASK) != 0U || address >= PMM_PHYSICAL_LIMIT) {
        return PMM_ERROR_INVALID_ADDRESS;
    }

    index = (uint32_t)(address / PMM_FRAME_SIZE);
    if (!bitmap_test(pmm->usable_bitmap, index)) {
        return PMM_ERROR_RESERVED_FRAME;
    }
    if (!bitmap_test(pmm->allocated_bitmap, index)) {
        return PMM_ERROR_DOUBLE_FREE;
    }

    bitmap_clear(pmm->allocated_bitmap, index);
    uint32_t word = index / BITMAP_BITS_PER_WORD;
    bitmap_set(pmm->free_words, word);
    bitmap_set(&pmm->free_groups, word / BITMAP_BITS_PER_WORD);
    ++pmm->free_frames;
    return PMM_SUCCESS;
}

pmm_frame_count pmm_total_usable_frames(const struct pmm *pmm)
{
    if (pmm == NULL || !pmm->initialized) {
        return 0;
    }
    return pmm->total_usable;
}

pmm_frame_count pmm_free_frame_count(const struct pmm *pmm)
{
    if (pmm == NULL || !pmm->initialized) {
        return 0;
    }
    return pmm->free_frames;
}
