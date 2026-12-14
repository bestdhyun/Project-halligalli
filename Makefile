obj-m += all.o
all-y := dev.o devtest.o hcsr04test.o buzzertest.o

KERNELDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
CC := aarch64-linux-gnu-gcc

default:
	$(MAKE) -C $(KERNELDIR) M=$(PWD) modules
	$(CC) -Wall -o client client.c -lpthread
add:
	$(CC) -Wall -o server server.c -lpthread
	dtc -@ -I dts -O dtb -o my-pdev.dtbo my-pdev-overlay.dts

clean:
	rm -f *.o *.ko *.mod *.mod.c modules.order Module.symvers
	rm -f .*.*.cmd .*.*.*.cmd
	rm -rf .tmp_versions
	rm -f server #client my-pdev.dtbo
