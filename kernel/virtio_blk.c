#include "virtio_blk.h"

#if defined(PLATFORM_VIRT)

#define VIRTIO_MMIO_MAGIC         0x000
#define VIRTIO_MMIO_VERSION       0x004
#define VIRTIO_MMIO_DEVICE_ID     0x008
#define VIRTIO_MMIO_VENDOR_ID     0x00c
#define VIRTIO_MMIO_DEVICE_FEAT   0x010
#define VIRTIO_MMIO_DEVICE_FEAT_S 0x014
#define VIRTIO_MMIO_DRIVER_FEAT   0x020
#define VIRTIO_MMIO_DRIVER_FEAT_S 0x024
#define VIRTIO_MMIO_QUEUE_SEL     0x030
#define VIRTIO_MMIO_QUEUE_NUM_MAX 0x034
#define VIRTIO_MMIO_QUEUE_NUM     0x038
#define VIRTIO_MMIO_QUEUE_READY   0x044
#define VIRTIO_MMIO_QUEUE_NOTIFY  0x050
#define VIRTIO_MMIO_INT_STATUS    0x060
#define VIRTIO_MMIO_INT_ACK       0x064
#define VIRTIO_MMIO_STATUS        0x070
#define VIRTIO_MMIO_Q_DESC_LOW    0x080
#define VIRTIO_MMIO_Q_DESC_HIGH   0x084
#define VIRTIO_MMIO_Q_AVAIL_LOW   0x090
#define VIRTIO_MMIO_Q_AVAIL_HIGH  0x094
#define VIRTIO_MMIO_Q_USED_LOW    0x0a0
#define VIRTIO_MMIO_Q_USED_HIGH   0x0a4
#define VIRTIO_MMIO_CONFIG        0x100

#define VIRTIO_MAGIC_VALUE        0x74726976u
#define VIRTIO_VENDOR_QEMU        0x554d4551u
#define VIRTIO_DEVICE_BLOCK       2u

#define VIRTIO_STATUS_ACK         1u
#define VIRTIO_STATUS_DRIVER      2u
#define VIRTIO_STATUS_DRIVER_OK   4u
#define VIRTIO_STATUS_FEATURES_OK 8u
#define VIRTIO_STATUS_FAILED      128u

#define VIRTQ_DESC_F_NEXT         1u
#define VIRTQ_DESC_F_WRITE        2u

#define VIRTIO_BLK_T_IN           0u
#define VIRTIO_BLK_T_OUT          1u

#define VIRTQ_SIZE                8
#define BLK_SECTOR_SIZE           512u
#define BLK_TIMEOUT_LOOPS         5000000u

typedef struct {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} VirtqDesc;

typedef struct {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[VIRTQ_SIZE];
    uint16_t used_event;
} VirtqAvail;

typedef struct {
    uint32_t id;
    uint32_t len;
} VirtqUsedElem;

typedef struct {
    uint16_t flags;
    uint16_t idx;
    VirtqUsedElem ring[VIRTQ_SIZE];
    uint16_t avail_event;
} VirtqUsed;

typedef struct {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
} VirtioBlkReqHeader;

static uint32_t g_mmio_base = 0;
static int g_ready = 0;
static uint64_t g_capacity = 0;
static uint16_t g_last_used_idx = 0;

static VirtqDesc g_desc[VIRTQ_SIZE] __attribute__((aligned(16)));
static VirtqAvail g_avail __attribute__((aligned(2)));
static VirtqUsed g_used __attribute__((aligned(4)));
static VirtioBlkReqHeader g_req_hdr __attribute__((aligned(16)));
static uint8_t g_req_data[BLK_SECTOR_SIZE] __attribute__((aligned(16)));
static volatile uint8_t g_req_status __attribute__((aligned(16)));

static inline void cpu_relax(void) {
#if defined(ARCH_ARM64)
    __asm__ volatile("yield" ::: "memory");
#else
    __asm__ volatile("nop" ::: "memory");
#endif
}

static inline void mem_barrier(void) {
#if defined(ARCH_ARM64)
    __asm__ volatile("dmb ish" ::: "memory");
#else
    __asm__ volatile("dmb" ::: "memory");
#endif
}

