PROJECT := loneos
ARCH    ?= arm32
QEMU_OPT ?= 1
QEMU_ARGS ?=
DISK_MB ?= 128

ifeq ($(ARCH),arm64)
CROSS   ?= aarch64-none-elf-
CC      := $(CROSS)gcc
AS      := $(CROSS)gcc
LD      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy

CFLAGS  := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -O2 -Wall -Wextra \
           -march=armv8-a -mgeneral-regs-only -Iinclude -DARCH_ARM64 -DPLATFORM_VIRT
ASFLAGS := $(CFLAGS)
LDFLAGS := -T linker64.ld -nostdlib
QEMU_MACHINE := virt,gic-version=3,virtualization=on
QEMU_CPU := cortex-a72
QEMU_CPUS := $(or $(CPUS),4)
QEMU_MEM := $(or $(MEMORY),1024M)
QEMU_VIRTIO_ARGS ?= -drive if=none,id=vdisk,file=$(BUILD_DIR)/disk.img,format=raw -device virtio-blk-device,drive=vdisk -device virtio-rng-device -device virtio-net-device

KERNEL_OBJS := \
	arch/arm64/virt/start.o \
	kernel/kernel.o \
	kernel/smp.o \
	kernel/driver.o \
	kernel/virtio_blk.o \
	kernel/swap.o \
	kernel/scheduler.o \
	kernel/uart.o \
	kernel/timer.o \
	kernel/vic.o \
	kernel/interrupts.o \
	kernel/syscall.o \
	kernel/posix.o \
	kernel/elf.o \
	kernel/fs.o \
	kernel/libc.o

USER_OBJS := \
	user/entry64.o \
	user/init.o \
	user/syscall.o \
	user/lib/kernel_api.o \
	user/lib/driver_sdk.o \
	user/lib/stdlib.o \
	user/lib/string.o
else
CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
AS      := $(CROSS)gcc
LD      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy

CFLAGS  := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -O2 -Wall -Wextra \
           -marm -mcpu=arm926ej-s -Iinclude -DARCH_ARM32 -DPLATFORM_VERSATILEPB
ASFLAGS := $(CFLAGS)
LDFLAGS := -T linker.ld -nostdlib
QEMU_MACHINE := versatilepb
QEMU_CPU := arm926
QEMU_CPUS := $(or $(CPUS),1)
QEMU_MEM := $(or $(MEMORY),512M)
QEMU_VIRTIO_ARGS :=

KERNEL_OBJS := \
	arch/arm/versatilepb/start.o \
	kernel/kernel.o \
	kernel/smp.o \
	kernel/driver.o \
	kernel/virtio_blk.o \
	kernel/swap.o \
	kernel/scheduler.o \
	kernel/uart.o \
	kernel/timer.o \
	kernel/vic.o \
	kernel/interrupts.o \
	kernel/syscall.o \
	kernel/posix.o \
	kernel/elf.o \
	kernel/fs.o \
	kernel/libc.o

USER_OBJS := \
	user/entry.o \
	user/init.o \
	user/syscall.o \
	user/lib/kernel_api.o \
	user/lib/driver_sdk.o \
	user/lib/stdlib.o \
	user/lib/string.o
endif

ifeq ($(QEMU_OPT),1)
CFLAGS += -O3 -fomit-frame-pointer -flto
LDFLAGS += -flto
endif

OBJS := $(KERNEL_OBJS) $(USER_OBJS)

BUILD_DIR := build/$(ARCH)

all: $(BUILD_DIR)/kernel.elf

$(BUILD_DIR)/kernel.elf: $(OBJS) | $(BUILD_DIR)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(AS) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir $(BUILD_DIR)

clean:
	rm -rf build $(OBJS)

run: $(BUILD_DIR)/kernel.elf $(BUILD_DIR)/disk.img
ifeq ($(ARCH),arm64)
	qemu-system-aarch64 -M $(QEMU_MACHINE) -cpu $(QEMU_CPU) -smp $(QEMU_CPUS) -m $(QEMU_MEM) -accel tcg,thread=multi -nographic -serial mon:stdio -kernel $(BUILD_DIR)/kernel.elf $(QEMU_VIRTIO_ARGS) $(QEMU_ARGS)
else
	qemu-system-arm -M $(QEMU_MACHINE) -cpu $(QEMU_CPU) -smp $(QEMU_CPUS) -m $(QEMU_MEM) -accel tcg,thread=multi -nographic -serial mon:stdio -kernel $(BUILD_DIR)/kernel.elf $(QEMU_ARGS)
endif

$(BUILD_DIR)/disk.img: | $(BUILD_DIR)
	python -c "from pathlib import Path; p = Path(r'$(BUILD_DIR)/disk.img'); p.parent.mkdir(parents=True, exist_ok=True); f = open(p, 'wb'); f.truncate($(DISK_MB) * 1024 * 1024); f.close()"

qemu-disk: $(BUILD_DIR)/disk.img

toolchain-check:
	$(CC) --version
	$(AS) --version

asm:
	@if [ -z "$(SRC)" ]; then echo "Usage: make ARCH=<arm32|arm64> asm SRC=path/to/file.S"; exit 1; fi
	$(AS) $(ASFLAGS) -c $(SRC) -o $(BUILD_DIR)/$(notdir $(SRC:.S=.o))

pdf:
	python tools/generate_instructions_pdf.py docs/instructions.md docs/loneos-instructions.pdf

editor-readiness:
	python tools/editor_readiness.py

.PHONY: all clean run toolchain-check asm pdf qemu-disk editor-readiness
