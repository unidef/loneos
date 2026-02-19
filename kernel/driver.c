#include "driver.h"
#include "uart.h"
#include "timer.h"
#include "vic.h"
#include "fs.h"
#include "types.h"
#include "virtio_blk.h"

#define DRIVER_MAX 16

#if defined(PLATFORM_VIRT)
#define QEMU_VIRTIO_MMIO_BASE   0x0A000000u
#define QEMU_VIRTIO_MMIO_STRIDE 0x00000200u
#define QEMU_VIRTIO_MMIO_SLOTS  32
#define QEMU_VIRTIO_MAGIC       0x74726976u
#define QEMU_VIRTIO_VENDOR      0x554d4551u
#define VIRTIO_MMIO_MAGIC       0x000
#define VIRTIO_MMIO_VERSION     0x004
#define VIRTIO_MMIO_DEVICE_ID   0x008
#define VIRTIO_MMIO_VENDOR_ID   0x00c
#define QEMU_VIRTIO_MAX_DEVICES 8
#endif

static const KernelDriver *g_drivers[DRIVER_MAX];
static int g_driver_count = 0;

#if defined(PLATFORM_VIRT)
static KernelDriver g_virtio_drivers[QEMU_VIRTIO_MAX_DEVICES];
static char g_virtio_names[QEMU_VIRTIO_MAX_DEVICES][48];
static int g_virtio_count = 0;

static uint32_t mmio_read32(uint32_t base, uint32_t off) {
    return *(volatile uint32_t *)(uintptr_t)(base + off);
}

static char hex_digit(uint32_t n) {
    return (char)((n < 10u) ? ('0' + n) : ('a' + (n - 10u)));
}

static int append_text(char *out, int pos, int max, const char *text) {
    for (int i = 0; text[i] && pos < (max - 1); i++) {
        out[pos++] = text[i];
    }
    out[pos] = 0;
    return pos;
}

static int append_hex32(char *out, int pos, int max, uint32_t value) {
    pos = append_text(out, pos, max, "0x");
    for (int shift = 28; shift >= 0 && pos < (max - 1); shift -= 4) {
        out[pos++] = hex_digit((value >> shift) & 0xFu);
    }
    out[pos] = 0;
    return pos;
}

static const char *virtio_device_name(uint32_t id) {
    switch (id) {
        case 1: return "net";
        case 2: return "blk";
        case 3: return "console";
        case 4: return "rng";
        case 5: return "balloon";
        case 8: return "scsi";
        case 9: return "9p";
        case 16: return "gpu";
        case 18: return "input";
        case 19: return "vsock";
        case 24: return "mem";
        default: return "unknown";
    }
}

static int virtio_generic_probe(void) {
    return 0;
}

static int virtio_blk_probe(void) {
    return virtio_blk_is_ready() ? 0 : -1;
}

static void register_virtio_mmio_drivers(void) {
    g_virtio_count = 0;
    for (int i = 0; i < QEMU_VIRTIO_MMIO_SLOTS && g_virtio_count < QEMU_VIRTIO_MAX_DEVICES; i++) {
        uint32_t base = QEMU_VIRTIO_MMIO_BASE + (uint32_t)i * QEMU_VIRTIO_MMIO_STRIDE;
        uint32_t magic = mmio_read32(base, VIRTIO_MMIO_MAGIC);
        uint32_t version = mmio_read32(base, VIRTIO_MMIO_VERSION);
        uint32_t dev_id = mmio_read32(base, VIRTIO_MMIO_DEVICE_ID);
        uint32_t vendor = mmio_read32(base, VIRTIO_MMIO_VENDOR_ID);

        if (magic != QEMU_VIRTIO_MAGIC || vendor != QEMU_VIRTIO_VENDOR || dev_id == 0) {
            continue;
        }
        if (version != 1u && version != 2u) {
            continue;
        }

        char *name = g_virtio_names[g_virtio_count];
        int pos = 0;
        pos = append_text(name, pos, 48, "virtio.");
        pos = append_text(name, pos, 48, virtio_device_name(dev_id));
        pos = append_text(name, pos, 48, "@");
        append_hex32(name, pos, 48, base);

        if (dev_id == 2u) {
            (void)virtio_blk_register_mmio(base);
        }

        g_virtio_drivers[g_virtio_count].name = name;
        g_virtio_drivers[g_virtio_count].probe = (dev_id == 2u) ? virtio_blk_probe : virtio_generic_probe;
        g_virtio_drivers[g_virtio_count].irq = 0;
        driver_register(&g_virtio_drivers[g_virtio_count]);
        g_virtio_count++;
    }
}
#endif

void driver_init_registry(void) {
    g_driver_count = 0;
    for (int i = 0; i < DRIVER_MAX; i++) {
        g_drivers[i] = 0;
    }
}

int driver_register(const KernelDriver *driver) {
    if (!driver || !driver->name || g_driver_count >= DRIVER_MAX) {
        return -1;
    }
    g_drivers[g_driver_count++] = driver;
    return 0;
}

int driver_probe_all(void) {
    int ok = 0;
    for (int i = 0; i < g_driver_count; i++) {
        if (g_drivers[i] && g_drivers[i]->probe) {
            if (g_drivers[i]->probe() == 0) {
                ok++;
            }
        }
    }
    return ok;
}

int driver_list(char *out, int max) {
    if (!out || max <= 0) {
        return -1;
    }
    int pos = 0;
    for (int i = 0; i < g_driver_count; i++) {
        const char *name = g_drivers[i] ? g_drivers[i]->name : 0;
        for (int j = 0; name && name[j] && pos < max; j++) {
            out[pos++] = name[j];
        }
        if ((i + 1) < g_driver_count && pos < max) {
            out[pos++] = '\n';
        }
    }
    if (pos < max) {
        out[pos] = 0;
    }
    return pos;
}

static int fs_driver_probe(void) {
    fs_init();
    return 0;
}

static int timer_driver_probe(void) {
    timer_init(10000);
#if !defined(ARCH_ARM64)
    vic_enable_irq(4);
#endif
    return 0;
}

static int shell_driver_probe(void) {
    uart_puts("Driver framework initialized\n");
    return 0;
}

static const KernelDriver g_fs_driver = {
    .name = "fs.memtree",
    .probe = fs_driver_probe,
    .irq = 0,
};

static const KernelDriver g_timer_driver = {
    .name = "timer.system",
    .probe = timer_driver_probe,
    .irq = 0,
};

static const KernelDriver g_shell_driver = {
    .name = "shell.console",
    .probe = shell_driver_probe,
    .irq = 0,
};

void driver_register_builtin(void) {
    driver_register(&g_fs_driver);
    driver_register(&g_timer_driver);
    driver_register(&g_shell_driver);
#if defined(PLATFORM_VIRT)
    register_virtio_mmio_drivers();
#endif
}