static inline volatile uint32_t *mmio_reg(uint32_t off) {
    return (volatile uint32_t *)(uintptr_t)(g_mmio_base + off);
}

static inline uint32_t mmio_read(uint32_t off) {
    return *mmio_reg(off);
}

static inline void mmio_write(uint32_t off, uint32_t value) {
    *mmio_reg(off) = value;
}

static void mmio_write_addr_pair(uint32_t low_off, uint32_t high_off, uintptr_t addr) {
#if defined(ARCH_ARM64)
    mmio_write(low_off, (uint32_t)(addr & 0xffffffffu));
    mmio_write(high_off, (uint32_t)(((uint64_t)addr >> 32) & 0xffffffffu));
#else
    mmio_write(low_off, (uint32_t)addr);
    mmio_write(high_off, 0);
#endif
}

static void zero_bytes(void *ptr, uint32_t len) {
    uint8_t *b = (uint8_t *)ptr;
    for (uint32_t i = 0; i < len; i++) {
        b[i] = 0;
    }
}

static void copy_bytes(void *dst, const void *src, uint32_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0; i < len; i++) {
        d[i] = s[i];
    }
}

static int virtio_blk_rw_sector(uint32_t sector, void *buf512, int is_write) {
    if (!g_ready || !buf512) {
        return -1;
    }
    if ((uint64_t)sector >= g_capacity) {
        return -2;
    }

    g_req_hdr.type = is_write ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN;
    g_req_hdr.reserved = 0;
    g_req_hdr.sector = (uint64_t)sector;
    g_req_status = 0xffu;

    if (is_write) {
        copy_bytes(g_req_data, buf512, BLK_SECTOR_SIZE);
    }

    g_desc[0].addr = (uint64_t)(uintptr_t)&g_req_hdr;
    g_desc[0].len = (uint32_t)sizeof(VirtioBlkReqHeader);
    g_desc[0].flags = VIRTQ_DESC_F_NEXT;
    g_desc[0].next = 1;

    g_desc[1].addr = (uint64_t)(uintptr_t)&g_req_data[0];
    g_desc[1].len = BLK_SECTOR_SIZE;
    g_desc[1].flags = (uint16_t)(VIRTQ_DESC_F_NEXT | (is_write ? 0u : VIRTQ_DESC_F_WRITE));
    g_desc[1].next = 2;

    g_desc[2].addr = (uint64_t)(uintptr_t)&g_req_status;
    g_desc[2].len = 1;
    g_desc[2].flags = VIRTQ_DESC_F_WRITE;
    g_desc[2].next = 0;

    mem_barrier();
    uint16_t slot = (uint16_t)(g_avail.idx % VIRTQ_SIZE);
    g_avail.ring[slot] = 0;
    mem_barrier();
    g_avail.idx = (uint16_t)(g_avail.idx + 1);
    mem_barrier();

    mmio_write(VIRTIO_MMIO_QUEUE_NOTIFY, 0);

    uint32_t spin = BLK_TIMEOUT_LOOPS;
    while (g_used.idx == g_last_used_idx && spin--) {
        cpu_relax();
    }
    if (g_used.idx == g_last_used_idx) {
        return -3;
    }

    g_last_used_idx = g_used.idx;

    if (g_req_status != 0) {
        return -4;
    }

    if (!is_write) {
        copy_bytes(buf512, g_req_data, BLK_SECTOR_SIZE);
    }

    uint32_t irq = mmio_read(VIRTIO_MMIO_INT_STATUS);
    if (irq) {
        mmio_write(VIRTIO_MMIO_INT_ACK, irq);
    }
    return 0;
}

