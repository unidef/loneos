#pragma once
#include "types.h"
#include "syscall_numbers.h"
#include "user/syscall.h"

#define ENOSYS 38
#define ENOENT 2
#define EINVAL 22
#define EMFILE 24
#define ENOMEM 12
#define ECHILD 10
#define ESRCH 3
#define EPIPE 32
#define ENOTTY 25

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0x40

#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

#define S_IFREG  0100000
#define S_IFCHR  0020000
#define S_IFDIR  0040000

#define POSIX_TCGETS 0x5401
#define POSIX_TCSETS 0x5402

#define POSIX_POLLIN  0x001
#define POSIX_POLLOUT 0x004

#define POSIX_FDSET_WORDS 8

#define POSIX_CLOCK_REALTIME 0
#define POSIX_CLOCK_MONOTONIC 1

#define POSIX_F_GETFL 3
#define POSIX_F_SETFL 4

struct posix_stat {
    uint32_t st_size;
    uint32_t st_mode;
};

struct posix_termios {
    uint32_t c_iflag;
    uint32_t c_oflag;
    uint32_t c_cflag;
    uint32_t c_lflag;
    uint8_t c_cc[32];
};

struct posix_pollfd {
    int fd;
    short events;
    short revents;
};

struct posix_fd_set {
    uint32_t bits[POSIX_FDSET_WORDS];
};

struct posix_timeval {
    int32_t tv_sec;
    int32_t tv_usec;
};

struct posix_timespec {
    int32_t tv_sec;
    int32_t tv_nsec;
};

static inline void posix_fd_zero(struct posix_fd_set *set) {
    if (!set) {
        return;
    }
    for (int i = 0; i < POSIX_FDSET_WORDS; i++) {
        set->bits[i] = 0;
    }
}

static inline void posix_fd_set(int fd, struct posix_fd_set *set) {
    if (!set || fd < 0) {
        return;
    }
    int word = fd / 32;
    int bit = fd % 32;
    if (word >= 0 && word < POSIX_FDSET_WORDS) {
        set->bits[word] |= (1u << bit);
    }
}

static inline int posix_fd_isset(int fd, const struct posix_fd_set *set) {
    if (!set || fd < 0) {
        return 0;
    }
    int word = fd / 32;
    int bit = fd % 32;
    if (word < 0 || word >= POSIX_FDSET_WORDS) {
        return 0;
    }
    return (set->bits[word] & (1u << bit)) ? 1 : 0;
}

static inline int sys_open(const char *path, int flags, int mode) {
    return syscall3(SYS_OPEN, (long)path, flags, mode);
}

static inline int sys_close(int fd) {
    return syscall1(SYS_CLOSE, fd);
}

static inline int sys_read(int fd, void *buf, int count) {
    return syscall3(SYS_READ, fd, (long)buf, count);
}

static inline int sys_write_fd(int fd, const void *buf, int count) {
    return syscall3(SYS_WRITE_FD, fd, (long)buf, count);
}

static inline int sys_lseek(int fd, int offset, int whence) {
    return syscall3(SYS_LSEEK, fd, offset, whence);
}

static inline int sys_fstat(int fd, void *statbuf) {
    return syscall2(SYS_FSTAT, fd, (long)statbuf);
}

static inline int sys_stat(const char *path, void *statbuf) {
    return syscall2(SYS_STAT, (long)path, (long)statbuf);
}

static inline int sys_fork(void) {
    return syscall1(SYS_FORK, 0);
}

static inline int sys_execve(const char *path, char *const argv[], char *const envp[]) {
    return syscall3(SYS_EXECVE, (long)path, (long)argv, (long)envp);
}

static inline int sys_waitpid(int pid, int *status, int options) {
    return syscall3(SYS_WAITPID, pid, (long)status, options);
}

static inline int sys_getpid(void) {
    return syscall1(SYS_GETPID, 0);
}

static inline int sys_getppid(void) {
    return syscall1(SYS_GETPPID, 0);
}

static inline int sys_yield(void) {
    return syscall1(SYS_YIELD, 0);
}

static inline int sys_kill(int pid, int sig) {
    return syscall2(SYS_KILL, pid, sig);
}

static inline int sys_ps(char *out, int max) {
    return syscall2(SYS_PS, (long)out, max);
}

static inline int sys_chdir(const char *path) {
    return syscall1(SYS_CHDIR, (long)path);
}

static inline int sys_getcwd(char *buf, int size) {
    return syscall2(SYS_GETCWD, (long)buf, size);
}

static inline int sys_unlink(const char *path) {
    return syscall1(SYS_UNLINK, (long)path);
}

static inline int sys_dup(int fd) {
    return syscall1(SYS_DUP, fd);
}

static inline int sys_dup2(int oldfd, int newfd) {
    return syscall2(SYS_DUP2, oldfd, newfd);
}

static inline int sys_pipe(int pipefd[2]) {
    return syscall1(SYS_PIPE, (long)pipefd);
}

static inline int sys_isatty(int fd) {
    return syscall1(SYS_ISATTY, fd);
}

static inline int sys_ioctl(int fd, int request, void *arg) {
    return syscall3(SYS_IOCTL, fd, request, (long)arg);
}

static inline int sys_poll(struct posix_pollfd *fds, int nfds, int timeout_ticks) {
    return syscall3(SYS_POLL, (long)fds, nfds, timeout_ticks);
}

static inline int sys_select(int nfds, struct posix_fd_set *readfds, int timeout_ticks) {
    return syscall3(SYS_SELECT, nfds, (long)readfds, timeout_ticks);
}

static inline int sys_gettimeofday(struct posix_timeval *tv) {
    return syscall1(SYS_GETTIMEOFDAY, (long)tv);
}

static inline int sys_clock_gettime(int clk_id, struct posix_timespec *ts) {
    return syscall2(SYS_CLOCK_GETTIME, clk_id, (long)ts);
}

static inline int sys_nanosleep(const struct posix_timespec *req, struct posix_timespec *rem) {
    return syscall2(SYS_NANOSLEEP, (long)req, (long)rem);
}

static inline int sys_fcntl(int fd, int cmd, int arg) {
    return syscall3(SYS_FCNTL, fd, cmd, arg);
}

static inline int sys_mem_inspect(uintptr_t addr, int len, char *out, int max) {
    (void)max;
    return syscall3(SYS_MEM_INSPECT, (long)addr, len, (long)out);
}

static inline int sys_addr_analyze(uintptr_t addr, char *out, int max) {
    return syscall3(SYS_ADDR_ANALYZE, (long)addr, (long)out, max);
}

static inline int sys_debug_log(char *out, int max) {
    return syscall2(SYS_DEBUG_LOG, (long)out, max);
}

static inline int sys_debug_level(int level) {
    return syscall1(SYS_DEBUG_LEVEL, level);
}

static inline void *sys_sbrk(int increment) {
    return (void *)syscall1(SYS_SBRK, increment);
}
