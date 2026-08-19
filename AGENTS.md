# EMBEDDED

Small collection of standalone C programs for Linux embedded/systems-level measurement.

## Structure

- `measure_interrupts.c` — Reads `/proc/interrupts` to measure interrupt frequency per CPU line over time.
- `semantic_compare.c` — Generates random word-frequency vectors and computes cosine similarity (uses `-lm`).
- `measure_interrupts` — Pre-compiled binary (do not overwrite without reason).

## Build

No Makefile. Compile each file individually:

```sh
gcc -O2 -o measure_interrupts measure_interrupts.c
gcc -O2 -o semantic_compare semantic_compare.c -lm
```

`semantic_compare.c` requires `-lm` (math library). `measure_interrupts.c` has no extra library dependencies.

## Running

```sh
# measure_interrupts: [iterations] [interval_seconds]
./measure_interrupts 5 0.5

# semantic_compare: no arguments
./semantic_compare
```

`measure_interrupts` reads `/proc/interrupts` and must run on Linux. It prints per-iteration interrupt deltas.

## Conventions

- C99, no external dependencies beyond libc (and libm for semantic_compare).
- No test suite, linter, or formatter configured.
- `opencode.json` enables LSP only.