int virtio_blk_register_mmio(uint32_t base) {
    if (g_ready) {
        return 0;
    }

    g_mmio_base = base;

    if (mmio_read(VIRTIO_MMIO_MAGIC) != VIRTIO_MAGIC_VALUE) {
        return -1;
    }
    if (mmio_read(VIRTIO_MMIO_VENDOR_ID) != VIRTIO_VENDOR_QEMU) {
        return -1;
    }
    if (mmio_read(VIRTIO_MMIO_DEVICE_ID) != VIRTIO_DEVICE_BLOCK) {
        return -1;
    }

    mmio_write(VIRTIO_MMIO_STATUS, 0);
    mmio_write(VIRTIO_MMIO_STATUS, VIRTIO_STATUS_ACK);
    mmio_write(VIRTIO_MMIO_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);

    mmio_write(VIRTIO_MMIO_DEVICE_FEAT_S, 0);
    (void)mmio_read(VIRTIO_MMIO_DEVICE_FEAT);
    mmio_write(VIRTIO_MMIO_DRIVER_FEAT_S, 0);
    mmio_write(VIRTIO_MMIO_DRIVER_FEAT, 0);

    uint32_t status = mmio_read(VIRTIO_MMIO_STATUS);
    status |= VIRTIO_STATUS_FEATURES_OK;
    mmio_write(VIRTIO_MMIO_STATUS, status);
    if ((mmio_read(VIRTIO_MMIO_STATUS) & VIRTIO_STATUS_FEATURES_OK) == 0) {
        mmio_write(VIRTIO_MMIO_STATUS, mmio_read(VIRTIO_MMIO_STATUS) | VIRTIO_STATUS_FAILED);
        return -2;
    }

    zero_bytes(g_desc, (uint32_t)sizeof(g_desc));
    zero_bytes(g_avail, (uint32_t)sizeof(g_avail));
    zero_bytes(g_used, (uint32_t)sizeof(g_used));

    mmio_write(VIRTIO_MMIO_QUEUE_SEL, 0);
    uint32_t qmax = mmio_read(VIRTIO_MMIO_QUEUE_NUM_MAX);
    if (qmax < 3) {
        mmio_write(VIRTIO_MMIO_STATUS, mmio_read(VIRTIO_MMIO_STATUS) | VIRTIO_STATUS_FAILED);
        return -3;
    }

    mmio_write(VIRTIO_MMIO_QUEUE_NUM, (qmax < VIRTQ_SIZE) ? qmax : VIRTQ_SIZE);
    mmio_write_addr_pair(VIRTIO_MMIO_Q_DESC_LOW, VIRTIO_MMIO_Q_DESC_HIGH, (uintptr_t)&g_desc[0]);
    mmio_write_addr_pair(VIRTIO_MMIO_Q_AVAIL_LOW, VIRTIO_MMIO_Q_AVAIL_HIGH, (uintptr_t)&g_avail);
    mmio_write_addr_pair(VIRTIO_MMIO_Q_USED_LOW, VIRTIO_MMIO_Q_USED_HIGH, (uintptr_t)&g_used);
    mmio_write(VIRTIO_MMIO_QUEUE_READY, 1);

    uint32_t cap_lo = mmio_read(VIRTIO_MMIO_CONFIG + 0x0);
    uint32_t cap_hi = mmio_read(VIRTIO_MMIO_CONFIG + 0x4);
    g_capacity = ((uint64_t)cap_hi << 32) | cap_lo;
    g_last_used_idx = 0;

    status = mmio_read(VIRTIO_MMIO_STATUS);
    status |= VIRTIO_STATUS_DRIVER_OK;
    mmio_write(VIRTIO_MMIO_STATUS, status);

    g_ready = 1;
    return 0;
}

int virtio_blk_is_ready(void) {
    return g_ready;
}

uint32_t virtio_blk_capacity_sectors(void) {
    return (g_capacity > 0xffffffffull) ? 0xffffffffu : (uint32_t)g_capacity;
}

int virtio_blk_read_sector(uint32_t sector, void *buf512) {
    return virtio_blk_rw_sector(sector, buf512, 0);
}

int virtio_blk_write_sector(uint32_t sector, const void *buf512) {
    return virtio_blk_rw_sector(sector, (void *)buf512, 1);
}

#else

int virtio_blk_register_mmio(uint32_t base) {
    (void)base;
    return -1;
}

int virtio_blk_is_ready(void) {
    return 0;
}

uint32_t virtio_blk_capacity_sectors(void) {
    return 0;
}

int virtio_blk_read_sector(uint32_t sector, void *buf512) {
    (void)sector;
    (void)buf512;
    return -1;
}

int virtio_blk_write_sector(uint32_t sector, const void *buf512) {
    (void)sector;
    (void)buf512;
    return -1;
}

#endif
