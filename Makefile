# language: Makefile, out-of-tree kbuild module
ifeq ($(KERNELRELEASE),)
# ---- direct invocation: `make` in this folder ----
KDIR          ?= kernel
O             ?= out
ARCH          ?= arm64
CROSS_COMPILE ?= aarch64-linux-gnu-
LOCALVERSION  ?= -esp

all:
	$(MAKE) -C $(KDIR) O=$(O) M=$(PWD) ARCH=$(ARCH) \
		CROSS_COMPILE=$(CROSS_COMPILE) LOCALVERSION=$(LOCALVERSION) \
		KCFLAGS="-mno-outline-atomics -Wno-error" modules

clean:
	$(MAKE) -C $(KDIR) O=$(O) M=$(PWD) clean
else
# ---- kbuild invocation (make -C kernel M=$PWD modules) ----
ccflags-y += $(call cc-option,-mno-outline-atomics,)
obj-m     += driver.o
endif
