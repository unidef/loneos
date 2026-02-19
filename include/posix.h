#pragma once
#include "types.h"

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

int posix_open(const char *path, int flags, int mode);
int posix_close(int fd);
int posix_read(int fd, void *buf, int count);
int posix_write(int fd, const void *buf, int count);
int posix_lseek(int fd, int offset, int whence);
int posix_fstat(int fd, void *statbuf);
int posix_stat(const char *path, void *statbuf);
int posix_fork(void);
int posix_execve(const char *path, char *const argv[], char *const envp[]);
int posix_waitpid(int pid, int *status, int options);
int posix_getpid(void);
int posix_getppid(void);
int posix_yield(void);
int posix_kill(int pid, int sig);
int posix_ps(char *out, int max);
int posix_chdir(const char *path);
int posix_getcwd(char *buf, int size);
int posix_unlink(const char *path);
int posix_dup(int fd);
int posix_dup2(int oldfd, int newfd);
int posix_pipe(int pipefd[2]);
int posix_isatty(int fd);
int posix_ioctl(int fd, int request, void *arg);
int posix_poll(struct posix_pollfd *fds, int nfds, int timeout_ticks);
int posix_select(int nfds, struct posix_fd_set *readfds, int timeout_ticks);
int posix_gettimeofday(struct posix_timeval *tv);
int posix_clock_gettime(int clk_id, struct posix_timespec *ts);
int posix_nanosleep(const struct posix_timespec *req, struct posix_timespec *rem);
int posix_fcntl(int fd, int cmd, int arg);
int posix_mem_inspect(uintptr_t addr, int len, char *out, int max);
int posix_addr_analyze(uintptr_t addr, char *out, int max);
int posix_debug_log(char *out, int max);
int posix_debug_level(int level);
void posix_exit(int code);
void *posix_sbrk(int increment);
