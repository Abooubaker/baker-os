#define _GNU_SOURCE
#include "robotics.h"

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#define PERIOD_NS INT64_C(1000000)
#define SECOND_NS INT64_C(1000000000)
#define SAMPLES 2000

struct load {
    int background;
    atomic_int ready;
    atomic_int stop;
    atomic_ulong batches;
};

static int64_t now_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) {
        perror("clock_gettime");
        exit(1);
    }
    return ts.tv_sec * SECOND_NS + ts.tv_nsec;
}

static void *geometry(void *arg)
{
    struct load *load = arg;
    /* On Linux the nice value applies to this thread alone. */
    if (load->background && setpriority(PRIO_PROCESS, 0, 15)) {
        atomic_store(&load->ready, -errno);
        return NULL;
    }
    double x = 1, y = 0;
    volatile double sink = 0;
    atomic_store(&load->ready, 1);
    while (!atomic_load(&load->stop)) {
        for (int i = 0; i < 1024; ++i) {
            double next = 0.8 * x - 0.6 * y;
            y = 0.6 * x + 0.8 * y;
            x = next;
        }
        sink = x + y;
        atomic_fetch_add(&load->batches, 1);
    }
    (void)sink;
    return NULL;
}

static int compare_time(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static int phase(const char *name, int mode)
{
    struct load load = {.background = mode == 2};
    pthread_t worker;
    int64_t response[SAMPLES];
    int missed = 0;
    volatile double position = 0;
    if (mode) {
        int error = pthread_create(&worker, NULL, geometry, &load);
        if (error) {
            fprintf(stderr, "pthread_create: %s\n", strerror(error));
            return 1;
        }
        int ready;
        while ((ready = atomic_load(&load.ready)) == 0)
            sched_yield();
        if (ready < 0) {
            pthread_join(worker, NULL);
            fprintf(stderr, "setpriority: %s\n", strerror(-ready));
            return 1;
        }
    }

    unsigned long before = atomic_load(&load.batches);
    int64_t start = now_ns();
    for (int i = 0; i < SAMPLES; ++i) {
        int64_t release = start + (i + 1) * PERIOD_NS;
        struct timespec target = {release / SECOND_NS, release % SECOND_NS};
        int error;
        do {
            error = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, NULL);
        } while (error == EINTR);
        if (error) {
            fprintf(stderr, "clock_nanosleep: %s\n", strerror(error));
            exit(1);
        }
        /* Synthetic feedback calculation, with no physical device access. */
        double setpoint = (double)(i % 100);
        for (int j = 0; j < 256; ++j)
            position += (setpoint - position) * 0.01;
        response[i] = now_ns() - release;
        missed += response[i] > PERIOD_NS;
    }
    int64_t elapsed = now_ns() - start;
    unsigned long batches = atomic_load(&load.batches) - before;
    if (mode) {
        atomic_store(&load.stop, 1);
        pthread_join(worker, NULL);
    }
    qsort(response, SAMPLES, sizeof response[0], compare_time);
    printf("%-12s %5d %10.1f %10.1f %12.0f\n", name, missed,
           (double)response[SAMPLES * 99 / 100 - 1] / 1000.0,
           (double)response[SAMPLES - 1] / 1000.0,
           (double)batches * 1024.0 * 1e9 / (double)elapsed);
    fflush(stdout);
    return 0;
}

int robotics_benchmark(void)
{
    cpu_set_t allowed;
    if (sched_getaffinity(0, sizeof allowed, &allowed)) {
        perror("sched_getaffinity");
        return 1;
    }
    size_t cpu = 0;
    while (cpu < CPU_SETSIZE && !CPU_ISSET(cpu, &allowed))
        ++cpu;
    if (cpu == CPU_SETSIZE)
        return 1;
    CPU_ZERO(&allowed);
    CPU_SET(cpu, &allowed);
    if (sched_setaffinity(0, sizeof allowed, &allowed)) {
        perror("sched_setaffinity");
        return 1;
    }
    printf("Synthetic Linux CPU test on CPU %zu, %d cycles per phase, 1 ms deadline\n",
           cpu, SAMPLES);
    puts("Phase         Miss   p99 (us)   max (us)  rotations/s");
    return phase("control", 0) || phase("competing", 1) || phase("background", 2);
}
