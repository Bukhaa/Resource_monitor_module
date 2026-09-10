#include "monitor.h"

static struct proc_dir_entry * monitor_proc_file;
static struct timer_list update_timer;
static system_stats current_stats;
static DEFINE_SPINLOCK(stats_lock);

static void get_cpus_info(system_stats * stats)
{
    u64 user, nice, system, idle, iowait, irq, softirq;
    u64 total, used;
    static u64 prev_total[MAX_CPUS] = {0};
    static u64 prev_used[MAX_CPUS]  = {0};
    int cpu;

    stats->cpu_count = 0;

    for_each_possible_cpu(cpu)
    {
        struct kernel_cpustat kstat;

        kcpustat_cpu_fetch(&kstat, cpu);

        user    = kstat.cpustat[CPUTIME_USER];
        nice    = kstat.cpustat[CPUTIME_NICE];
        system  = kstat.cpustat[CPUTIME_SYSTEM];
        idle    = kstat.cpustat[CPUTIME_IDLE];
        iowait  = kstat.cpustat[CPUTIME_IOWAIT];
        irq     = kstat.cpustat[CPUTIME_IRQ];
        softirq = kstat.cpustat[CPUTIME_SOFTIRQ];

        used = user + nice + system + irq + softirq;
        total = used + idle + iowait;

        if (prev_total[cpu] != 0 && total > prev_total[cpu])
        {
            u64 total_diff = total - prev_total[cpu];
            u64 used_diff = used - prev_used[cpu];
            stats->cpu_usage[cpu] = (used_diff * 100) / total_diff;
        } else {
            stats->cpu_usage[cpu] = 0;
        }

        prev_total[cpu] = total;
        prev_used[cpu] = used;
        stats->cpu_count++;
    }
}

static void get_memory_info(system_stats * stats)
{
    struct sysinfo mem_info;

    si_meminfo(&mem_info);
    stats->total_memory = mem_info.totalram * mem_info.mem_unit;
    stats->free_memory = mem_info.freeram * mem_info.mem_unit;
    stats->available_memory = si_mem_available() * PAGE_SIZE;
    stats->buffer_memory = mem_info.bufferram * mem_info.mem_unit;
    stats->cached_memory = global_node_page_state(NR_FILE_PAGES) * PAGE_SIZE - stats->buffer_memory;
    stats->shared_memory = mem_info.sharedram * mem_info.mem_unit;
}

static void get_process_info(system_stats * stats)
{
    struct task_struct * task;
    int processes = 0, running = 0, sleeping = 0;

    rcu_read_lock();
    for_each_process(task)
    {
        processes++;
        if (task->__state == TASK_RUNNING)
            running++;
        if (task->__state & (TASK_INTERRUPTIBLE | TASK_UNINTERRUPTIBLE))
            sleeping++;
    }
    rcu_read_unlock();

    stats->processes = processes;
    stats->running_processes = running;
    stats->sleeping_processes = sleeping;
}

static void update_stats(system_stats * stats)
{
    ktime_get_ts64(&stats->last_update);

    get_process_info(stats);
    get_memory_info(stats);
    get_cpus_info(stats);
}

static int proc_show_stats(struct seq_file * m, void * v)
{
    unsigned long flags;

    spin_lock_irqsave(&stats_lock, flags);
    system_stats  * stats = &current_stats;

    seq_printf(m, "System Resource Monitor\n");
    seq_printf(m, "Last Update: %lld.%09ld\n", 
               stats->last_update.tv_sec, stats->last_update.tv_nsec);
    seq_printf(m, "Update Interval: %d ms\n", UPDATE_INTERVAL_MS);
    seq_printf(m, "=======================\n\n");

    seq_printf(m, "Processes:\n");
    seq_printf(m, "  Total:     %u\n", stats->processes);
    seq_printf(m, "  Running:   %u\n", stats->running_processes);
    seq_printf(m, "  Sleeping:   %u\n", stats->sleeping_processes);
    seq_printf(m, "\n");

    seq_printf(m, "Memory:\n");
    seq_printf(m, "  Total:     %lu MB\n", stats->total_memory / (TRANSFER_MB_SIZE));
    seq_printf(m, "  Free:      %lu MB\n", stats->free_memory / (TRANSFER_MB_SIZE));
    seq_printf(m, "  Available: %lu MB\n", stats->available_memory / (TRANSFER_MB_SIZE));
    seq_printf(m, "  Buffers:   %lu MB\n", stats->buffer_memory / (TRANSFER_MB_SIZE));
    seq_printf(m, "  Cached:    %lu MB\n", stats->cached_memory / (TRANSFER_MB_SIZE));
    seq_printf(m, "  Shared:    %lu MB\n", stats->shared_memory / (TRANSFER_MB_SIZE));
    seq_printf(m, "\n");

    seq_printf(m, "CPU Usage:\n");
    for (int i = 0; i < stats->cpu_count; ++i)
        seq_printf(m, "  cpu%d: %u%%\n", i, stats->cpu_usage[i]);

    spin_unlock_irqrestore(&stats_lock, flags);
    return 0;
}

static int proc_open_stats(struct inode * inode, struct file * file)
{
    return single_open(file, proc_show_stats, NULL);
}

#ifdef HAVE_PROC_OPS
    static const struct proc_ops proc_file_fops = {
        .proc_open = proc_open_stats,
        .proc_read = seq_read,
        .proc_lseek = seq_lseek,
        .proc_release = single_release,
    };
#else
    static const struct file_operations proc_file_fops = {
        .owner = THIS_MODULE,
        .open = proc_open_stats,
        .read = seq_read,
        .llseek  = seq_lseek,
        .release = single_release,
    };
#endif

static void timer_callback(struct timer_list * t)
{
    unsigned long flags;

    spin_lock_irqsave(&stats_lock, flags);
    update_stats(&current_stats);
    spin_unlock_irqrestore(&stats_lock, flags);

    mod_timer(&update_timer, jiffies + msecs_to_jiffies(UPDATE_INTERVAL_MS));
}

static int __init monitor_init(void)
{
    monitor_proc_file = proc_create(PROCFS_NAME, 0644, NULL, &proc_file_fops);
    if (NULL == monitor_proc_file)
    {
        remove_proc_entry(PROCFS_NAME, NULL);
        pr_alert("Error:Could not initialize /proc/%s\n", PROCFS_NAME);
        return -ENOMEM;
    }

    timer_setup(&update_timer, timer_callback, 0);

    update_stats(&current_stats);

    mod_timer(&update_timer, jiffies + msecs_to_jiffies(UPDATE_INTERVAL_MS));

    pr_info("/proc/%s created\n", PROCFS_NAME);

    return 0;
}

static void __exit monitor_exit(void)
{
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 0, 0)
    timer_delete_sync(&update_timer);
#else
    del_timer_sync(&update_timer);
#endif
    remove_proc_entry(PROCFS_NAME, NULL);
    pr_info("/proc/%s removed\n", PROCFS_NAME);
}

module_init(monitor_init);
module_exit(monitor_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Bukha");
MODULE_DESCRIPTION("Resource monitor module");