#include "posix.h"
#include "fs.h"
#include "uart.h"
#include "elf.h"
#include "scheduler.h"
#include "timer.h"

#define POSIX_FD_MAX 16
#define POSIX_FD_BASE 3
#define POSIX_PROC_MAX 32

enum {
    PROC_UNUSED = 0,
    PROC_RUNNING = 1,
    PROC_ZOMBIE = 2,
};

typedef struct {
    int used;
    char name[24];
    int offset;
    int flags;
} PosixFd;

typedef struct {
    int used;
    int pid;
    int ppid;
    int state;
    int exit_code;
    char name[20];
} PosixProc;

static PosixFd g_fds[POSIX_FD_MAX];
static PosixProc g_procs[POSIX_PROC_MAX];
static int g_next_pid = 2;
static int g_cur_pid = 1;
static char *g_brk = 0;
static char *g_heap_min = 0;
static char *g_heap_max = 0;
static char g_cwd[64] = "/";
static struct posix_termios g_tty_termios;
extern char __kernel_end;
extern char __svc_stack_top;
extern char __irq_stack_top;
extern char __user_stack_top;

#define POSIX_DEBUG_LOG_MAX 4096
static char g_debug_log[POSIX_DEBUG_LOG_MAX];
static int g_debug_log_len = 0;
static int g_debug_level = 1;

#if defined(ARCH_ARM64)
#define VM_HEAP_MAX_BYTES (512u * 1024u * 1024u)
#else
#define VM_HEAP_MAX_BYTES (128u * 1024u * 1024u)
#endif

