#include "swap.h"
#include "virtio_blk.h"

#define SWAP_SECTOR_SIZE 512u
#define SWAP_SLOT_BYTES  4096u
#define SWAP_SLOT_SECTORS (SWAP_SLOT_BYTES / SWAP_SECTOR_SIZE)
#define SWAP_TOTAL_SECTORS (SWAP_STACK_BYTES / SWAP_SECTOR_SIZE)
#define SWAP_BASE_LBA 65536u
#define SWAP_QUEUE_MAX 256

typedef struct {
    uint32_t task_id;
    uint32_t len;
    uint32_t lba;
} SwapEntry;

static SwapEntry g_queue[SWAP_QUEUE_MAX];
static uint32_t g_q_head = 0;
static uint32_t g_q_tail = 0;
static uint32_t g_q_count = 0;
static uint32_t g_q_drops = 0;
static uint32_t g_writes = 0;
static uint32_t g_next_slot = 0;
static int g_ready = 0;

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

void swap_init(void) {
    g_q_head = g_q_tail = g_q_count = g_q_drops = g_writes = 0;
    g_next_slot = 0;
    g_ready = 0;

    if (!virtio_blk_is_ready()) {
        return;
    }
    uint32_t cap = virtio_blk_capacity_sectors();
    if (cap < (SWAP_BASE_LBA + SWAP_TOTAL_SECTORS)) {
        return;
    }
    g_ready = 1;
}

int swap_is_ready(void) {
    return g_ready;
}

int swap_push_stack(uint32_t task_id, const uint8_t *data, uint32_t len) {
    if (!g_ready || !data) {
        return -1;
    }
    if (len > SWAP_SLOT_BYTES) {
        len = SWAP_SLOT_BYTES;
    }

    uint8_t sector[SWAP_SECTOR_SIZE];
    uint32_t src_off = 0;
    uint32_t slot_count = SWAP_TOTAL_SECTORS / SWAP_SLOT_SECTORS;
    uint32_t slot = g_next_slot % slot_count;
    uint32_t lba = SWAP_BASE_LBA + slot * SWAP_SLOT_SECTORS;

    for (uint32_t i = 0; i < SWAP_SLOT_SECTORS; i++) {
        for (uint32_t j = 0; j < SWAP_SECTOR_SIZE; j++) {
            uint32_t idx = src_off + j;
            sector[j] = (idx < len) ? data[idx] : 0;
        }
        if (virtio_blk_write_sector(lba + i, sector) < 0) {
            return -2;
        }
        src_off += SWAP_SECTOR_SIZE;
    }

    if (g_q_count == SWAP_QUEUE_MAX) {
        g_q_head = (g_q_head + 1u) % SWAP_QUEUE_MAX;
        g_q_count--;
        g_q_drops++;
    }

    g_queue[g_q_tail].task_id = task_id;
    g_queue[g_q_tail].len = len;
    g_queue[g_q_tail].lba = lba;
    g_q_tail = (g_q_tail + 1u) % SWAP_QUEUE_MAX;
    g_q_count++;
    g_next_slot++;
    g_writes++;
    return 0;
}

uint32_t swap_queue_depth(void) {
    return g_q_count;
}

uint32_t swap_write_count(void) {
    return g_writes;
}

int swap_status(char *out, int max) {
    if (!out || max <= 0) {
        return -1;
    }
    int pos = 0;
    pos = append_text(out, pos, max, "swap: ");
    pos = append_text(out, pos, max, g_ready ? "ready" : "off");
    pos = append_text(out, pos, max, " bytes=");
    pos = append_u32(out, pos, max, SWAP_STACK_BYTES);
    pos = append_text(out, pos, max, " queued=");
    pos = append_u32(out, pos, max, g_q_count);
    pos = append_text(out, pos, max, " writes=");
    pos = append_u32(out, pos, max, g_writes);
    pos = append_text(out, pos, max, " drops=");
    pos = append_u32(out, pos, max, g_q_drops);
    if (pos < (max - 1)) {
        out[pos++] = '\n';
    }
    out[pos] = 0;
    return pos;
}
