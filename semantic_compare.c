#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

#define NUM_WORDS 300000
#define VOCAB_SIZE 71

const char *WORD_POOL[VOCAB_SIZE] = {
    "the", "system", "learning", "data", "model", "network", "process",
    "algorithm", "intelligence", "computer", "science", "machine", "deep",
    "neural", "training", "test", "output", "input", "accuracy", "loss",
    "function", "layer", "gradient", "optimize", "batch", "epoch", "tensor",
    "matrix", "vector", "probability", "decision", "rule", "logic", "pattern",
    "signal", "noise", "feature", "label", "classification", "regression",
    "cluster", "dimension", "memory", "cache", "kernel", "node", "edge",
    "graph", "tree", "leaf", "root", "branch", "cycle", "loop", "state",
    "action", "reward", "policy", "environment", "agent", "exploration",
    "exploitation", "value", "function", "prediction", "inference", "validation"
};

double compute_elapsed(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
}

int main(void) {
    srand(42);

    int *freq1 = calloc(VOCAB_SIZE, sizeof(int));
    int *freq2 = calloc(VOCAB_SIZE, sizeof(int));
    if (!freq1 || !freq2) {
        fprintf(stderr, "Memory allocation failed\n");
        free(freq1); free(freq2);
        return 1;
    }

    struct timespec t_start, t_gen_end, t_compute_end;

    clock_gettime(CLOCK_MONOTONIC, &t_start);

    for (int i = 0; i < NUM_WORDS; i++) {
        freq1[rand() % VOCAB_SIZE]++;
        freq2[rand() % VOCAB_SIZE]++;
    }

    clock_gettime(CLOCK_MONOTONIC, &t_gen_end);

    double dot = 0.0, norm1_sq = 0.0, norm2_sq = 0.0;
    for (int i = 0; i < VOCAB_SIZE; i++) {
        dot      += (double)freq1[i] * (double)freq2[i];
        norm1_sq += (double)freq1[i] * (double)freq1[i];
        norm2_sq += (double)freq2[i] * (double)freq2[i];
    }
    double cos_sim = dot / (sqrt(norm1_sq) * sqrt(norm2_sq));

    clock_gettime(CLOCK_MONOTONIC, &t_compute_end);

    double gen_time    = compute_elapsed(t_start, t_gen_end) * 1000;
    double compute_ms  = compute_elapsed(t_gen_end, t_compute_end) * 1000;

    printf("Paragraph word counts: %d (each)\n", NUM_WORDS);
    printf("Vocabulary size: %d unique words\n", VOCAB_SIZE);
    printf("Similarity score: %.6f\n", cos_sim);
    printf("Percentage match: %.2f%%\n", cos_sim * 100);
    printf("Generation time: %.4f ms\n", gen_time);
    printf("Computation latency: %.4f ms\n", compute_ms);

    free(freq1);
    free(freq2);
    return 0;
}