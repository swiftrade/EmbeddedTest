#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_IRQ_LINES 256
#define MAX_CPUS 16

struct irq_info {
    char name[32];
    long long counts[MAX_CPUS];
};

double elapsed_ms(struct timespec a, struct timespec b) {
    return (b.tv_sec - a.tv_sec) * 1000.0 + (b.tv_nsec - a.tv_nsec) / 1e6;
}

int read_interrupts(struct irq_info *irqs, int max_lines) {
    FILE *fp = fopen("/proc/interrupts", "r");
    if (!fp) {
        perror("Failed to open /proc/interrupts");
        return -1;
    }

    int n_cpus = 0;
    int n_lines = 0;
    char line[1024];

    /* Skip header line to count CPUs */
    if (fgets(line, sizeof(line), fp)) {
        char *p = line;
        while (*p && n_cpus < MAX_CPUS) {
            while (*p == ' ') p++;
            if (*p == 'C' && *(p+1) == 'P' && *(p+2) == 'U') {
                n_cpus++;
                while (*p && *p != ' ') p++;
            } else {
                break;
            }
        }
    }

    /* Read each IRQ line */
    while (fgets(line, sizeof(line), fp) && n_lines < max_lines) {
        char *p = line;
        while (*p == ' ') p++;

        /* Parse IRQ number or name */
        int col = 0;
        char *start = p;
        while (*p && *p != ':' && *p != ' ') p++;
        int len = p - start;
        if (len > 0 && len < 32) {
            memcpy(irqs[n_lines].name, start, len);
            irqs[n_lines].name[len] = '\0';
        }

        if (*p == ':') p++;

        /* Parse per-CPU counts */
        for (int c = 0; c < n_cpus && c < MAX_CPUS; c++) {
            while (*p == ' ') p++;
            if (*p >= '0' && *p <= '9') {
                irqs[n_lines].counts[c] = strtoll(p, &p, 10);
            } else {
                irqs[n_lines].counts[c] = 0;
            }
        }
        n_lines++;
    }

    fclose(fp);
    return n_lines;
}

int main(int argc, char *argv[]) {
    int iterations = 1;
    double interval_sec = 1.0;

    if (argc >= 2) iterations = atoi(argv[1]);
    if (argc >= 3) interval_sec = atof(argv[2]);
    if (iterations < 1) iterations = 1;
    if (interval_sec < 0.01) interval_sec = 0.01;

    struct irq_info prev[MAX_IRQ_LINES];
    struct irq_info curr[MAX_IRQ_LINES];

    memset(prev, 0, sizeof(prev));

    /* Initial read */
    int n_lines = read_interrupts(prev, MAX_IRQ_LINES);
    if (n_lines < 0) return 1;

    printf("Monitoring /proc/interrupts (%d lines)\n", n_lines);
    printf("Interval: %.2f s | Iterations: %d\n\n", interval_sec, iterations);

    struct timespec t_start, t_end;
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    for (int iter = 0; iter < iterations; iter++) {
        usleep((useconds_t)(interval_sec * 1e6));

        n_lines = read_interrupts(curr, MAX_IRQ_LINES);
        if (n_lines < 0) break;

        clock_gettime(CLOCK_MONOTONIC, &t_end);
        double elapsed = elapsed_ms(t_start, t_end) / 1000.0;
        t_start = t_end;

        printf("=== Iteration %d | Elapsed: %.2f s ===\n", iter + 1, elapsed);
        printf("%-12s %12s %s\n", "IRQ", "Total Delta", "Per CPU Delta");
        printf("%-12s %12s %s\n", "---", "-----------", "-------------");

        long long total_delta_sum = 0;
        for (int i = 0; i < n_lines; i++) {
            long long total_delta = 0;
            char cpu_deltas[256] = "";
            char tmp[32];

            for (int c = 0; c < MAX_CPUS; c++) {
                long long delta = curr[i].counts[c] - prev[i].counts[c];
                if (delta < 0) delta = 0;
                total_delta += delta;
                if (delta > 0) {
                    snprintf(tmp, sizeof(tmp), "cpu%d:%lld ", c, delta);
                    strncat(cpu_deltas, tmp, sizeof(cpu_deltas) - strlen(cpu_deltas) - 1);
                }
            }

            if (total_delta > 0) {
                total_delta_sum += total_delta;
                printf("%-12s %12lld %s\n", prev[i].name, total_delta,
                       strlen(cpu_deltas) ? cpu_deltas : "(none)");
            }
        }
        printf("Total interrupt delta: %lld\n\n", total_delta_sum);

        memcpy(prev, curr, sizeof(prev));
    }

    return 0;
}