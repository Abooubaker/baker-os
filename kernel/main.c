#include "multiboot.h"
#include "pmm.h"
#include "serial.h"
#include "interrupts.h"
#include "io.h"
#include "scheduler.h"

#define BOOT_IDENTITY_MAP_LIMIT UINT32_C(0x40000000)
#define BOOT_RESERVATION_CAPACITY 64U
#define QEMU_DEBUG_EXIT_PORT UINT16_C(0x00F4)
#define QEMU_SUCCESS_VALUE UINT32_C(0x10) /* Host exit status: (0x10 << 1) | 1 = 33. */
#define QEMU_FAILURE_VALUE UINT32_C(0x11)
#define SCHEDULER_TEST_TICKS UINT64_C(20)
#define SCHEDULER_ORDER_CAPACITY 32U

extern uint8_t __kernel_start[];
extern uint8_t __kernel_end[];

_Static_assert(PMM_PHYSICAL_LIMIT == BOOT_IDENTITY_MAP_LIMIT,
               "PMM cannot exceed the early identity map");

struct boot_reservations {
    struct pmm_range ranges[BOOT_RESERVATION_CAPACITY];
    size_t count;
};

static struct pmm kernel_pmm;

static void qemu_debug_exit(uint32_t value)
{
    outl(QEMU_DEBUG_EXIT_PORT, value);
}

