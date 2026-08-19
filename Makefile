KDIR ?= /lib/modules/$(shell uname -r)/build
CC    = gcc
CFLAGS = -O2 -Wall -Wextra

.PHONY: all module app clean load unload

all: module app

module: sensor_driver.ko

sensor_driver.ko: sensor_driver.c
	$(MAKE) -C $(KDIR) M=$(PWD) modules

app: sensor_app

sensor_app: sensor_app.c
	$(CC) $(CFLAGS) -o $@ $<

load:
	sudo insmod sensor_driver.ko
	@echo "Driver loaded. Device: /dev/sensor"

unload:
	sudo rmmod sensor_driver
	@echo "Driver unloaded."

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean 2>/dev/null || true
	rm -f sensor_app
