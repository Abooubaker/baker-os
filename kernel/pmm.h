#ifndef BAKER_PMM_H
#define BAKER_PMM_H

#include <stddef.h>
#include <stdint.h>

#define PMM_FRAME_SIZE UINT64_C(4096)
#define PMM_PHYSICAL_LIMIT UINT64_C(0x40000000)
#define PMM_MAX_FRAMES ((uint32_t)(PMM_PHYSICAL_LIMIT / PMM_FRAME_SIZE))
#define PMM_BITMAP_WORDS (PMM_MAX_FRAMES / 64U)

typedef uint64_t pmm_physical_address;
typedef uint64_t pmm_frame_count;

struct pmm_range {
    pmm_physical_address base;
    pmm_physical_address length;
};

/*
 * Invariants after successful initialization:
 * - allocated frames are a subset of usable frames;
 * - free_frames equals usable, unallocated frame count;
 * - total_usable is constant until reinitialization;
 * - callers serialize access and never mutate bitmap storage directly.
 */
struct pmm {
    /* Bitmap storage is caller-owned so initialization needs no allocator. */
    uint64_t usable_bitmap[PMM_BITMAP_WORDS];
    uint64_t allocated_bitmap[PMM_BITMAP_WORDS];
    /* A set bit means the corresponding child word has free space. */
    uint64_t free_words[PMM_BITMAP_WORDS / 64U];
    uint64_t free_groups;
    pmm_frame_count total_usable;
    pmm_frame_count free_frames;
    int initialized;
};

enum pmm_status {
    PMM_SUCCESS = 0,
    PMM_ERROR_INVALID_ARGUMENT,
    PMM_ERROR_EMPTY_MAP,
    PMM_ERROR_INVALID_MAP,
    PMM_ERROR_INVALID_RESERVATION,
    PMM_ERROR_NO_MEMORY,
    PMM_ERROR_NOT_INITIALIZED,
    PMM_ERROR_OUT_OF_MEMORY,
    PMM_ERROR_INVALID_ADDRESS,
    PMM_ERROR_RESERVED_FRAME,
    PMM_ERROR_DOUBLE_FREE /* Allocatable frame is not currently owned. */
};

/*
 * Initialize from a validated Multiboot map buffer and explicit reservations.
 * Reserved/unknown map types override usable entries regardless of map order.
 */
enum pmm_status pmm_initialize(struct pmm *pmm,
                               const uint8_t *map,
                               uint32_t map_length,
                               const struct pmm_range *reservations,
                               size_t reservation_count);

enum pmm_status pmm_allocate_frame(struct pmm *pmm,
                                   pmm_physical_address *address);
enum pmm_status pmm_free_frame(struct pmm *pmm, pmm_physical_address address);

pmm_frame_count pmm_total_usable_frames(const struct pmm *pmm);
pmm_frame_count pmm_free_frame_count(const struct pmm *pmm);

#endif