static int name_copy(char *dst, const char *src, int max) {
    int i = 0;
    while (i < (max - 1) && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
    return i;
}

static int k_strlen(const char *s) {
    int n = 0;
    while (s && s[n]) {
        n++;
    }
    return n;
}

static int append_text(char *out, int pos, int max, const char *text) {
    for (int i = 0; text[i] && pos < (max - 1); i++) {
        out[pos++] = text[i];
    }
    out[pos] = 0;
    return pos;
}

static int append_u32(char *out, int pos, int max, uint32_t value) {
    char tmp[16];
    int n = 0;
    if (value == 0) {
        if (pos < (max - 1)) {
            out[pos++] = '0';
            out[pos] = 0;
        }
        return pos;
    }
    while (value > 0 && n < (int)sizeof(tmp)) {
        tmp[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    }
    while (n > 0 && pos < (max - 1)) {
        out[pos++] = tmp[--n];
    }
    out[pos] = 0;
    return pos;
}

static char hex_digit(uint8_t n) {
    return (char)((n < 10) ? ('0' + n) : ('a' + (n - 10)));
}

static int append_hex8(char *out, int pos, int max, uint8_t v) {
    if (pos < (max - 1)) {
        out[pos++] = hex_digit((uint8_t)((v >> 4) & 0x0f));
    }
    if (pos < (max - 1)) {
        out[pos++] = hex_digit((uint8_t)(v & 0x0f));
    }
    out[pos] = 0;
    return pos;
}

static int append_hex_ptr(char *out, int pos, int max, uintptr_t v) {
    pos = append_text(out, pos, max, "0x");
    for (int shift = (int)(sizeof(uintptr_t) * 8 - 4); shift >= 0; shift -= 4) {
        if (pos < (max - 1)) {
            out[pos++] = hex_digit((uint8_t)((v >> shift) & 0x0f));
        }
    }
    out[pos] = 0;
    return pos;
}

static void debug_append_line(const char *text) {
    if (!text) {
        return;
    }
    int p = g_debug_log_len;
    for (int i = 0; text[i] && p < (POSIX_DEBUG_LOG_MAX - 2); i++) {
        g_debug_log[p++] = text[i];
    }
    if (p < (POSIX_DEBUG_LOG_MAX - 1)) {
        g_debug_log[p++] = '\n';
    }
    g_debug_log[p] = 0;
    g_debug_log_len = p;
}

static void posix_proc_init_once(void) {
    static int inited = 0;
    if (inited) {
        return;
    }
    inited = 1;
    for (int i = 0; i < POSIX_PROC_MAX; i++) {
        g_procs[i].used = 0;
    }
    g_procs[0].used = 1;
    g_procs[0].pid = 1;
    g_procs[0].ppid = 0;
    g_procs[0].state = PROC_RUNNING;
    g_procs[0].exit_code = 0;
    name_copy(g_procs[0].name, "init", (int)sizeof(g_procs[0].name));
    g_tty_termios.c_iflag = 0;
    g_tty_termios.c_oflag = 0;
    g_tty_termios.c_cflag = 0;
    g_tty_termios.c_lflag = 0;
    for (int i = 0; i < (int)sizeof(g_tty_termios.c_cc); i++) {
        g_tty_termios.c_cc[i] = 0;
    }
    g_debug_log_len = 0;
    g_debug_level = 1;
    debug_append_line("debug: initialized");
}

static PosixProc *proc_by_pid(int pid) {
    for (int i = 0; i < POSIX_PROC_MAX; i++) {
        if (g_procs[i].used && g_procs[i].pid == pid) {
            return &g_procs[i];
        }
    }
    return 0;
}

static PosixProc *alloc_proc(void) {
    for (int i = 0; i < POSIX_PROC_MAX; i++) {
        if (!g_procs[i].used) {
            g_procs[i].used = 1;
            g_procs[i].state = PROC_RUNNING;
            g_procs[i].exit_code = 0;
            return &g_procs[i];
        }
    }
    return 0;
}

static int alloc_fd(void) {
    for (int i = 0; i < POSIX_FD_MAX; i++) {
        if (!g_fds[i].used) {
            g_fds[i].used = 1;
            g_fds[i].offset = 0;
            g_fds[i].flags = 0;
            g_fds[i].name[0] = 0;
            return POSIX_FD_BASE + i;
        }
    }
    return -EMFILE;
}

static PosixFd *get_fd(int fd) {
    if (fd < POSIX_FD_BASE) {
        return 0;
    }
    int idx = fd - POSIX_FD_BASE;
    if (idx < 0 || idx >= POSIX_FD_MAX || !g_fds[idx].used) {
        return 0;
    }
    return &g_fds[idx];
}

static int wait_timeout_ticks(int timeout_ticks) {
    if (timeout_ticks <= 0) {
        return 0;
    }
    uint32_t start = timer_get_ticks();
    while ((int)(timer_get_ticks() - start) < timeout_ticks) {
        scheduler_poll();
    }
    return 0;
}

static int fd_is_valid_read(int fd) {
    if (fd == STDIN_FILENO) {
        return 1;
    }
    return get_fd(fd) ? 1 : 0;
}

static int fd_is_valid_write(int fd) {
    if (fd == STDOUT_FILENO || fd == STDERR_FILENO) {
        return 1;
    }
    return get_fd(fd) ? 1 : 0;
}

static void fdset_zero(struct posix_fd_set *set) {
    if (!set) {
        return;
    }
    for (int i = 0; i < POSIX_FDSET_WORDS; i++) {
        set->bits[i] = 0;
    }
}

static int fdset_isset(int fd, const struct posix_fd_set *set) {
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

static void fdset_set(int fd, struct posix_fd_set *set) {
    if (!set || fd < 0) {
        return;
    }
    int word = fd / 32;
    int bit = fd % 32;
    if (word < 0 || word >= POSIX_FDSET_WORDS) {
        return;
    }
    set->bits[word] |= (1u << bit);
}

int posix_open(const char *path, int flags, int mode) {
    posix_proc_init_once();
    (void)mode;
    if (!path || path[0] == 0) {
        return -EINVAL;
    }
    int size = fs_size(path);
    if (size < 0) {
        if (flags & O_CREAT) {
            int rc = fs_create(path);
            if (rc < 0) {
                return rc;
            }
        } else {
            return -ENOENT;
        }
    }
    int fd = alloc_fd();
    if (fd < 0) {
        return fd;
    }
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EMFILE;
    }
    name_copy(f->name, path, (int)sizeof(f->name));
    f->offset = 0;
    f->flags = flags;
    return fd;
}

int posix_close(int fd) {
    posix_proc_init_once();
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EINVAL;
    }
    f->used = 0;
    return 0;
}

int posix_read(int fd, void *buf, int count) {
    posix_proc_init_once();
    if (count <= 0 || !buf) {
        return -EINVAL;
    }
    if (fd == 0) {
        char *b = (char *)buf;
        b[0] = uart_getc();
        return 1;
    }
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EINVAL;
    }
    int n = fs_read_at(f->name, (char *)buf, count, f->offset);
    if (n > 0) {
        f->offset += n;
    }
    return n;
}

