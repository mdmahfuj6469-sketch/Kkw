# language: Makefile, kbuild out-of-tree module
obj-m += driver.o

# clang 11 on arm64 must not emit outline atomics — 4.14 kernel has none
ccflags-y += $(call cc-option,-mno-outline-atomics,)

KDIR          ?= ../kernel
PWD           := $(shell pwd)
ARCH          ?= arm64
CROSS_COMPILE ?= aarch64-linux-gnu-
LOCALVERSION  ?= -esp

all:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) \
		LOCALVERSION=$(LOCALVERSION) KCFLAGS="-mno-outline-atomics -Wno-error" modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
