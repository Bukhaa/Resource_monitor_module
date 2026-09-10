#ifndef RESOURCE_MONITOR_H
#define RESOURCE_MONITOR_H

#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/mm.h>
#include <linux/version.h>
#include <linux/sched.h>
#include <linux/timer.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/version.h>
#include <linux/cpumask.h>
#include <linux/smp.h>
#include <linux/kernel_stat.h>

#define PROCFS_NAME        "monitor_resource"
#define UPDATE_INTERVAL_MS 2000
#define TRANSFER_MB_SIZE   1024 * 1024
#define MAX_CPUS           NR_CPUS

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
    #define HAVE_PROC_OPS
#endif

typedef struct system_stats
{
    unsigned int processes;
    unsigned int running_processes;
    unsigned int sleeping_processes;

    unsigned long total_memory;
    unsigned long free_memory;
    unsigned long available_memory;
    unsigned long buffer_memory;
    unsigned long cached_memory;
    unsigned long shared_memory;

    unsigned int cpu_count;
    unsigned int cpu_usage[MAX_CPUS];

    struct timespec64 last_update;
} system_stats;

#endif