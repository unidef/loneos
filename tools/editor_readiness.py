from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def exists(rel: str) -> bool:
    return (ROOT / rel).exists()


def main() -> int:
    checks = [
        ("SMP support (arm64)", exists("kernel/smp.c") and exists("include/smp.h")),
        ("Scheduler subsystem", exists("kernel/scheduler.c") and exists("include/scheduler.h")),
        ("Swap queue-stack (10MiB)", exists("kernel/swap.c") and exists("include/swap.h")),
        ("Multiprocessing primitives", exists("kernel/posix.c") and exists("include/posix.h")),
        ("POSIX tty/stat/ioctl tranche", exists("include/user/posix.h") and exists("kernel/posix.c")),
        ("Debug + memory inspection", exists("kernel/posix.c") and exists("include/user/posix.h")),
        ("Driver framework", exists("kernel/driver.c") and exists("include/driver.h")),
        ("Persistent block storage", exists("kernel/virtio_blk.c") and exists("include/virtio_blk.h")),
        ("User system libraries", exists("user/lib/stdlib.c") and exists("user/lib/driver_sdk.c")),
        ("ELF segment loader", exists("kernel/elf.c") and exists("include/elf.h")),
        ("GNU userland roadmap", exists("docs/gnu-userland-roadmap.md")),
    ]

    print("LoneOS editor build readiness")
    print("============================")
    for name, ok in checks:
        print(f"[{ 'OK' if ok else 'MISSING' }] {name}")

    print("\nStatus for in-OS compilation:")
    print("- vi/emacs direct in-kernel builds are NOT yet ready.")
    print("- Required next steps: MMU + process model + exec handoff/scheduler + VFS + writable libc/stdio + signals + pty/tty.")
    print("- Use this target to track progress: make editor-readiness")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
