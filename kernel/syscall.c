#include "interrupts.h"
#include "syscall_numbers.h"
#include "uart.h"
#include "timer.h"
#include "fs.h"
#include "posix.h"
#include "driver.h"
#include "scheduler.h"
#include "swap.h"

static inline void cpu_relax(void) {
#if defined(ARCH_ARM64)
    __asm__ volatile("yield" ::: "memory");
#else
    __asm__ volatile("nop" ::: "memory");
#endif
}

static void sleep_ticks(uint32_t ticks) {
    uint32_t start = timer_get_ticks();
    while ((timer_get_ticks() - start) < ticks) {
        scheduler_poll();
        cpu_relax();
    }
}

int c_syscall_handler(int a0, int a1, int a2, int sysno) {
    (void)a2;
    scheduler_poll();
    switch (sysno) {
        case SYS_WRITE: {
            const char *s = (const char *)a0;
            int len = a1;
            for (int i = 0; i < len; i++) {
                uart_putc(s[i]);
            }
            return len;
        }
        case SYS_GETC:
            return (int)uart_getc();
        case SYS_SLEEP:
            sleep_ticks((uint32_t)a0);
            return 0;
        case SYS_TICKS:
            return (int)timer_get_ticks();
        case SYS_FS_RESET:
            return fs_reset();
        case SYS_FS_CREATE:
            return fs_create((const char *)a0);
        case SYS_FS_WRITE:
            return fs_write((const char *)a0, (const char *)a1, a2);
        case SYS_FS_READ:
            return fs_read((const char *)a0, (char *)a1, a2);
        case SYS_FS_LIST:
            return fs_list((char *)a0, a1);
        case SYS_OPEN:
            return posix_open((const char *)a0, a1, a2);
        case SYS_CLOSE:
            return posix_close(a0);
        case SYS_READ:
            return posix_read(a0, (void *)a1, a2);
        case SYS_WRITE_FD:
            return posix_write(a0, (const void *)a1, a2);
        case SYS_LSEEK:
            return posix_lseek(a0, a1, a2);
        case SYS_FSTAT:
            return posix_fstat(a0, (void *)a1);
        case SYS_STAT:
            return posix_stat((const char *)a0, (void *)a1);
        case SYS_FORK:
            return posix_fork();
        case SYS_EXECVE:
            return posix_execve((const char *)a0, (char *const *)a1, (char *const *)a2);
        case SYS_WAITPID:
            return posix_waitpid(a0, (int *)a1, a2);
        case SYS_GETPID:
            return posix_getpid();
        case SYS_GETPPID:
            return posix_getppid();
        case SYS_YIELD:
            return posix_yield();
        case SYS_KILL:
            return posix_kill(a0, a1);
        case SYS_PS:
            return posix_ps((char *)a0, a1);
        case SYS_CHDIR:
            return posix_chdir((const char *)a0);
        case SYS_GETCWD:
            return posix_getcwd((char *)a0, a1);
        case SYS_UNLINK:
            return posix_unlink((const char *)a0);
        case SYS_DUP:
            return posix_dup(a0);
        case SYS_DUP2:
            return posix_dup2(a0, a1);
        case SYS_PIPE:
            return posix_pipe((int *)a0);
        case SYS_ISATTY:
            return posix_isatty(a0);
        case SYS_IOCTL:
            return posix_ioctl(a0, a1, (void *)a2);
        case SYS_POLL:
            return posix_poll((struct posix_pollfd *)a0, a1, a2);
        case SYS_SELECT:
            return posix_select(a0, (struct posix_fd_set *)a1, a2);
        case SYS_GETTIMEOFDAY:
            return posix_gettimeofday((struct posix_timeval *)a0);
        case SYS_CLOCK_GETTIME:
            return posix_clock_gettime(a0, (struct posix_timespec *)a1);
        case SYS_NANOSLEEP:
            return posix_nanosleep((const struct posix_timespec *)a0, (struct posix_timespec *)a1);
        case SYS_FCNTL:
            return posix_fcntl(a0, a1, a2);
        case SYS_MEM_INSPECT:
            return posix_mem_inspect((uintptr_t)a0, a1, (char *)a2, 512);
        case SYS_ADDR_ANALYZE:
            return posix_addr_analyze((uintptr_t)a0, (char *)a1, a2);
        case SYS_DEBUG_LOG:
            return posix_debug_log((char *)a0, a1);
        case SYS_DEBUG_LEVEL:
            return posix_debug_level(a0);
        case SYS_SBRK:
            return (int)posix_sbrk(a0);
        case SYS_DRIVER_LIST:
            return driver_list((char *)a0, a1);
        case SYS_SCHED_INFO:
            return scheduler_status((char *)a0, a1);
        case SYS_SWAP_INFO:
            return swap_status((char *)a0, a1);
        case SYS_EXIT:
            posix_exit(a0);
            return 0;
        default:
            uart_puts("\n[exit] userland halted\n");
            while (1) {
            }
    }
}