int posix_write(int fd, const void *buf, int count) {
    posix_proc_init_once();
    if (!buf || count < 0) {
        return -EINVAL;
    }
    if (fd == STDOUT_FILENO || fd == STDERR_FILENO) {
        const char *s = (const char *)buf;
        for (int i = 0; i < count; i++) {
            uart_putc(s[i]);
        }
        return count;
    }
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EINVAL;
    }
    return fs_write(f->name, (const char *)buf, count);
}

int posix_lseek(int fd, int offset, int whence) {
    posix_proc_init_once();
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EINVAL;
    }
    int size = fs_size(f->name);
    if (size < 0) {
        return -ENOENT;
    }
    int new_off = 0;
    if (whence == SEEK_SET) {
        new_off = offset;
    } else if (whence == SEEK_CUR) {
        new_off = f->offset + offset;
    } else if (whence == SEEK_END) {
        new_off = size + offset;
    } else {
        return -EINVAL;
    }
    if (new_off < 0) {
        return -EINVAL;
    }
    f->offset = new_off;
    return new_off;
}

int posix_fstat(int fd, void *statbuf) {
    posix_proc_init_once();
    if (!statbuf) {
        return -EINVAL;
    }
    struct posix_stat *st = (struct posix_stat *)statbuf;
    if (fd == 0) {
        st->st_size = 0;
        st->st_mode = S_IFCHR;
        return 0;
    }
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EINVAL;
    }
    int size = fs_size(f->name);
    if (size < 0) {
        return -ENOENT;
    }
    st->st_size = (uint32_t)size;
    st->st_mode = S_IFREG;
    return 0;
}

int posix_stat(const char *path, void *statbuf) {
    posix_proc_init_once();
    if (!path || !statbuf || path[0] == 0) {
        return -EINVAL;
    }
    struct posix_stat *st = (struct posix_stat *)statbuf;
    if (path[0] == '/' && path[1] == 0) {
        st->st_size = 0;
        st->st_mode = S_IFDIR;
        return 0;
    }
    int size = fs_size(path);
    if (size < 0) {
        return -ENOENT;
    }
    st->st_size = (uint32_t)size;
    st->st_mode = S_IFREG;
    return 0;
}

int posix_fork(void) {
    posix_proc_init_once();
    PosixProc *parent = proc_by_pid(g_cur_pid);
    if (!parent) {
        return -EINVAL;
    }
    PosixProc *child = alloc_proc();
    if (!child) {
        return -ENOMEM;
    }
    child->pid = g_next_pid++;
    child->ppid = parent->pid;
    child->state = PROC_RUNNING;
    child->exit_code = 0;
    name_copy(child->name, parent->name, (int)sizeof(child->name));
    if (g_debug_level >= 1) {
        debug_append_line("proc: fork");
    }
    return child->pid;
}

int posix_execve(const char *path, char *const argv[], char *const envp[]) {
    (void)argv;
    (void)envp;
    if (!path || path[0] == 0) {
        return -EINVAL;
    }

    ElfImageInfo image;
    int rc = elf_load_from_fs(path, &image);
    if (rc == -2) {
        return -ENOENT;
    }
    if (rc < 0) {
        return -EINVAL;
    }

    if (g_debug_level >= 1) {
        debug_append_line("proc: execve load ok");
    }

    return -ENOSYS;
}

int posix_waitpid(int pid, int *status, int options) {
    posix_proc_init_once();
    (void)options;
    int matched = 0;
    for (int i = 0; i < POSIX_PROC_MAX; i++) {
        PosixProc *p = &g_procs[i];
        if (!p->used) {
            continue;
        }
        if (p->ppid != g_cur_pid) {
            continue;
        }
        if (pid > 0 && p->pid != pid) {
            continue;
        }
        matched = 1;
        if (p->state == PROC_ZOMBIE) {
            if (status) {
                *status = p->exit_code;
            }
            int outpid = p->pid;
            p->used = 0;
            return outpid;
        }
    }
    return matched ? 0 : -ECHILD;
}