static _Noreturn void halt_forever(void)
{
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

static _Noreturn void boot_fail(const char *reason)
{
    serial_write("BAKER_BOOT_FAIL: ");
    serial_write(reason);
    serial_write("\r\n");
    qemu_debug_exit(QEMU_FAILURE_VALUE);
    halt_forever();
}

static int print_memory_map(uint32_t info_address)
{
    const struct multiboot_info *info;
    const uint8_t *map;
    struct multiboot_memory_region region;
    enum multiboot_memory_map_result result;
    uint32_t offset = 0;
    uint32_t entries = 0;
    uint32_t usable = 0;

    if ((info_address & 3U) != 0U
        || info_address > BOOT_IDENTITY_MAP_LIMIT - (uint32_t)sizeof(*info)) {
        return 0;
    }

    info = (const struct multiboot_info *)(uintptr_t)info_address;
    if ((info->flags & MULTIBOOT_INFO_FLAG_MEMORY_MAP) == 0U
        || info->mmap_length == 0U
        || info->mmap_addr > BOOT_IDENTITY_MAP_LIMIT
        || info->mmap_length > BOOT_IDENTITY_MAP_LIMIT - info->mmap_addr) {
        return 0;
    }

    map = (const uint8_t *)(uintptr_t)info->mmap_addr;
    serial_write("memory map:\r\n");

    for (;;) {
        result = multiboot_memory_map_next(map, info->mmap_length, &offset, &region);
        if (result == MULTIBOOT_MEMORY_MAP_END) {
            break;
        }
        if (result != MULTIBOOT_MEMORY_MAP_ENTRY) {
            return 0;
        }

        serial_write("  base=");
        serial_write_hex(region.base_address);
        serial_write(" length=");
        serial_write_hex(region.length);
        serial_write(region.type == MULTIBOOT_MEMORY_TYPE_USABLE
                         ? " usable\r\n"
                         : " reserved\r\n");

        ++entries;
        if (region.type == MULTIBOOT_MEMORY_TYPE_USABLE) {
            ++usable;
        }
    }

    if (entries == 0U || usable == 0U) {
        return 0;
    }

    serial_write("memory map: valid\r\n");
    return 1;
}

static int add_reservation(struct boot_reservations *reservations,
                           uint64_t base,
                           uint64_t length)
{
    if (length == 0U || length > UINT64_MAX - base
        || reservations->count >= BOOT_RESERVATION_CAPACITY) {
        return 0;
    }

    reservations->ranges[reservations->count].base = base;
    reservations->ranges[reservations->count].length = length;
    ++reservations->count;
    return 1;
}

static int add_mapped_reservation(struct boot_reservations *reservations,
                                  uint32_t base,
                                  uint64_t length)
{
    if (base >= BOOT_IDENTITY_MAP_LIMIT
        || length > (uint64_t)BOOT_IDENTITY_MAP_LIMIT - base) {
        return 0;
    }
    return add_reservation(reservations, base, length);
}

static uint32_t bounded_string_length(uint32_t address)
{
    const char *text;
    uint32_t length = 0;

    if (address == 0U || address >= BOOT_IDENTITY_MAP_LIMIT) {
        return 0;
    }
    text = (const char *)(uintptr_t)address;

    for (;;) {
        if (length >= BOOT_IDENTITY_MAP_LIMIT - address) {
            return 0;
        }
        ++length;
        if (text[length - 1U] == '\0') {
            return length;
        }
    }
}

static int add_string_reservation(struct boot_reservations *reservations,
                                  uint32_t address)
{
    uint32_t length = bounded_string_length(address);

    return length != 0U && add_reservation(reservations, address, length);
}

static int add_module_reservations(struct boot_reservations *reservations,
                                   const struct multiboot_info *info)
{
    const struct multiboot_module *modules;
    uint64_t descriptors_size;
    uint32_t index;

    if (!multiboot_has_modules(info)) {
        return 1;
    }
    if (info->mods_addr == 0U || (info->mods_addr & 3U) != 0U) {
        return 0;
    }

    descriptors_size = (uint64_t)info->mods_count * sizeof(*modules);
    if (!add_mapped_reservation(reservations, info->mods_addr, descriptors_size)) {
        return 0;
    }
    modules = (const struct multiboot_module *)(uintptr_t)info->mods_addr;

    for (index = 0; index < info->mods_count; ++index) {
        if (modules[index].end < modules[index].start) {
            return 0;
        }
        if (modules[index].end != modules[index].start
            && !add_reservation(reservations, modules[index].start,
                                (uint64_t)modules[index].end - modules[index].start)) {
            return 0;
        }
        if (modules[index].string != 0U
            && !add_string_reservation(reservations, modules[index].string)) {
            return 0;
        }
    }
    return 1;
}

static int add_optional_reservations(struct boot_reservations *reservations,
                                     const struct multiboot_info *info)
{
    /* These require additional layout validation not present in this milestone. */
    if ((info->flags & (MULTIBOOT_INFO_FLAG_CONFIG_TABLE
                        | MULTIBOOT_INFO_FLAG_FRAMEBUFFER)) != 0U) {
        return 0;
    }
    if ((info->flags & (MULTIBOOT_INFO_FLAG_AOUT_SYMS
                        | MULTIBOOT_INFO_FLAG_ELF_SHDR))
        == (MULTIBOOT_INFO_FLAG_AOUT_SYMS | MULTIBOOT_INFO_FLAG_ELF_SHDR)) {
        return 0;
    }

    if ((info->flags & MULTIBOOT_INFO_FLAG_CMDLINE) != 0U
        && !add_string_reservation(reservations, info->cmdline)) {
        return 0;
    }
    if (!add_module_reservations(reservations, info)) {
        return 0;
    }

    if ((info->flags & MULTIBOOT_INFO_FLAG_AOUT_SYMS) != 0U) {
        uint64_t size = (uint64_t)info->syms[0] + info->syms[1];

        /* Include both table-size words; a small over-reservation is safe. */
        if (size != 0U
            && !add_mapped_reservation(reservations, info->syms[2], size + 8U)) {
            return 0;
        }
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_ELF_SHDR) != 0U) {
        uint64_t size = (uint64_t)info->syms[0] * info->syms[1];

        if (size != 0U
            && !add_mapped_reservation(reservations, info->syms[2], size)) {
            return 0;
        }
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_DRIVES) != 0U
        && info->drives_length != 0U
        && !add_mapped_reservation(reservations, info->drives_addr,
                                   info->drives_length)) {
        return 0;
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_BOOT_LOADER_NAME) != 0U
        && !add_string_reservation(reservations, info->boot_loader_name)) {
        return 0;
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_APM_TABLE) != 0U
        && !add_mapped_reservation(reservations, info->apm_table, 20U)) {
        return 0;
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_VBE) != 0U) {
        uint32_t interface_address =
            ((uint32_t)info->vbe_interface_seg << 4) + info->vbe_interface_off;

        if (!add_mapped_reservation(reservations, info->vbe_control_info, 512U)
            || !add_mapped_reservation(reservations, info->vbe_mode_info, 256U)) {
            return 0;
        }
        if (info->vbe_interface_len != 0U
            && !add_mapped_reservation(reservations, interface_address,
                                       info->vbe_interface_len)) {
            return 0;
        }
    }
    return 1;
}

