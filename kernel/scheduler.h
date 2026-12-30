#ifndef BAKER_SCHEDULER_H
#define BAKER_SCHEDULER_H

#include <stdint.h>

struct pmm;

#define SCHEDULER_MAX_TASKS 2U

typedef void (*scheduler_entry_function)(void *context);

int scheduler_initialize(struct pmm *allocator);
int scheduler_create_task(scheduler_entry_function entry, void *context);
int scheduler_start(void);
void scheduler_yield(void);
void scheduler_tick(void);
uint64_t scheduler_task_ticks(unsigned int index);
uint64_t scheduler_total_ticks(void);
int scheduler_shutdown(void);

#endif