int posix_getpid(void) {
    posix_proc_init_once();
    return g_cur_pid;
}

int posix_getppid(void) {
    posix_proc_init_once();
    PosixProc *p = proc_by_pid(g_cur_pid);
    return p ? p->ppid : 0;
}

int posix_yield(void) {
    scheduler_poll();
    return 0;
}

int posix_kill(int pid, int sig) {
    posix_proc_init_once();
    (void)sig;
    PosixProc *p = proc_by_pid(pid);
    if (!p) {
        return -ESRCH;
    }
    if (p->pid == 1) {
        return -EINVAL;
    }
    p->state = PROC_ZOMBIE;
    p->exit_code = 143;
    if (g_debug_level >= 1) {
        debug_append_line("proc: kill -> zombie");
    }
    return 0;
}

int posix_ps(char *out, int max) {
    posix_proc_init_once();
    if (!out || max <= 0) {
        return -EINVAL;
    }
    int pos = 0;
    pos = append_text(out, pos, max, "PID PPID STATE NAME\n");
    for (int i = 0; i < POSIX_PROC_MAX; i++) {
        PosixProc *p = &g_procs[i];
        if (!p->used) {
            continue;
        }
        pos = append_u32(out, pos, max, (uint32_t)p->pid);
        pos = append_text(out, pos, max, " ");
        pos = append_u32(out, pos, max, (uint32_t)p->ppid);
        pos = append_text(out, pos, max, " ");
        pos = append_text(out, pos, max, (p->state == PROC_RUNNING) ? "RUN" : "ZMB");
        pos = append_text(out, pos, max, " ");
        pos = append_text(out, pos, max, p->name);
        if (pos < (max - 1)) {
            out[pos++] = '\n';
            out[pos] = 0;
        }
    }
    return pos;
}

int posix_chdir(const char *path) {
    posix_proc_init_once();
    if (!path || path[0] == 0) {
        return -EINVAL;
    }
    if (path[0] == '/') {
        name_copy(g_cwd, path, (int)sizeof(g_cwd));
    } else {
        name_copy(g_cwd, "/", (int)sizeof(g_cwd));
        int n = k_strlen(g_cwd);
        if (n < (int)sizeof(g_cwd) - 1) {
            name_copy(g_cwd + n, path, (int)sizeof(g_cwd) - n);
        }
    }
    return 0;
}

int posix_getcwd(char *buf, int size) {
    posix_proc_init_once();
    if (!buf || size <= 1) {
        return -EINVAL;
    }
    name_copy(buf, g_cwd, size);
    return k_strlen(buf);
}

int posix_unlink(const char *path) {
    posix_proc_init_once();
    if (!path || path[0] == 0) {
        return -EINVAL;
    }
    if (fs_size(path) < 0) {
        return -ENOENT;
    }
    return fs_write(path, "", 0);
}

int posix_dup(int fd) {
    posix_proc_init_once();
    PosixFd *src = get_fd(fd);
    if (!src) {
        return -EINVAL;
    }
    int newfd = alloc_fd();
    if (newfd < 0) {
        return newfd;
    }
    PosixFd *dst = get_fd(newfd);
    if (!dst) {
        return -EMFILE;
    }
    dst->offset = src->offset;
    dst->flags = src->flags;
    name_copy(dst->name, src->name, (int)sizeof(dst->name));
    return newfd;
}

int posix_dup2(int oldfd, int newfd) {
    posix_proc_init_once();
    PosixFd *src = get_fd(oldfd);
    if (!src || newfd < POSIX_FD_BASE || newfd >= (POSIX_FD_BASE + POSIX_FD_MAX)) {
        return -EINVAL;
    }
    int idx = newfd - POSIX_FD_BASE;
    g_fds[idx].used = 1;
    g_fds[idx].offset = src->offset;
    g_fds[idx].flags = src->flags;
    name_copy(g_fds[idx].name, src->name, (int)sizeof(g_fds[idx].name));
    return newfd;
}

int posix_pipe(int pipefd[2]) {
    posix_proc_init_once();
    if (!pipefd) {
        return -EINVAL;
    }
    int a = alloc_fd();
    int b = alloc_fd();
    if (a < 0 || b < 0) {
        return -EMFILE;
    }
    PosixFd *fa = get_fd(a);
    PosixFd *fb = get_fd(b);
    if (!fa || !fb) {
        return -EMFILE;
    }
    name_copy(fa->name, "pipe0", (int)sizeof(fa->name));
    name_copy(fb->name, "pipe0", (int)sizeof(fb->name));
    pipefd[0] = a;
    pipefd[1] = b;
    return 0;
}