static int collect_boot_reservations(struct boot_reservations *reservations,
                                     const struct multiboot_info *info,
                                     uint32_t info_address)
{
    uint64_t kernel_start = (uint64_t)(uintptr_t)__kernel_start;
    uint64_t kernel_end = (uint64_t)(uintptr_t)__kernel_end;

    reservations->count = 0;
    if (kernel_start >= BOOT_IDENTITY_MAP_LIMIT
        || kernel_end > BOOT_IDENTITY_MAP_LIMIT || kernel_end <= kernel_start) {
        return 0;
    }

    /* Preserve the IVT/BDA frame, kernel/BSS, and all consumed boot data. */
    if (!add_reservation(reservations, 0, PMM_FRAME_SIZE)
        || !add_reservation(reservations, kernel_start, kernel_end - kernel_start)
        || !add_mapped_reservation(reservations, info_address, sizeof(*info))
        || !add_mapped_reservation(reservations, info->mmap_addr, info->mmap_length)
        || !add_optional_reservations(reservations, info)) {
        return 0;
    }
    return 1;
}

static int range_is_reserved(uint64_t base, uint64_t length)
{
    uint64_t end;
    uint64_t frame;

    if (length == 0U || length > UINT64_MAX - base) {
        return 0;
    }
    if (base >= PMM_PHYSICAL_LIMIT) {
        return 1;
    }

    end = base + length;
    if (end > PMM_PHYSICAL_LIMIT) {
        end = PMM_PHYSICAL_LIMIT;
    }
    frame = base & ~(PMM_FRAME_SIZE - 1U);
    while (frame < end) {
        if (pmm_free_frame(&kernel_pmm, frame) != PMM_ERROR_RESERVED_FRAME) {
            return 0;
        }
        frame += PMM_FRAME_SIZE;
    }
    return 1;
}

static int string_is_reserved(uint32_t address)
{
    uint32_t length = bounded_string_length(address);

    return length != 0U && range_is_reserved(address, length);
}

static int modules_are_reserved(const struct multiboot_info *info)
{
    const struct multiboot_module *modules;
    uint32_t index;

    if (!multiboot_has_modules(info)) {
        return 1;
    }
    modules = (const struct multiboot_module *)(uintptr_t)info->mods_addr;

    if (!range_is_reserved(info->mods_addr,
                           (uint64_t)info->mods_count * sizeof(*modules))) {
        return 0;
    }
    for (index = 0; index < info->mods_count; ++index) {
        if (modules[index].end != modules[index].start
            && !range_is_reserved(modules[index].start,
                                  (uint64_t)modules[index].end - modules[index].start)) {
            return 0;
        }
        if (modules[index].string != 0U
            && !string_is_reserved(modules[index].string)) {
            return 0;
        }
    }
    return 1;
}

static int mandatory_boot_ranges_are_reserved(const struct multiboot_info *info,
                                              uint32_t info_address)
{
    uint64_t kernel_start = (uint64_t)(uintptr_t)__kernel_start;
    uint64_t kernel_end = (uint64_t)(uintptr_t)__kernel_end;

    if (!range_is_reserved(0, PMM_FRAME_SIZE)
        || !range_is_reserved(kernel_start, kernel_end - kernel_start)
        || !range_is_reserved(info_address, sizeof(*info))
        || !range_is_reserved(info->mmap_addr, info->mmap_length)
        || !modules_are_reserved(info)) {
        return 0;
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_CMDLINE) != 0U
        && !string_is_reserved(info->cmdline)) {
        return 0;
    }
    if ((info->flags & MULTIBOOT_INFO_FLAG_BOOT_LOADER_NAME) != 0U
        && !string_is_reserved(info->boot_loader_name)) {
        return 0;
    }
    return 1;
}

