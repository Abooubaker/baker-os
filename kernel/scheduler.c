#include "scheduler.h"

#include "pmm.h"

#include <stddef.h>

enum task_state {
    TASK_BLOCKED,
    TASK_READY,
    TASK_RUNNING,
    TASK_FINISHED
};

struct task {
    scheduler_entry_function entry;
    void *argument;
    uint64_t *stack_pointer;
    pmm_physical_address stack_frame;
    /* Written from interrupt context by scheduler_tick. */
    volatile uint64_t ticks;
    enum task_state state;
};

struct scheduler_state {
    struct pmm *allocator;
    struct task tasks[SCHEDULER_MAX_TASKS];
    struct task boot_context;
    struct task *current;
    unsigned int task_count;
    /* Written from interrupt context by scheduler_tick. */
    volatile uint64_t total_ticks;
    int initialized;
    int started;
};

static struct scheduler_state scheduler;

void context_switch(uint64_t **old_stack, uint64_t *new_stack);
void scheduler_task_entry(struct task *task);
extern void scheduler_task_trampoline(void);

static struct task *find_ready_task(const struct task *previous)
{
    unsigned int index;

    for (index = 0; index < scheduler.task_count; ++index) {
        struct task *task = &scheduler.tasks[index];

        if (task != previous && task->state == TASK_READY) {
            return task;
        }
    }
    return NULL;
}

static _Noreturn void halt_task(void)
{
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

int scheduler_initialize(struct pmm *allocator)
{
    /*
     * Refuse to reset an already-live scheduler. Clearing task_count here
     * would make outstanding stack frames unreachable and leak them, because
     * only scheduler_shutdown frees them. A previous run must be ended with
     * scheduler_shutdown before this is called again.
     */
    if (allocator == NULL || scheduler.initialized) {
        return 0;
    }

    /*
     * Reset live state field by field. A whole-struct assignment would make
     * the compiler emit a memset call, and a freestanding kernel has no libc
     * to satisfy it. create_task initialises every field of a task, so only
     * the boot context needs clearing here.
     */
    scheduler.allocator = allocator;
    scheduler.current = &scheduler.boot_context;
    scheduler.boot_context.entry = NULL;
    scheduler.boot_context.argument = NULL;
    scheduler.boot_context.stack_pointer = NULL;
    scheduler.boot_context.stack_frame = 0;
    scheduler.boot_context.ticks = 0;
    scheduler.boot_context.state = TASK_BLOCKED;
    scheduler.task_count = 0;
    scheduler.total_ticks = 0;
    scheduler.initialized = 1;
    scheduler.started = 0;
    return 1;
}

int scheduler_create_task(scheduler_entry_function entry, void *context)
{
    struct task *task;
    pmm_physical_address frame = 0;
    uint64_t *initial_stack;

    if (!scheduler.initialized || scheduler.started || entry == NULL
        || scheduler.task_count >= SCHEDULER_MAX_TASKS
        || pmm_allocate_frame(scheduler.allocator, &frame) != PMM_SUCCESS) {
        return 0;
    }

    task = &scheduler.tasks[scheduler.task_count];
    task->entry = entry;
    task->argument = context;
    task->stack_frame = frame;
    task->ticks = 0;
    task->state = TASK_READY;

    /*
     * Lay out the frame that context_switch restores: six callee-saved
     * registers followed by the trampoline address. The frame top stays
     * 16-byte aligned so the trampoline's call reaches the task entry with
     * the System V stack alignment.
     */
    initial_stack = (uint64_t *)(uintptr_t)(frame + PMM_FRAME_SIZE) - 7;
    initial_stack[0] = 0; /* r15 */
    initial_stack[1] = 0; /* r14 */
    initial_stack[2] = 0; /* r13 */
    initial_stack[3] = (uint64_t)(uintptr_t)task; /* r12 */
    initial_stack[4] = 0; /* rbx */
    initial_stack[5] = 0; /* rbp */
    initial_stack[6] = (uint64_t)(uintptr_t)scheduler_task_trampoline;
    task->stack_pointer = initial_stack;

    ++scheduler.task_count;
    return 1;
}

void scheduler_task_entry(struct task *task)
{
    task->entry(task->argument);
    task->state = TASK_FINISHED;
    scheduler_yield();
    halt_task();
}

void scheduler_yield(void)
{
    struct task *previous = scheduler.current;
    struct task *next;

    if (!scheduler.initialized || !scheduler.started) {
        return;
    }
    if (previous != &scheduler.boot_context && previous->state == TASK_RUNNING) {
        previous->state = TASK_READY;
    }

    next = find_ready_task(previous);
    if (next == NULL) {
        if (previous == &scheduler.boot_context) {
            return;
        }
        if (previous->state == TASK_READY) {
            /*
             * Still the only runnable task, so it keeps the processor. It was
             * demoted above before we knew a switch would happen; undo that,
             * or the timer would stop crediting it and it could never finish.
             */
            previous->state = TASK_RUNNING;
            return;
        }
        next = &scheduler.boot_context;
    }

    scheduler.current = next;
    next->state = TASK_RUNNING;
    context_switch(&previous->stack_pointer, next->stack_pointer);
}

int scheduler_start(void)
{
    unsigned int index;

    if (!scheduler.initialized || scheduler.started || scheduler.task_count == 0U) {
        return 0;
    }
    scheduler.started = 1;
    scheduler_yield();

    if (scheduler.current != &scheduler.boot_context) {
        return 0;
    }
    for (index = 0; index < scheduler.task_count; ++index) {
        if (scheduler.tasks[index].state != TASK_FINISHED) {
            return 0;
        }
    }
    return 1;
}

void scheduler_tick(void)
{
    if (!scheduler.initialized || !scheduler.started) {
        return;
    }

    ++scheduler.total_ticks;
    if (scheduler.current != &scheduler.boot_context
        && scheduler.current->state == TASK_RUNNING) {
        ++scheduler.current->ticks;
    }
}

uint64_t scheduler_task_ticks(unsigned int index)
{
    if (!scheduler.initialized || index >= scheduler.task_count) {
        return 0;
    }
    return scheduler.tasks[index].ticks;
}

uint64_t scheduler_total_ticks(void)
{
    return scheduler.total_ticks;
}

int scheduler_shutdown(void)
{
    unsigned int index;
    int valid = 1;

    /* Never reclaim the stack on which this function is executing. */
    if (!scheduler.initialized || scheduler.current != &scheduler.boot_context) {
        return 0;
    }

    /* Free unconditionally so a failed run cannot leak its stacks. */
    for (index = 0; index < scheduler.task_count; ++index) {
        if (scheduler.tasks[index].state != TASK_FINISHED) {
            valid = 0;
        }
        if (pmm_free_frame(scheduler.allocator,
                           scheduler.tasks[index].stack_frame) != PMM_SUCCESS) {
            valid = 0;
        }
    }

    /*
     * Clear the ready flag before dropping any pointer. scheduler_tick runs
     * from interrupt context and only checks this flag, so clearing it last
     * would leave a window in which it dereferences a current pointer that
     * has already been set to NULL.
     */
    scheduler.initialized = 0;
    scheduler.started = 0;
    scheduler.allocator = NULL;
    scheduler.current = NULL;
    scheduler.task_count = 0;
    scheduler.total_ticks = 0;
    return valid;
}
