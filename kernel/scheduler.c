#include "scheduler.h"
#include "timer.h"
#include "swap.h"

#define SCHED_TASK_MAX 24
#define SCHED_LEVELS 3
#define SCHED_QUEUE_MAX 24
#define SCHED_STACK_SNAPSHOT 4096u

typedef struct {
    uint32_t id;
    uint8_t used;
    uint8_t level;
    uint16_t quantum;
    uint16_t remaining;
    uint32_t runtime;
    uint32_t swaps;
    char name[12];
} SchedTask;

static SchedTask g_tasks[SCHED_TASK_MAX];
static int g_queue[SCHED_LEVELS][SCHED_QUEUE_MAX];
static uint32_t g_q_head[SCHED_LEVELS];
static uint32_t g_q_tail[SCHED_LEVELS];
static uint32_t g_q_count[SCHED_LEVELS];
static uint32_t g_task_count = 0;
static int g_current = -1;
static uint32_t g_ticks = 0;
static uint32_t g_switches = 0;
static uint32_t g_last_hw_ticks = 0;

static uint16_t level_quantum(uint8_t level) {
    return (level == 0) ? 2u : (level == 1 ? 4u : 8u);
}

static void copy_name(char *dst, const char *src, int max) {
    int i = 0;
    while (i < (max - 1) && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static void enqueue_level(uint8_t level, int tid) {
    if (level >= SCHED_LEVELS || g_q_count[level] >= SCHED_QUEUE_MAX) {
        return;
    }
    g_queue[level][g_q_tail[level]] = tid;
    g_q_tail[level] = (g_q_tail[level] + 1u) % SCHED_QUEUE_MAX;
    g_q_count[level]++;
}

static int dequeue_level(uint8_t level) {
    if (level >= SCHED_LEVELS || g_q_count[level] == 0) {
        return -1;
    }
    int tid = g_queue[level][g_q_head[level]];
    g_q_head[level] = (g_q_head[level] + 1u) % SCHED_QUEUE_MAX;
    g_q_count[level]--;
    return tid;
}

static int pick_next(void) {
    for (uint8_t l = 0; l < SCHED_LEVELS; l++) {
        int tid = dequeue_level(l);
        if (tid >= 0) {
            return tid;
        }
    }
    return -1;
}

static int create_task(const char *name, uint8_t level) {
    if (g_task_count >= SCHED_TASK_MAX) {
        return -1;
    }
    int tid = (int)g_task_count;
    SchedTask *t = &g_tasks[tid];
    t->id = (uint32_t)tid;
    t->used = 1;
    t->level = level;
    t->quantum = level_quantum(level);
    t->remaining = t->quantum;
    t->runtime = 0;
    t->swaps = 0;
    copy_name(t->name, name, (int)sizeof(t->name));
    enqueue_level(level, tid);
    g_task_count++;
    return tid;
}

static void maybe_snapshot_stack(SchedTask *t) {
    if (!swap_is_ready() || !t) {
        return;
    }
    if ((g_ticks % 64u) != 0u) {
        return;
    }
    static uint8_t snapshot[SCHED_STACK_SNAPSHOT];
    for (uint32_t i = 0; i < SCHED_STACK_SNAPSHOT; i++) {
        snapshot[i] = (uint8_t)((t->id + t->runtime + i) & 0xffu);
    }
    if (swap_push_stack(t->id, snapshot, SCHED_STACK_SNAPSHOT) == 0) {
        t->swaps++;
    }
}

static void scheduler_boost(void) {
    if ((g_ticks % 256u) != 0u) {
        return;
    }
    for (uint32_t i = 0; i < g_task_count; i++) {
        if (!g_tasks[i].used) {
            continue;
        }
        g_tasks[i].level = 0;
        g_tasks[i].quantum = level_quantum(0);
        g_tasks[i].remaining = g_tasks[i].quantum;
        enqueue_level(0, (int)i);
    }
    g_current = -1;
}

void scheduler_init(void) {
    for (uint32_t i = 0; i < SCHED_TASK_MAX; i++) {
        g_tasks[i].used = 0;
    }
    for (uint8_t l = 0; l < SCHED_LEVELS; l++) {
        g_q_head[l] = g_q_tail[l] = g_q_count[l] = 0;
    }
    g_task_count = 0;
    g_ticks = 0;
    g_switches = 0;
    g_last_hw_ticks = timer_get_ticks();

    create_task("idle", 2);
    create_task("fs", 1);
    create_task("driver", 1);
    create_task("shell", 0);
    create_task("swap", 0);

    g_current = pick_next();
}

void scheduler_tick(uint32_t ticks) {
    if (ticks == 0 || g_task_count == 0) {
        return;
    }
    for (uint32_t step = 0; step < ticks; step++) {
        g_ticks++;

        if (g_current < 0) {
            g_current = pick_next();
            if (g_current < 0) {
                continue;
            }
            g_switches++;
        }

        SchedTask *cur = &g_tasks[g_current];
        cur->runtime++;
        maybe_snapshot_stack(cur);

        if (cur->remaining > 0) {
            cur->remaining--;
        }

        if (cur->remaining == 0) {
            if (cur->level < (SCHED_LEVELS - 1)) {
                cur->level++;
            }
            cur->quantum = level_quantum(cur->level);
            cur->remaining = cur->quantum;
            enqueue_level(cur->level, g_current);
            g_current = pick_next();
            if (g_current >= 0) {
                g_switches++;
            }
        }

        scheduler_boost();
    }
}

void scheduler_poll(void) {
    uint32_t now = timer_get_ticks();
    uint32_t delta = now - g_last_hw_ticks;
    g_last_hw_ticks = now;
    scheduler_tick(delta);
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

int scheduler_status(char *out, int max) {
    if (!out || max <= 0) {
        return -1;
    }
    scheduler_poll();

    int pos = 0;
    pos = append_text(out, pos, max, "sched: ticks=");
    pos = append_u32(out, pos, max, g_ticks);
    pos = append_text(out, pos, max, " switches=");
    pos = append_u32(out, pos, max, g_switches);
    pos = append_text(out, pos, max, " current=");
    pos = append_u32(out, pos, max, (g_current >= 0) ? (uint32_t)g_current : 0u);
    pos = append_text(out, pos, max, " q0=");
    pos = append_u32(out, pos, max, g_q_count[0]);
    pos = append_text(out, pos, max, " q1=");
    pos = append_u32(out, pos, max, g_q_count[1]);
    pos = append_text(out, pos, max, " q2=");
    pos = append_u32(out, pos, max, g_q_count[2]);
    pos = append_text(out, pos, max, " swap_writes=");
    pos = append_u32(out, pos, max, swap_write_count());
    pos = append_text(out, pos, max, " swap_q=");
    pos = append_u32(out, pos, max, swap_queue_depth());
    if (pos < (max - 1)) {
        out[pos++] = '\n';
    }
    out[pos] = 0;
    return pos;
}
