#include "pmm.h"

#include <stdio.h>
#include <time.h>

int main(void)
{
    /* One Multiboot region covering 32 MiB starting at zero. */
    const uint8_t map[24] = {[0] = 20, [15] = 2, [20] = 1};
    struct pmm pool;
    const unsigned int rounds = 10;
    const unsigned int frames = 8192;
    clock_t elapsed = 0;

    for (unsigned int round = 0; round < rounds; ++round) {
        if (pmm_initialize(&pool, map, sizeof map, NULL, 0) != PMM_SUCCESS) {
            return 1;
        }
        clock_t start = clock();
        for (unsigned int i = 0; i < frames; ++i) {
            pmm_physical_address address;
            if (pmm_allocate_frame(&pool, &address) != PMM_SUCCESS
                || address != i * PMM_FRAME_SIZE) {
                return 1;
            }
        }
        elapsed += clock() - start;
    }
    printf("%u sequential frame allocations: %.3f ms host CPU time\n",
           rounds * frames, 1000.0 * (double)elapsed / CLOCKS_PER_SEC);
    return 0;
}