static int boot_reservations_are_enforced(
    const struct boot_reservations *reservations,
    const struct multiboot_info *info,
    uint32_t info_address)
{
    size_t index;

    if (!mandatory_boot_ranges_are_reserved(info, info_address)) {
        return 0;
    }
    for (index = 0; index < reservations->count; ++index) {
        if (!range_is_reserved(reservations->ranges[index].base,
                               reservations->ranges[index].length)) {
            return 0;
        }
    }
    return 1;
}

static enum pmm_status initialize_physical_memory(uint32_t info_address)
{
    const struct multiboot_info *info =
        (const struct multiboot_info *)(uintptr_t)info_address;
    const uint8_t *map = (const uint8_t *)(uintptr_t)info->mmap_addr;
    struct boot_reservations reservations;
    enum pmm_status status;

    if (!collect_boot_reservations(&reservations, info, info_address)) {
        return PMM_ERROR_INVALID_RESERVATION;
    }
    status = pmm_initialize(&kernel_pmm, map, info->mmap_length,
                            reservations.ranges, reservations.count);
    if (status != PMM_SUCCESS) {
        return status;
    }
    return boot_reservations_are_enforced(&reservations, info, info_address)
        ? PMM_SUCCESS
        : PMM_ERROR_INVALID_RESERVATION;
}

static int pmm_self_test(void)
{
    pmm_frame_count total = pmm_total_usable_frames(&kernel_pmm);
    pmm_physical_address address = 0;

    if (total == 0U || pmm_allocate_frame(&kernel_pmm, &address) != PMM_SUCCESS
        || (address & (PMM_FRAME_SIZE - 1U)) != 0U
        || pmm_free_frame_count(&kernel_pmm) != total - 1U) {
        return 0;
    }
    if (pmm_free_frame(&kernel_pmm, address) != PMM_SUCCESS
        || pmm_free_frame_count(&kernel_pmm) != total
        || pmm_free_frame(&kernel_pmm, address) != PMM_ERROR_DOUBLE_FREE
        || pmm_total_usable_frames(&kernel_pmm) != total
        || pmm_free_frame_count(&kernel_pmm) != total) {
        return 0;
    }
    return 1;
}

static char scheduler_order[SCHEDULER_ORDER_CAPACITY];
static unsigned int scheduler_order_length;

struct scheduler_test_task {
    char marker;
    unsigned int index;
};

static struct scheduler_test_task scheduler_task_a = { 'A', 0U };
static struct scheduler_test_task scheduler_task_b = { 'B', 1U };
static struct scheduler_test_task scheduler_task_c = { 'C', 2U };

static void scheduler_record(char marker)
{
    if (scheduler_order_length < SCHEDULER_ORDER_CAPACITY - 1U) {
        scheduler_order[scheduler_order_length] = marker;
        ++scheduler_order_length;
    }
}

/*
 * Each scheduled slice appends its marker and yields, so the recorded order
 * proves both tasks were dispatched and that dispatch alternated between them.
 *
 * A task refuses to finish until the timer has credited at least one tick to
 * it specifically, so the attribution assertion does not depend on how ticks
 * happened to fall between the two tasks. That wait is guaranteed to end: a
 * task that becomes the only runnable one keeps TASK_RUNNING while it runs, so
 * the timer keeps crediting it. Recording stops at the capacity limit, which
 * the first microseconds of execution reach long before the 200 ms tick
 * threshold can end a task, so the recorded prefix stays the alternating
 * dispatch sequence.
 */
static void scheduler_test_task(void *context)
{
    const struct scheduler_test_task *test = context;

    pmm_frame_count before = pmm_free_frame_count(&kernel_pmm);
    if (scheduler_shutdown() || pmm_free_frame_count(&kernel_pmm) != before) {
        boot_fail("task shutdown released live stacks");
    }
    while (scheduler_total_ticks() < SCHEDULER_TEST_TICKS
           || scheduler_task_ticks(test->index) == 0U) {
        scheduler_record(test->marker);
        /* Once the trace is full, sleep until the next timer interrupt. */
        if (scheduler_order_length == SCHEDULER_ORDER_CAPACITY - 1U) {
            __asm__ volatile("hlt" ::: "memory");
        }
        scheduler_yield();
    }
}

static void scheduler_survivor_self_test(void);

