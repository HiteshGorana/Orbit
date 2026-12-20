// Measure the running manager plus its recovery worker, outside the app.
// One fully occupied core is 100%. Do not round the result before comparison.
#include <libproc.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    pid_t pid;
    uint64_t started;
} Process;

static double secondsPerTick;

static double cpu(Process *process) {
    struct rusage_info_v2 usage;
    if (proc_pid_rusage(process->pid, RUSAGE_INFO_V2, (rusage_info_t *)&usage) ||
        (process->started && process->started != usage.ri_proc_start_abstime)) {
        fprintf(stderr, "Process %d exited, restarted or is inaccessible. Repeat the test.\n", process->pid);
        exit(2);
    }
    process->started = usage.ri_proc_start_abstime;
    return (usage.ri_user_time + usage.ri_system_time) * secondsPerTick;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "Usage: idle-test manager-pid worker-pid\n");
        return 2;
    }
    Process manager = {.pid = atoi(argv[1])}, worker = {.pid = atoi(argv[2])};
    struct proc_bsdinfo info;
    if (manager.pid <= 0 || worker.pid <= 0 ||
        proc_pidinfo(worker.pid, PROC_PIDTBSDINFO, 0, &info, sizeof info) != sizeof info ||
        info.pbi_ppid != (unsigned)manager.pid || strcmp(info.pbi_comm, "Orbit")) {
        fprintf(stderr, "Expected the running Orbit app and its recovery child.\n");
        return 2;
    }

    mach_timebase_info_data_t timebase;
    mach_timebase_info(&timebase);
    secondsPerTick = 1e-9 * timebase.numer / timebase.denom;
    puts("Measuring Orbit for 60 seconds. Leave the desktop idle.");
    fflush(stdout);
    double appStart = cpu(&manager), workerStart = cpu(&worker);
    double last = appStart + workerStart, peak = 0;
    uint64_t start = mach_absolute_time(), previous = start;
    int above = 0;
    for (int i = 0; i < 60; i++) {
        sleep(1);
        double total = cpu(&manager) + cpu(&worker);
        uint64_t now = mach_absolute_time();
        double percent = 100 * (total - last) / ((now - previous) * secondsPerTick);
        if (percent >= 0.2)
            above++;
        if (percent > peak)
            peak = percent;
        previous = now;
        last = total;
    }
    double elapsed = (previous - start) * secondsPerTick;
    double average = 100 * (last - appStart - workerStart) / elapsed;
    printf("%.2fs combined average %.4f%%, peak interval %.4f%%, intervals >= 0.2%%: %d/60\n", elapsed, average, peak,
           above);
    return average < 0.2 ? 0 : 1;
}
