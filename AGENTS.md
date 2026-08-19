# EMBEDDED

Small collection of standalone C programs for Linux embedded/systems-level measurement.

## Structure

- `measure_interrupts.c` — Reads `/proc/interrupts` to measure interrupt frequency per CPU line over time.
- `semantic_compare.c` — Generates random word-frequency vectors and computes cosine similarity (uses `-lm`).
- `measure_interrupts` — Pre-compiled binary (do not overwrite without reason).
- `sensor_driver.c` — Linux kernel module: character device driver for simulated sensor data (temp/humidity/light/accel).
- `sensor_app.c` — User-space test app for the sensor driver (reads `/dev/sensor`, uses ioctl).
- `Makefile` — Builds the kernel module and sensor_app.

## Build

### Standalone programs (no Makefile needed)

```sh
gcc -O2 -o measure_interrupts measure_interrupts.c
gcc -O2 -o semantic_compare semantic_compare.c -lm
```

### Sensor driver + app (requires kernel headers)

```sh
make          # builds sensor_driver.ko and sensor_app
make load     # sudo insmod sensor_driver.ko
make unload   # sudo rmmod sensor_driver
make clean    # removes build artifacts
```

Override kernel build dir: `make KDIR=/path/to/kernel/build`

## Running

```sh
# measure_interrupts: [iterations] [interval_seconds]
./measure_interrupts 5 0.5

# semantic_compare: no arguments
./semantic_compare

# sensor_app: requires loaded driver (sudo make load first)
./sensor_app                # default: temperature, 1s interval
./sensor_app -t 2 -r 500   # light sensor, 500ms interval
./sensor_app -n 10          # read 10 samples then exit
./sensor_app -i             # interactive: change sensor type at runtime
./sensor_app -w             # use write() instead of ioctl to set type
```

`measure_interrupts` reads `/proc/interrupts` and must run on Linux. It prints per-iteration interrupt deltas.
`sensor_app` requires the driver loaded first (`sudo make load`).

## Conventions

- C99, no external dependencies beyond libc (and libm for semantic_compare).
- No test suite, linter, or formatter configured.
- `opencode.json` enables LSP only.
