# GNU Userland Roadmap (In-OS)

This OS is currently bare-metal with a minimal shell and an in-memory FS. Full GNU userland (glibc + GCC + coreutils) requires several subsystems that are not yet implemented.

## Phase 1: POSIX syscall scaffold (current)
- Add syscall numbers and kernel stubs returning ENOSYS.
- Provide userland syscall wrappers.

## Phase 2: Core kernel primitives
- Virtual memory + MMU setup
- Process model (fork/exec/wait) (in progress, scheduler primitives present)
- ELF loader + segment mapping (partially complete)
- VFS with file descriptors and permissions
- Basic scheduler + timers (queue scheduler + swap queue-stack present)

## Phase 3: libc bring-up
- Minimal libc (malloc, stdio, file IO, signals)
- Syscall glue

## Phase 4: POSIX tools
- sh, ls, cat, echo, grep, ps
- pipes, redirection, environment

## Phase 4.5: Interactive TTY stack
- PTY/TTY line discipline
- termios/ioctl implementation
- signal delivery and job control
- ncurses-capable terminal behavior

## Phase 5: GNU toolchain in-OS
- Binutils (as/ld)
- GCC (C-only subset)
- glibc full build

## Phase 6: Editor-class applications
- `vi`/`vim` build path: termios + ncurses + mmap + robust file IO
- `emacs` build path: process control, dynamic allocation stability, signals, tty support
- Validation target: `make editor-readiness`

Each phase builds on the previous. Completing this is a large, multi-month effort.