static void scheduler_self_test(void)
{
    pmm_frame_count free_before;
    pmm_frame_count free_with_stacks;
    uint64_t observed_ticks;
    uint64_t task_a_ticks;
    uint64_t task_b_ticks;
    uint64_t flags;
    unsigned int index;

    if (scheduler_create_task(scheduler_test_task, &scheduler_task_a) != 0) {
        boot_fail("scheduler accepted a task before initialization");
    }
    if (!scheduler_initialize(&kernel_pmm)) {
        boot_fail("scheduler initialization failed");
    }
    if (scheduler_initialize(&kernel_pmm) != 0) {
        boot_fail("scheduler accepted a second initialization without shutdown");
    }
    if (scheduler_start() != 0) {
        boot_fail("scheduler started with no tasks");
    }

    free_before = pmm_free_frame_count(&kernel_pmm);
    if (scheduler_create_task(scheduler_test_task, &scheduler_task_a) == 0
        || scheduler_create_task(scheduler_test_task, &scheduler_task_b) == 0) {
        boot_fail("scheduler could not create both test tasks");
    }
    if (scheduler_create_task(scheduler_test_task, &scheduler_task_c) != 0) {
        boot_fail("scheduler ignored its task limit");
    }

    free_with_stacks = pmm_free_frame_count(&kernel_pmm);
    if (free_before - free_with_stacks != 2U) {
        boot_fail("scheduler did not allocate one stack frame per task");
    }

    scheduler_yield();
    if (scheduler_order_length != 0U) {
        boot_fail("yield dispatched a task before start");
    }
    interrupts_timer_start();
    if (scheduler_start() == 0) {
        (void)interrupts_timer_stop();
        boot_fail("scheduler did not run both tasks to completion");
    }
    observed_ticks = interrupts_timer_stop();

    __asm__ volatile("pushfq; popq %0" : "=r"(flags) : : "memory");
    if ((flags & (UINT64_C(1) << 9)) != 0U) {
        boot_fail("scheduler test left interrupts enabled");
    }

    task_a_ticks = scheduler_task_ticks(0);
    task_b_ticks = scheduler_task_ticks(1);
    scheduler_order[scheduler_order_length] = '\0';

    if (scheduler_order_length < 4U || scheduler_order[0] != 'A') {
        boot_fail("scheduler did not dispatch the first created task first");
    }
    for (index = 0; index + 1U < scheduler_order_length; ++index) {
        if (scheduler_order[index] == scheduler_order[index + 1U]) {
            boot_fail("scheduler did not alternate between the two tasks");
        }
    }
    if (observed_ticks < SCHEDULER_TEST_TICKS
        || scheduler_total_ticks() < SCHEDULER_TEST_TICKS) {
        boot_fail("scheduler did not observe a full timer interval");
    }
    if (task_a_ticks == 0U || task_b_ticks == 0U) {
        boot_fail("a task finished without the timer crediting it any time");
    }
    if (task_a_ticks + task_b_ticks > scheduler_total_ticks()) {
        boot_fail("per-task tick accounting exceeded the scheduler total");
    }
    if (scheduler_shutdown() == 0) {
        boot_fail("scheduler shutdown reported an inconsistent state");
    }
    if (pmm_free_frame_count(&kernel_pmm) != free_before) {
        boot_fail("scheduler shutdown did not return every task stack");
    }

    /* A timer interrupt that arrives after shutdown must change nothing. */
    scheduler_tick();
    if (scheduler_total_ticks() != 0U || scheduler_task_ticks(0) != 0U
        || scheduler_task_ticks(1) != 0U) {
        boot_fail("a timer tick after shutdown was not ignored");
    }

    serial_write("scheduler: order=");
    serial_write(scheduler_order);
    serial_write(" ticks=");
    serial_write_hex(observed_ticks);
    serial_write(" task_a=");
    serial_write_hex(task_a_ticks);
    serial_write(" task_b=");
    serial_write_hex(task_b_ticks);
    serial_write("\r\n");
    serial_write("scheduler: self-test passed\r\n");

    scheduler_survivor_self_test();
}

