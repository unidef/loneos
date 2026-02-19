# LoneOS (ARM/QEMU)

LoneOS is a freestanding educational ARM OS tuned for QEMU. It currently provides:

- ARM32 (`versatilepb`) and ARM64 (`virt`) boot paths
- UART console + timer + syscall interface
- Driver registry and QEMU `virtio-mmio` discovery
- Virtio block backed persistence (ARM64 `virt`)
- SMP bring-up scaffolding (ARM64 `virt`)
- Queue-based multi-level scheduler with runtime aging and boost
- 10 MiB swap queue-stack written to virtio-blk
- Expanded POSIX/multiprocessing subset (`open/read/write/lseek/fstat/fork/waitpid/getpid/getppid/kill/chdir/getcwd/unlink/dup/dup2/pipe/sbrk` + `execve` ELF parse/segment-load path)
- Additional compatibility tranche: `stat(path)`, `isatty(fd)`, `ioctl(termios)` baseline support
- Additional compatibility tranche: `select`/`poll` stubs for portability probes
- Time and descriptor tranche: `gettimeofday`, `clock_gettime`, `nanosleep`, `fcntl`
- Kernel debug/memory tranche: debug logs/levels, memory byte inspection, address-range analysis
- User system libraries for software and driver-oriented development (`string`, `stdlib`, `kernel_api`, `driver_sdk`)
- Built-in binary game (`bgame`) in userland

## 1) Host prerequisites

You need:

- `make`
- Python 3 (`python`)
- QEMU (`qemu-system-arm`, `qemu-system-aarch64`)
- ARM cross toolchains:
	- ARM32: `arm-none-eabi-gcc`
	- ARM64: `aarch64-none-elf-gcc`

Quick verification:

- `make ARCH=arm32 toolchain-check`
- `make ARCH=arm64 toolchain-check`

## 2) Build procedure

ARM32 build:

- `make ARCH=arm32`

ARM64 build:

- `make ARCH=arm64`

Build outputs:

- ELF image: `build/<arch>/kernel.elf`
- ARM64 virtio disk image (when using `run`): `build/arm64/disk.img`

Clean build artifacts:

- `make clean`

## 3) QEMU run procedure (compiled and ready)

ARM32 basic run:

- `make ARCH=arm32 run`

ARM64 basic run:

- `make ARCH=arm64 run`

High-memory run examples:

- `make ARCH=arm32 MEMORY=512M run`
- `make ARCH=arm64 MEMORY=2048M run`

SMP run examples:

- `make ARCH=arm64 CPUS=4 run`
- `make ARCH=arm64 CPUS=8 MEMORY=4096M run`

QEMU tuning knobs:

- `QEMU_OPT=1` enables aggressive compile/link optimizations (`-O3`, `-flto`)
- `CPUS=<n>` sets vCPU count
- `MEMORY=<size>` sets guest RAM
- `DISK_MB=<n>` sets ARM64 virtio disk size (MiB)
- `QEMU_ARGS="..."` appends raw QEMU args

Create only the ARM64 virtio disk image:

- `make ARCH=arm64 qemu-disk`

## 4) First-boot shell validation procedure

After boot, run:

1. `help`
2. `drivers`
3. `sched`
4. `swap`
5. `mkfs`
6. `write hello test123`
7. `ls`
8. `cat hello`
9. `ps`
10. `forkdemo`
11. `bgame`
12. `tty`
13. `tcget`
14. `tcset`
15. `poll`
16. `select`
17. `stat hello`
18. `time`
19. `clock`
20. `sleepns 1000000`
21. `fcntl 3`
22. `klog`
23. `dbg 2`

For ARM64, reboot with the same disk image and run:

1. `ls`
2. `cat hello`

This validates virtio-blk persistence.

## 4.1) Multiprocessing + POSIX procedure

Process and POSIX validation commands:

- `pid` (shows `getpid/getppid`)
- `ps` (process table snapshot)
- `forkdemo` (fork + kill + waitpid path)
- `cwd` and `chdir <path>`
- `unlink <name>`
- `exec <file>` for ELF parse/load pipeline

Important scope note:

- This release implements a broad practical POSIX subset, not a full POSIX-certified kernel.
- Many software projects now have a better starting point, but full compatibility still requires MMU/process isolation, richer VFS, signals/job control, and full libc/syscall coverage.
- `ioctl` is currently focused on minimal tty/termios flow for compatibility probes, not full device-control coverage.
- `select`/`poll` are compatibility-oriented stubs intended to improve software bring-up, not full event-multiplexing implementations.
- `mem` and `addr` debugging commands are intended for kernel development diagnostics and should be treated as privileged introspection tools.