int posix_isatty(int fd) {
    posix_proc_init_once();
    return (fd == STDIN_FILENO || fd == STDOUT_FILENO || fd == STDERR_FILENO) ? 1 : 0;
}

int posix_ioctl(int fd, int request, void *arg) {
    posix_proc_init_once();
    if (!arg) {
        return -EINVAL;
    }
    if (!posix_isatty(fd)) {
        return -ENOTTY;
    }
    struct posix_termios *t = (struct posix_termios *)arg;
    if (request == POSIX_TCGETS) {
        *t = g_tty_termios;
        return 0;
    }
    if (request == POSIX_TCSETS) {
        g_tty_termios = *t;
        return 0;
    }
    return -ENOSYS;
}

int posix_poll(struct posix_pollfd *fds, int nfds, int timeout_ticks) {
    posix_proc_init_once();
    if (!fds || nfds < 0) {
        return -EINVAL;
    }
    if (nfds == 0) {
        wait_timeout_ticks(timeout_ticks);
        return 0;
    }

    int ready = 0;
    for (int i = 0; i < nfds; i++) {
        fds[i].revents = 0;
        if ((fds[i].events & POSIX_POLLIN) && fd_is_valid_read(fds[i].fd)) {
            fds[i].revents |= POSIX_POLLIN;
        }
        if ((fds[i].events & POSIX_POLLOUT) && fd_is_valid_write(fds[i].fd)) {
            fds[i].revents |= POSIX_POLLOUT;
        }
        if (fds[i].revents) {
            ready++;
        }
    }
    if (ready == 0 && timeout_ticks > 0) {
        wait_timeout_ticks(timeout_ticks);
    }
    return ready;
}

int posix_select(int nfds, struct posix_fd_set *readfds, int timeout_ticks) {
    posix_proc_init_once();
    if (nfds < 0 || !readfds) {
        return -EINVAL;
    }
    struct posix_fd_set in = *readfds;
    fdset_zero(readfds);

    int ready = 0;
    for (int fd = 0; fd < nfds; fd++) {
        if (!fdset_isset(fd, &in)) {
            continue;
        }
        if (fd_is_valid_read(fd)) {
            fdset_set(fd, readfds);
            ready++;
        }
    }
    if (ready == 0 && timeout_ticks > 0) {
        wait_timeout_ticks(timeout_ticks);
    }
    return ready;
}

int posix_gettimeofday(struct posix_timeval *tv) {
    posix_proc_init_once();
    if (!tv) {
        return -EINVAL;
    }
    uint32_t ticks = timer_get_ticks();
    tv->tv_sec = (int32_t)(ticks / 1000u);
    tv->tv_usec = (int32_t)((ticks % 1000u) * 1000u);
    return 0;
}

int posix_clock_gettime(int clk_id, struct posix_timespec *ts) {
    posix_proc_init_once();
    if (!ts) {
        return -EINVAL;
    }
    if (clk_id != POSIX_CLOCK_REALTIME && clk_id != POSIX_CLOCK_MONOTONIC) {
        return -EINVAL;
    }
    uint32_t ticks = timer_get_ticks();
    ts->tv_sec = (int32_t)(ticks / 1000u);
    ts->tv_nsec = (int32_t)((ticks % 1000u) * 1000000u);
    return 0;
}

int posix_nanosleep(const struct posix_timespec *req, struct posix_timespec *rem) {
    posix_proc_init_once();
    (void)rem;
    if (!req || req->tv_sec < 0 || req->tv_nsec < 0) {
        return -EINVAL;
    }
    uint32_t ticks = (uint32_t)req->tv_sec * 1000u + (uint32_t)(req->tv_nsec / 1000000u);
    wait_timeout_ticks((int)ticks);
    return 0;
}

int posix_fcntl(int fd, int cmd, int arg) {
    posix_proc_init_once();
    PosixFd *f = get_fd(fd);
    if (!f) {
        return -EINVAL;
    }
    if (cmd == POSIX_F_GETFL) {
        return f->flags;
    }
    if (cmd == POSIX_F_SETFL) {
        f->flags = arg;
        return 0;
    }
    return -ENOSYS;
}