/*
 * A second run isolates the sole-survivor case. The first task returns on its
 * first slice, before the timer can have fired, so the second task starts
 * running alone with no credited time. It must then be credited, because that
 * is what ends its wait. If a solo task were left outside TASK_RUNNING the
 * timer would skip it, it would burn the whole tick budget, and it would
 * finish with zero — which the assertion below reports as a failure rather
 * than as a hang.
 */
static void scheduler_survivor_task(void *context)
{
    const struct scheduler_test_task *test = context;

    if (test->index == 0U) {
        return;
    }
    while (scheduler_task_ticks(test->index) == 0U
           && scheduler_total_ticks() < SCHEDULER_TEST_TICKS) {
        scheduler_yield();
    }
}

static void scheduler_survivor_self_test(void)
{
    pmm_frame_count free_before;
    uint64_t survivor_ticks;

    if (!scheduler_initialize(&kernel_pmm)) {
        boot_fail("scheduler could not restart after shutdown");
    }
    free_before = pmm_free_frame_count(&kernel_pmm);

    if (scheduler_create_task(scheduler_survivor_task, &scheduler_task_a) == 0
        || scheduler_create_task(scheduler_survivor_task, &scheduler_task_b) == 0) {
        boot_fail("scheduler could not create the survivor test tasks");
    }

    interrupts_timer_start();
    if (scheduler_start() == 0) {
        (void)interrupts_timer_stop();
        boot_fail("the sole surviving task never finished");
    }
    (void)interrupts_timer_stop();

    survivor_ticks = scheduler_task_ticks(1);
    if (survivor_ticks == 0U) {
        boot_fail("a task that ran alone received no timer credit");
    }
    if (scheduler_shutdown() == 0) {
        boot_fail("survivor-run shutdown reported an inconsistent state");
    }
    if (pmm_free_frame_count(&kernel_pmm) != free_before) {
        boot_fail("survivor run leaked a task stack");
    }

    serial_write("scheduler: sole survivor credited ");
    serial_write_hex(survivor_ticks);
    serial_write(" ticks\r\n");
    serial_write("scheduler: survivor self-test passed\r\n");
}

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info);

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    serial_initialize();
    serial_write("Baker OS milestone 3\r\n");

    if (multiboot_magic != MULTIBOOT_BOOTLOADER_MAGIC || multiboot_info == 0U) {
        boot_fail("invalid Multiboot handoff");
    }

    /* Reaching this C function proves the bootstrap entered 64-bit mode. */
    serial_write("mode: x86_64 long mode\r\n");
    serial_write("multiboot: valid handoff\r\n");
    serial_write("serial: COM1 operational\r\n");

    if (!print_memory_map(multiboot_info)) {
        boot_fail("invalid or unusable Multiboot memory map");
    }
    if (initialize_physical_memory(multiboot_info) != PMM_SUCCESS) {
        boot_fail("physical memory manager initialization failed");
    }

    serial_write("pmm: reservations verified\r\n");
    serial_write("pmm: total=");
    serial_write_hex(pmm_total_usable_frames(&kernel_pmm));
    serial_write(" free=");
    serial_write_hex(pmm_free_frame_count(&kernel_pmm));
    serial_write("\r\n");
    if (!pmm_self_test()) {
        boot_fail("physical memory manager self-test failed");
    }
    serial_write("pmm: self-test passed\r\n");

    interrupts_initialize();
    serial_write("interrupts: IDT installed and PIC remapped\r\n");

    uint64_t ticks = interrupts_timer_wait(10);
    serial_write("timer: ticks=");
    serial_write_hex(ticks);
    serial_write("\r\n");
    if (ticks < 10U) {
        boot_fail("PIT timer did not deliver expected interrupts");
    }

    uint64_t flags;
    __asm__ volatile("pushfq; popq %0" : "=r"(flags) : : "memory");
    if ((flags & (UINT64_C(1) << 9)) != 0U) {
        boot_fail("interrupts remained enabled after timer test");
    }
    serial_write("timer: PIT interrupts and return verified\r\n");

    scheduler_self_test();

    serial_write("BAKER_BOOT_OK\r\n");
    qemu_debug_exit(QEMU_SUCCESS_VALUE);

    /* Without QEMU's test-only exit device, remain halted with interrupts off. */
    halt_forever();
}
