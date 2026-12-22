ifneq ($(KERNELRELEASE),)
obj-m := sbpipe.o
else
KDIR ?= /lib/modules/$(shell uname -r)/build
TOOLCHAIN ?= $(HOME)/toolchains/gcc13-24.04.1/root/usr/bin
KCC ?= aarch64-linux-gnu-gcc-13
ifneq ($(wildcard $(TOOLCHAIN)/$(KCC)),)
export PATH := $(TOOLCHAIN):$(PATH)
CC_ARG := CC=$(KCC)
endif

.PHONY: all clean
all:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" $(CC_ARG) modules
clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
endif
