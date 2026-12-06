# SPDX-License-Identifier: MIT OR GPL-2.0-only
# Kbuild Makefile for softspace_cavity & virtio_softspace (Omarchy Arch Linux kernel profile)

obj-$(CONFIG_SOFTSPACE_CAVITY) += softspace_cavity.o
softspace_cavity-y := softspace_cavity_main.o

obj-$(CONFIG_VIRTIO_SOFTSPACE) += virtio_softspace.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

ifeq ($(CONFIG_SOFTSPACE_CAVITY),)
obj-m += softspace_cavity.o virtio_softspace.o
endif

modules:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

modules_install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
