#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <signal.h>

#define DEVICE_PATH  "/dev/sensor"

#define SENSOR_MAGIC    'S'
#define SENSOR_SET_TYPE _IOW(SENSOR_MAGIC, 1, int)
#define SENSOR_GET_TYPE _IOR(SENSOR_MAGIC, 2, int)
#define SENSOR_SET_RATE _IOW(SENSOR_MAGIC, 3, int)
#define SENSOR_GET_RATE _IOR(SENSOR_MAGIC, 4, int)
#define SENSOR_RESET    _IO(SENSOR_MAGIC, 5)

#define SENSOR_TEMP     0
#define SENSOR_HUMID    1
#define SENSOR_LIGHT    2
#define SENSOR_ACCEL    3

static volatile int running = 1;

static void handle_sigint(int sig)
{
    (void)sig;
    running = 0;
}

static const char *type_name(int t)
{
    switch (t) {
    case SENSOR_TEMP:  return "Temperature";
    case SENSOR_HUMID: return "Humidity";
    case SENSOR_LIGHT: return "Light";
    case SENSOR_ACCEL: return "Accelerometer";
    }
    return "Unknown";
}

static void print_usage(const char *prog)
{
    fprintf(stderr,
        "Usage: %s [options]\n"
        "  -t <type>   Sensor type: 0=temp 1=humid 2=light 3=accel (default: 0)\n"
        "  -r <ms>     Sample interval in ms (default: 1000, range: 10-10000)\n"
        "  -n <count>  Number of samples to read then exit (default: infinite)\n"
        "  -i          Interactive mode: type 0-3 to change sensor at runtime\n"
        "  -w          Use write() to set sensor type instead of ioctl\n"
        "  -h          Show this help\n",
        prog);
}

int main(int argc, char *argv[])
{
    int fd;
    int sensor_type = SENSOR_TEMP;
    int rate_ms = 1000;
    int max_samples = -1;
    int interactive = 0;
    int use_write = 0;
    int opt;

    while ((opt = getopt(argc, argv, "t:r:n:iwh")) != -1) {
        switch (opt) {
        case 't': sensor_type = atoi(optarg); break;
        case 'r': rate_ms = atoi(optarg); break;
        case 'n': max_samples = atoi(optarg); break;
        case 'i': interactive = 1; break;
        case 'w': use_write = 1; break;
        case 'h': print_usage(argv[0]); return 0;
        default:  print_usage(argv[0]); return 1;
        }
    }

    if (sensor_type < 0 || sensor_type > SENSOR_ACCEL) {
        fprintf(stderr, "Invalid sensor type: %d (valid: 0-3)\n", sensor_type);
        return 1;
    }
    if (rate_ms < 10 || rate_ms > 10000) {
        fprintf(stderr, "Invalid rate: %d ms (valid: 10-10000)\n", rate_ms);
        return 1;
    }

    signal(SIGINT, handle_sigint);

    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "Cannot open %s: %s\n", DEVICE_PATH, strerror(errno));
        fprintf(stderr, "Load the driver first: sudo insmod sensor_driver.ko\n");
        return 1;
    }

    if (use_write) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", sensor_type);
        if (write(fd, buf, strlen(buf)) < 0) {
            fprintf(stderr, "write failed: %s\n", strerror(errno));
            close(fd);
            return 1;
        }
    } else {
        if (ioctl(fd, SENSOR_SET_TYPE, &sensor_type) < 0) {
            fprintf(stderr, "ioctl SET_TYPE failed: %s\n", strerror(errno));
            close(fd);
            return 1;
        }
    }

    if (ioctl(fd, SENSOR_SET_RATE, &rate_ms) < 0) {
        fprintf(stderr, "ioctl SET_RATE failed: %s\n", strerror(errno));
        close(fd);
        return 1;
    }

    printf("Sensor device: %s\n", DEVICE_PATH);
    printf("Type: %d (%s)\n", sensor_type, type_name(sensor_type));
    printf("Rate: %d ms\n", rate_ms);
    printf("Press Ctrl+C to stop\n\n");

    char buf[256];
    int count = 0;

    while (running) {
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            printf("[%d] %s", ++count, buf);
        }

        if (interactive && count % 5 == 0) {
            printf("\nChange sensor (0-3, or Enter to keep): ");
            fflush(stdout);

            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(STDIN_FILENO, &fds);

            struct timeval tv = {0, 0};
            if (select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) > 0) {
                char line[16];
                if (fgets(line, sizeof(line), stdin)) {
                    int new_type = atoi(line);
                    if (new_type >= 0 && new_type <= SENSOR_ACCEL) {
                        if (use_write) {
                            char wbuf[16];
                            snprintf(wbuf, sizeof(wbuf), "%d", new_type);
                            if (write(fd, wbuf, strlen(wbuf)) < 0)
                                perror("write");
                        } else {
                            ioctl(fd, SENSOR_SET_TYPE, &new_type);
                        }
                        sensor_type = new_type;
                        printf("  -> Switched to %s\n", type_name(sensor_type));
                    }
                }
            }
        }

        if (max_samples > 0 && count >= max_samples)
            break;

        usleep(rate_ms * 1000);
    }

    printf("\nRead %d samples. Resetting driver.\n", count);
    ioctl(fd, SENSOR_RESET);
    close(fd);
    return 0;
}