## 5) Scheduler procedure

Scheduler files:

- `include/scheduler.h`
- `kernel/scheduler.c`

Design:

- Multi-level feedback queue (3 levels)
- Time quanta per level (`2`, `4`, `8` ticks)
- Periodic priority boost to avoid starvation
- Queue-based task selection with context-switch accounting
- Tick source from timer IRQ (ARM32) and timer polling during syscalls (ARM64)

Runtime validation:

- Shell command: `sched`
- Output includes ticks, switches, active queues, and swap write counters.

## 6) 10 MiB swap queue-stack procedure

Swap files:

- `include/swap.h`
- `kernel/swap.c`

Design:

- Fixed 10 MiB swap region (`SWAP_STACK_BYTES`) on virtio-blk
- Queue-backed stack snapshot records (4 KiB snapshot per slot)
- FIFO metadata queue with bounded depth and overwrite/drop accounting
- Snapshot writes are persisted to disk sectors in the swap region

Runtime validation:

- Shell command: `swap`
- Output includes readiness, total bytes, queued entries, writes, and drops.

Notes:

- Swap queue-stack is enabled only when virtio-blk is ready and capacity is sufficient.
- This is a kernel-side queue-stack persistence primitive for scheduler/task snapshots.

## 7) Driver system procedure

Driver framework files:

- Interface: `include/driver.h`
- Runtime: `kernel/driver.c`

Current behavior:

- Built-in drivers register at boot
- ARM64 `virt` scans `virtio-mmio` slots
- Detected classes include: `net`, `blk`, `console`, `rng`, `balloon`, `scsi`, `9p`, `gpu`, `input`, `vsock`, `mem`

User validation:

- Shell command: `drivers`

## 8) SMP procedure (ARM64)

SMP files:

- `kernel/smp.c`
- `include/smp.h`
- `arch/arm64/virt/start.S`

Behavior:

- Primary core initializes kernel and drivers
- Secondary cores enter kernel, announce online state, then park in low-overhead wait loop

Runtime validation:

- Run with `CPUS>1`
- Confirm console output includes secondary core online messages

## 9) ELF/execve milestone procedure

ELF loader files:

- `include/elf.h`
- `kernel/elf.c`

Current `execve` behavior:

- Loads ELF bytes from FS
- Validates ELF magic/class/endianness/type/machine
- Parses program headers and loads `PT_LOAD` segments into a bounded kernel image buffer
- Extracts both original and loaded entry metadata
- Returns `-ENOSYS` after successful load because process execution handoff is not yet implemented

User validation command:

- `exec <filename>`

Expected statuses:

- `file not found` when file missing
- `not a valid ELF` when parse fails
- `ELF loaded, execution path not yet enabled` on successful parse

## 10) Assembly compiler access

Compile any assembly source directly:

- `make ARCH=arm32 asm SRC=arch/arm/versatilepb/start.S`
- `make ARCH=arm64 asm SRC=arch/arm64/virt/start.S`

## 11) Documentation and PDF generation

Instruction sources:

- `docs/instructions.md`
- `docs/gnu-userland-roadmap.md`

Generate instruction PDF:

- `make pdf`

PDF output:

- `docs/loneos-instructions.pdf`

## 12) vi/emacs readiness procedure

Run readiness report:

- `make editor-readiness`

Current status:

- Foundational kernel pieces are present (drivers, storage, scheduler, swap queue-stack, SMP scaffolding, partial POSIX, ELF loading).
- Full in-OS vi/emacs compilation is not yet available.

Developer libraries now available:

- `include/user/string.h` + `user/lib/string.c`
- `include/user/stdlib.h` + `user/lib/stdlib.c`
- `include/user/kernel_api.h` + `user/lib/kernel_api.c`
- `include/user/driver_sdk.h` + `user/lib/driver_sdk.c`

Required remaining milestones:

- MMU + virtual memory management
- Process model (`fork/exec/wait`) with scheduler integration
- Exec handoff from kernel to loaded image with address-space/process isolation
- VFS and richer file/permission model
- TTY/PTY + `termios`/`ioctl` + signals/job control
- libc expansion sufficient for ncurses/editor builds

See detailed staged plan in [docs/gnu-userland-roadmap.md](docs/gnu-userland-roadmap.md).
