#include "user/syscall.h"
#include "user/string.h"
#include "user/kernel_api.h"
#include "user/posix.h"
#include "user/stdlib.h"

static void puts(const char *s) {
    sys_write(s, (int)strlen(s));
}

static void prompt(void) {
    puts("loneos> ");
}

static int read_line(char *buf, int max) {
    int idx = 0;
    while (idx < (max - 1)) {
        int ch = sys_getc();
        if (ch == '\r' || ch == '\n') {
            puts("\n");
            break;
        }
        if (ch == 0x7f || ch == 0x08) {
            if (idx > 0) {
                idx--;
                puts("\b \b");
            }
            continue;
        }
        buf[idx++] = (char)ch;
        {
            char c = (char)ch;
            sys_write(&c, 1);
        }
    }
    buf[idx] = 0;
    return idx;
}

static int parse_int(const char *s) {
    return atoi(s);
}

static int parse_bin(const char *s) {
    int v = 0;
    int any = 0;
    while (*s == '0' || *s == '1') {
        any = 1;
        v = (v << 1) | (*s - '0');
        s++;
    }
    return any ? v : -1;
}

static uintptr_t parse_hex(const char *s) {
    uintptr_t v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    while (1) {
        char c = *s;
        int d = -1;
        if (c >= '0' && c <= '9') {
            d = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            d = 10 + (c - 'a');
        } else if (c >= 'A' && c <= 'F') {
            d = 10 + (c - 'A');
        }
        if (d < 0) {
            break;
        }
        v = (v << 4) | (uintptr_t)d;
        s++;
    }
    return v;
}

static void run_binary_game(void) {
    int target = (int)(rand_u32() & 31u);
    char line[64];
    puts("Binary game: guess a 5-bit value (00000..11111), type quit to stop\n");
    while (1) {
        puts("bgame> ");
        if (read_line(line, (int)sizeof(line)) == 0) {
            continue;
        }
        if (strcmp(line, "quit") == 0) {
            puts("game over\n");
            return;
        }
        int guess = parse_bin(line);
        if (guess < 0 || guess > 31) {
            puts("enter a binary value in range 00000..11111\n");
            continue;
        }
        if (guess == target) {
            puts("correct!\n");
            return;
        }
        puts((guess < target) ? "too low\n" : "too high\n");
    }
}