int posix_mem_inspect(uintptr_t addr, int len, char *out, int max) {
    posix_proc_init_once();
    if (!out || max <= 0 || len <= 0) {
        return -EINVAL;
    }
    if (len > 64) {
        len = 64;
    }

#if defined(ARCH_ARM64)
    uintptr_t min_addr = 0x40000000u;
#else
    uintptr_t min_addr = 0x00000000u;
#endif
    uintptr_t max_addr = (uintptr_t)&__user_stack_top;
    if (addr < min_addr || (addr + (uintptr_t)len) > max_addr) {
        return -EINVAL;
    }

    int pos = 0;
    pos = append_hex_ptr(out, pos, max, addr);
    pos = append_text(out, pos, max, ": ");
    for (int i = 0; i < len; i++) {
        uint8_t v = *(volatile uint8_t *)(addr + (uintptr_t)i);
        pos = append_hex8(out, pos, max, v);
        if (i != (len - 1)) {
            pos = append_text(out, pos, max, " ");
        }
    }
    if (pos < (max - 1)) {
        out[pos++] = '\n';
    }
    out[pos] = 0;
    if (g_debug_level >= 2) {
        debug_append_line("debug: mem inspect");
    }
    return pos;
}

int posix_addr_analyze(uintptr_t addr, char *out, int max) {
    posix_proc_init_once();
    if (!out || max <= 0) {
        return -EINVAL;
    }
    uintptr_t kernel_end = (uintptr_t)&__kernel_end;
    uintptr_t svc_top = (uintptr_t)&__svc_stack_top;
    uintptr_t irq_top = (uintptr_t)&__irq_stack_top;
    uintptr_t user_top = (uintptr_t)&__user_stack_top;

    int pos = 0;
    pos = append_text(out, pos, max, "addr ");
    pos = append_hex_ptr(out, pos, max, addr);
    pos = append_text(out, pos, max, " => ");
    if (addr < kernel_end) {
        pos = append_text(out, pos, max, "kernel-image");
    } else if (addr < svc_top) {
        pos = append_text(out, pos, max, "kernel-heap-or-gap");
    } else if (addr < irq_top) {
        pos = append_text(out, pos, max, "svc-stack");
    } else if (addr < user_top) {
        pos = append_text(out, pos, max, "irq-stack");
    } else {
        pos = append_text(out, pos, max, "user-stack-or-out-of-range");
    }
    if (pos < (max - 1)) {
        out[pos++] = '\n';
    }
    out[pos] = 0;
    return pos;
}

int posix_debug_log(char *out, int max) {
    posix_proc_init_once();
    if (!out || max <= 0) {
        return -EINVAL;
    }
    int n = (g_debug_log_len < (max - 1)) ? g_debug_log_len : (max - 1);
    for (int i = 0; i < n; i++) {
        out[i] = g_debug_log[i];
    }
    out[n] = 0;
    return n;
}

int posix_debug_level(int level) {
    posix_proc_init_once();
    if (level < 0 || level > 3) {
        return -EINVAL;
    }
    g_debug_level = level;
    debug_append_line("debug: level changed");
    return 0;
}

void posix_exit(int code) {
    posix_proc_init_once();
    PosixProc *p = proc_by_pid(g_cur_pid);
    if (!p) {
        return;
    }
    p->state = PROC_ZOMBIE;
    p->exit_code = code;
}

void *posix_sbrk(int increment) {
    posix_proc_init_once();
    if (!g_brk) {
        g_brk = &__kernel_end;
        g_brk = (char *)(((uintptr_t)g_brk + 4095u) & ~(uintptr_t)4095u);
        g_heap_min = g_brk;
        g_heap_max = g_heap_min + VM_HEAP_MAX_BYTES;
    }
    char *prev = g_brk;

    if (increment == 0) {
        return prev;
    }

    if (increment > 0) {
        if (g_brk > (g_heap_max - increment)) {
            return (void *)-ENOMEM;
        }
    } else {
        if (g_brk < (g_heap_min - increment)) {
            return (void *)-ENOMEM;
        }
    }

    g_brk += increment;
    return prev;
}
