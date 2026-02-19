# LoneOS Instructions

## 1) Build and run

- ARM32 build: `make ARCH=arm32`
- ARM64 build: `make ARCH=arm64`
- ARM32 run: `make ARCH=arm32 run`
- ARM64 run: `make ARCH=arm64 run`

## 2) High-memory VM configuration

LoneOS is configured for larger QEMU memory sizes by default:

- ARM32 run default: `MEMORY=512M`
- ARM64 run default: `MEMORY=1024M`

You can override memory at runtime:

- `make ARCH=arm64 MEMORY=2048M run`
- `make ARCH=arm32 MEMORY=768M run`

QEMU performance knobs:

- `CPUS=<n>`: configure guest vCPU count
- `QEMU_OPT=1`: enable `-O3 -fomit-frame-pointer -flto`
- `QEMU_ARGS="..."`: append custom QEMU command arguments
- `DISK_MB=<n>`: size of default ARM64 virtio disk image in MiB

Examples:

- `make ARCH=arm64 CPUS=8 MEMORY=4096M QEMU_ARGS="-device virtio-rng-device" run`
- `make ARCH=arm64 CPUS=4 QEMU_ARGS="-device virtio-net-device -device virtio-blk-device" run`

Disk image helper target:

- `make ARCH=arm64 qemu-disk`

Heap growth (`sbrk`) is page-aligned and bounded for VM safety:

- ARM32 heap window: 128 MiB
- ARM64 heap window: 512 MiB

## 3) Assembly compiler accessibility

Toolchain visibility:

- `make ARCH=arm32 toolchain-check`
- `make ARCH=arm64 toolchain-check`

Compile any assembly source directly:

- `make ARCH=arm32 asm SRC=arch/arm/versatilepb/start.S`
- `make ARCH=arm64 asm SRC=arch/arm64/virt/start.S`

## 4) User-to-kernel interface library

A kernel interface library is available for userland code:

- Header: `include/user/kernel_api.h`
- Implementation: `user/lib/kernel_api.c`

Exposed APIs:

- `kapi_write`
- `kapi_sleep_ticks`
- `kapi_ticks`
- `kapi_fs_write`
- `kapi_fs_read`
- `kapi_driver_list`

## 5) Driver writing system

Driver framework files:

- Interface: `include/driver.h`
- Registry/runtime: `kernel/driver.c`

Core concepts:

- Register driver: `driver_register(&my_driver)`
- Probe all drivers at boot: `driver_probe_all()`
- Enumerate loaded drivers: `driver_list()`

Minimal kernel driver template:

```c
#include "driver.h"

static int my_driver_probe(void) {
    return 0;
}

static const KernelDriver g_my_driver = {
    .name = "my.driver",
    .probe = my_driver_probe,
    .irq = 0,
};

void register_my_driver(void) {
    driver_register(&g_my_driver);
}
```

To expose to userland shell, use the `drivers` command.

QEMU virtio integration:

- On `ARCH=arm64` (`virt` machine), LoneOS scans `virtio-mmio` slots and auto-registers detected devices.
- Detected classes include: `net`, `blk`, `console`, `rng`, `balloon`, `scsi`, `9p`, `gpu`, `input`, `vsock`, `mem`.
- Filesystem writes are persisted through virtio block sectors when `virtio-blk` is available, so shell `write` data survives reboot on the same disk image.
- This provides broad QEMU device discovery coverage; protocol-complete implementations for every QEMU backend are out of current kernel scope.

## 6) Generate PDF

Generate this instruction document as PDF:

- `make pdf`

Output file:

- `docs/loneos-instructions.pdf`

## 7) SMP capability (QEMU ARM64)

- SMP bring-up is enabled on `ARCH=arm64` through per-core startup flow in `arch/arm64/virt/start.S` and `kernel/smp.c`.
- Secondary cores are brought online and parked with low-overhead wait loops until scheduled work is implemented.
- Tune core count with `CPUS=<n>` (example: `make ARCH=arm64 CPUS=8 run`).

## 8) Scheduler capability

- Queue-based multi-level scheduler is implemented in `kernel/scheduler.c`.
- Runtime policy includes multiple queues, per-level quanta, priority aging/boosting, and switch accounting.
- Tick integration:
    - ARM32: timer IRQ tick path
    - ARM64: timer polling during syscall flow
- Shell command: `sched`

## 9) 10 MiB swap queue-stack

- Swap queue-stack is implemented in `kernel/swap.c` and reserved at `10 MiB`.
- Scheduler periodically snapshots task stack pages (4 KiB) into swap queue slots.
- Queue metadata tracks `queued`, `writes`, and `drops` and is queryable from shell.
- Shell command: `swap`

## 10) Emacs/vi compilation readiness

- Track progress with: `make editor-readiness`
- Current status: foundational layers are present, including ELF segment loading, but full in-OS editor compilation requires additional kernel features (MMU/process model/exec handoff/VFS/TTY/signals).

## 11) Minimal execve / ELF validation

- Place an ELF file into the filesystem and run: `exec <name>` from shell.
- Behavior:
    - Missing file -> `exec: file not found`
    - Invalid ELF -> `exec: not a valid ELF`
    - Valid ELF parse + segment load -> `exec: ELF loaded, execution path not yet enabled`

## 12) Multiprocessing + POSIX subset

Implemented process/syscall subset includes:

- `fork`, `waitpid`, `getpid`, `getppid`, `kill`, `yield`
- `open`, `close`, `read`, `write` (fd), `lseek`, `fstat`
- `chdir`, `getcwd`, `unlink`, `dup`, `dup2`, `pipe`, `sbrk`
- `stat(path)`, `isatty(fd)`, `ioctl(termios)` baseline
- `select`/`poll` compatibility stubs
- `gettimeofday`, `clock_gettime`, `nanosleep`, `fcntl`
- kernel debug + introspection: memory inspect, address analysis, debug log level controls

Shell verification commands:

- `pid`
- `ps`
- `forkdemo`
- `cwd`
- `chdir <path>`
- `unlink <name>`
- `tty`
- `tcget`
- `tcset`
- `poll`
- `select`
- `stat <name>`
- `time`
- `clock`
- `sleepns <ns>`
- `fcntl <fd>`
- `mem <hex> <n>`
- `addr <hex>`
- `klog`
- `dbg <0..3>`

## 13) Built-in binary game

- Command: `bgame`
- Gameplay: guess a 5-bit binary value (`00000..11111`) with high/low hints.