void user_main(void) {
    char line[128];
    srand_u32((unsigned int)sys_ticks());

    puts("Welcome to LoneOS userland\n");
    puts("Type 'help' for commands.\n\n");

    while (1) {
        prompt();
        if (read_line(line, sizeof(line)) == 0) {
            continue;
        }

        if (strcmp(line, "help") == 0) {
            puts("Commands:\n");
            puts("  help           - show this help\n");
            puts("  echo <text>    - echo text\n");
            puts("  ticks          - show tick count\n");
            puts("  sleep <ticks>  - sleep for ticks\n");
            puts("  mkfs           - reset in-memory fs\n");
            puts("  ls             - list files\n");
            puts("  cat <name>     - show file\n");
            puts("  write <name> <text> - write file\n");
            puts("  drivers        - list loaded drivers\n");
            puts("  sched          - show scheduler status\n");
            puts("  swap           - show swap queue-stack status\n");
            puts("  exec <name>    - validate ELF via execve\n");
            puts("  ps             - list processes\n");
            puts("  pid            - show pid/ppid\n");
            puts("  forkdemo       - create + reap child\n");
            puts("  cwd            - show cwd\n");
            puts("  chdir <path>   - set cwd\n");
            puts("  unlink <name>  - clear file contents\n");
            puts("  bgame          - play binary guess game\n");
            puts("  stat <name>    - show file stat\n");
            puts("  tty            - check terminal fd state\n");
            puts("  tcget          - read tty termios\n");
            puts("  tcset          - write tty termios\n");
            puts("  poll           - run poll compatibility check\n");
            puts("  select         - run select compatibility check\n");
            puts("  time           - show gettimeofday\n");
            puts("  clock          - show clock_gettime\n");
            puts("  sleepns <ns>   - nanosleep\n");
            puts("  fcntl <fd>     - show fd flags\n");
            puts("  mem <hex> <n>  - inspect memory bytes\n");
            puts("  addr <hex>     - analyze address region\n");
            puts("  klog           - kernel debug log\n");
            puts("  dbg <0..3>     - set debug level\n");
            continue;
        }

        if (strncmp(line, "echo ", 5) == 0) {
            puts(line + 5);
            puts("\n");
            continue;
        }

        if (strcmp(line, "ticks") == 0) {
            char num[16];
            int t = sys_ticks();
            int i = 0;
            if (t == 0) {
                num[i++] = '0';
            } else {
                int v = t;
                char tmp[16];
                int j = 0;
                while (v > 0 && j < (int)sizeof(tmp)) {
                    tmp[j++] = (char)('0' + (v % 10));
                    v /= 10;
                }
                while (j > 0) {
                    num[i++] = tmp[--j];
                }
            }
            num[i] = 0;
            puts("Ticks: ");
            puts(num);
            puts("\n");
            continue;
        }

        if (strncmp(line, "sleep ", 6) == 0) {
            int t = parse_int(line + 6);
            kapi_sleep_ticks(t);
            puts("ok\n");
            continue;
        }

        if (strcmp(line, "drivers") == 0) {
            char buf[256];
            int n = kapi_driver_list(buf, (int)sizeof(buf) - 1);
            if (n <= 0) {
                puts("(no drivers)\n");
            } else {
                buf[n] = 0;
                puts(buf);
            }
            continue;
        }

        if (strcmp(line, "sched") == 0) {
            char buf[256];
            int n = sys_sched_info(buf, (int)sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = 0;
                puts(buf);
            }
            continue;
        }

        if (strcmp(line, "ps") == 0) {
            char buf[512];
            int n = sys_ps(buf, (int)sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = 0;
                puts(buf);
            }
            continue;
        }

        if (strcmp(line, "pid") == 0) {
            char nbuf[16];
            puts("pid=");
            puts(itoa(sys_getpid(), nbuf, (int)sizeof(nbuf)));
            puts(" ppid=");
            puts(itoa(sys_getppid(), nbuf, (int)sizeof(nbuf)));
            puts("\n");
            continue;
        }

        if (strcmp(line, "forkdemo") == 0) {
            int child = sys_fork();
            if (child < 0) {
                puts("fork failed\n");
                continue;
            }
            puts("fork child pid=");
            {
                char nbuf[16];
                puts(itoa(child, nbuf, (int)sizeof(nbuf)));
            }
            puts("\n");
            sys_kill(child, 9);
            {
                int status = 0;
                int w = sys_waitpid(child, &status, 0);
                if (w > 0) {
                    puts("waitpid reaped pid=");
                    {
                        char nbuf[16];
                        puts(itoa(w, nbuf, (int)sizeof(nbuf)));
                    }
                    puts(" status=");
                    {
                        char nbuf[16];
                        puts(itoa(status, nbuf, (int)sizeof(nbuf)));
                    }
                    puts("\n");
                }
            }
            continue;
        }

        if (strcmp(line, "cwd") == 0) {
            char buf[64];
            int n = sys_getcwd(buf, (int)sizeof(buf));
            if (n > 0) {
                puts(buf);
                puts("\n");
            }
            continue;
        }

        if (strncmp(line, "chdir ", 6) == 0) {
            int rc = sys_chdir(line + 6);
            puts((rc == 0) ? "ok\n" : "fail\n");
            continue;
        }

        if (strncmp(line, "unlink ", 7) == 0) {
            int rc = sys_unlink(line + 7);
            puts((rc == 0) ? "ok\n" : "fail\n");
            continue;
        }

        if (strcmp(line, "bgame") == 0) {
            run_binary_game();
            continue;
        }

        if (strncmp(line, "stat ", 5) == 0) {
            struct posix_stat st;
            int rc = sys_stat(line + 5, &st);
            if (rc < 0) {
                puts("stat fail\n");
            } else {
                char nbuf[16];
                puts("size=");
                puts(itoa((int)st.st_size, nbuf, (int)sizeof(nbuf)));
                puts(" mode=");
                puts(itoa((int)st.st_mode, nbuf, (int)sizeof(nbuf)));
                puts("\n");
            }
            continue;
        }

        if (strcmp(line, "tty") == 0) {
            int tty = sys_isatty(STDIN_FILENO);
            puts(tty ? "tty: yes\n" : "tty: no\n");
            continue;
        }

        if (strcmp(line, "tcget") == 0) {
            struct posix_termios t;
            int rc = sys_ioctl(STDIN_FILENO, POSIX_TCGETS, &t);
            puts((rc == 0) ? "tcget: ok\n" : "tcget: fail\n");
            continue;
        }

        if (strcmp(line, "tcset") == 0) {
            struct posix_termios t;
            int rc = sys_ioctl(STDIN_FILENO, POSIX_TCGETS, &t);
            if (rc == 0) {
                t.c_lflag ^= 1u;
                rc = sys_ioctl(STDIN_FILENO, POSIX_TCSETS, &t);
            }
            puts((rc == 0) ? "tcset: ok\n" : "tcset: fail\n");
            continue;
        }

        if (strcmp(line, "poll") == 0) {
            struct posix_pollfd p;
            p.fd = STDIN_FILENO;
            p.events = POSIX_POLLIN;
            p.revents = 0;
            {
                int rc = sys_poll(&p, 1, 1);
                puts((rc >= 0) ? "poll: ok\n" : "poll: fail\n");
            }
            continue;
        }

        if (strcmp(line, "select") == 0) {
            struct posix_fd_set set;
            posix_fd_zero(&set);
            posix_fd_set(STDIN_FILENO, &set);
            {
                int rc = sys_select(STDIN_FILENO + 1, &set, 1);
                puts((rc >= 0) ? "select: ok\n" : "select: fail\n");
            }
            continue;
        }

        if (strcmp(line, "time") == 0) {
            struct posix_timeval tv;
            if (sys_gettimeofday(&tv) == 0) {
                char nbuf[16];
                puts("time: ");
                puts(itoa(tv.tv_sec, nbuf, (int)sizeof(nbuf)));
                puts("s ");
                puts(itoa(tv.tv_usec, nbuf, (int)sizeof(nbuf)));
                puts("us\n");
            }
            continue;
        }

        if (strcmp(line, "clock") == 0) {
            struct posix_timespec ts;
            if (sys_clock_gettime(POSIX_CLOCK_MONOTONIC, &ts) == 0) {
                char nbuf[16];
                puts("clock: ");
                puts(itoa(ts.tv_sec, nbuf, (int)sizeof(nbuf)));
                puts("s ");
                puts(itoa(ts.tv_nsec, nbuf, (int)sizeof(nbuf)));
                puts("ns\n");
            }
            continue;
        }

        if (strncmp(line, "sleepns ", 8) == 0) {
            struct posix_timespec req;
            req.tv_sec = 0;
            req.tv_nsec = parse_int(line + 8);
            sys_nanosleep(&req, 0);
            puts("ok\n");
            continue;
        }

        if (strncmp(line, "fcntl ", 6) == 0) {
            int fd = parse_int(line + 6);
            int flags = sys_fcntl(fd, POSIX_F_GETFL, 0);
            if (flags >= 0) {
                char nbuf[16];
                puts("flags=");
                puts(itoa(flags, nbuf, (int)sizeof(nbuf)));
                puts("\n");
            } else {
                puts("fcntl fail\n");
            }
            continue;
        }

        if (strncmp(line, "mem ", 4) == 0) {
            char *p = line + 4;
            while (*p == ' ') p++;
            char *sp = p;
            while (*sp && *sp != ' ') sp++;
            if (*sp == 0) {
                puts("usage: mem <hex> <n>\n");
                continue;
            }
            *sp++ = 0;
            while (*sp == ' ') sp++;
            uintptr_t addr = parse_hex(p);
            int n = parse_int(sp);
            char out[512];
            int rc = sys_mem_inspect(addr, n, out, (int)sizeof(out) - 1);
            if (rc > 0) {
                out[rc] = 0;
                puts(out);
            } else {
                puts("mem inspect fail\n");
            }
            continue;
        }

        if (strncmp(line, "addr ", 5) == 0) {
            uintptr_t addr = parse_hex(line + 5);
            char out[256];
            int rc = sys_addr_analyze(addr, out, (int)sizeof(out) - 1);
            if (rc > 0) {
                out[rc] = 0;
                puts(out);
            } else {
                puts("addr analyze fail\n");
            }
            continue;
        }

        if (strcmp(line, "klog") == 0) {
            char out[512];
            int rc = sys_debug_log(out, (int)sizeof(out) - 1);
            if (rc > 0) {
                out[rc] = 0;
                puts(out);
            } else {
                puts("klog empty\n");
            }
            continue;
        }

        if (strncmp(line, "dbg ", 4) == 0) {
            int lvl = parse_int(line + 4);
            int rc = sys_debug_level(lvl);
            puts((rc == 0) ? "dbg: ok\n" : "dbg: fail\n");
            continue;
        }

        if (strcmp(line, "swap") == 0) {
            char buf[256];
            int n = sys_swap_info(buf, (int)sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = 0;
                puts(buf);
            }
            continue;
        }

        if (strcmp(line, "mkfs") == 0) {
            sys_fs_reset();
            puts("fs reset\n");
            continue;
        }

        if (strcmp(line, "ls") == 0) {
            char buf[512];
            int n = sys_fs_list(buf, (int)sizeof(buf) - 1);
            if (n <= 0) {
                puts("(empty)\n");
            } else {
                buf[n] = 0;
                puts(buf);
            }
            continue;
        }

        if (strncmp(line, "cat ", 4) == 0) {
            char buf[260];
            int n = sys_fs_read(line + 4, buf, (int)sizeof(buf) - 1);
            if (n < 0) {
                puts("not found\n");
            } else {
                buf[n] = 0;
                puts(buf);
                puts("\n");
            }
            continue;
        }

        if (strncmp(line, "write ", 6) == 0) {
            char *name = line + 6;
            char *sp = name;
            while (*sp && *sp != ' ') {
                sp++;
            }
            if (*sp == 0) {
                puts("usage: write <name> <text>\n");
                continue;
            }
            *sp = 0;
            sp++;
            while (*sp == ' ') {
                sp++;
            }
            if (*sp == 0) {
                puts("usage: write <name> <text>\n");
                continue;
            }
            sys_fs_write(name, sp, (int)strlen(sp));
            puts("ok\n");
            continue;
        }

        if (strncmp(line, "exec ", 5) == 0) {
            int rc = sys_execve(line + 5, 0, 0);
            if (rc == -ENOENT) {
                puts("exec: file not found\n");
            } else if (rc == -EINVAL) {
                puts("exec: not a valid ELF\n");
            } else if (rc == -ENOSYS) {
                puts("exec: ELF loaded, execution path not yet enabled\n");
            } else {
                puts("exec: unexpected status\n");
            }
            continue;
        }


        puts("Unknown command.\n");
    }
}
