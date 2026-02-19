#include "elf.h"
#include "fs.h"

#define ELF_BUF_MAX (256 * 1024)
#define ELF_IMAGE_MAX (2 * 1024 * 1024)
#define ELF_MAGIC0 0x7f
#define ELF_MAGIC1 'E'
#define ELF_MAGIC2 'L'
#define ELF_MAGIC3 'F'
#define ELFCLASS32 1
#define ELFCLASS64 2
#define ELFDATA2LSB 1
#define ET_EXEC 2
#define ET_DYN 3
#define EM_ARM 40
#define EM_AARCH64 183
#define PT_LOAD 1

typedef struct {
    uint8_t e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf32Ehdr;

typedef struct {
    uint8_t e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf64Ehdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
} Elf32Phdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} Elf64Phdr;

static uint8_t g_elf_buf[ELF_BUF_MAX];
static uint8_t g_elf_image[ELF_IMAGE_MAX];
static uintptr_t g_last_entry = 0;
static uintptr_t g_loaded_entry = 0;

static void k_bzero(void *ptr, uint32_t len) {
    uint8_t *p = (uint8_t *)ptr;
    for (uint32_t i = 0; i < len; i++) {
        p[i] = 0;
    }
}

static void k_bcopy(void *dst, const void *src, uint32_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (uint32_t i = 0; i < len; i++) {
        d[i] = s[i];
    }
}

static int segment_bounds_ok(uint64_t offset, uint64_t size, uint64_t total) {
    if (offset > total) {
        return 0;
    }
    if (size > (total - offset)) {
        return 0;
    }
    return 1;
}

static int load_elf32_segments(const uint8_t *file, uint32_t file_size, const Elf32Ehdr *h, ElfImageInfo *out) {
    uint64_t min_vaddr = ~0ull;
    uint64_t max_vaddr = 0;
    uint16_t segments = 0;

    uint64_t ph_table_size = (uint64_t)h->e_phnum * (uint64_t)h->e_phentsize;
    if (!segment_bounds_ok(h->e_phoff, ph_table_size, file_size)) {
        return -10;
    }

    for (uint16_t i = 0; i < h->e_phnum; i++) {
        uint32_t off = h->e_phoff + (uint32_t)i * h->e_phentsize;
        if (!segment_bounds_ok(off, sizeof(Elf32Phdr), file_size)) {
            return -11;
        }
        const Elf32Phdr *ph = (const Elf32Phdr *)(file + off);
        if (ph->p_type != PT_LOAD) {
            continue;
        }
        if (ph->p_filesz > ph->p_memsz) {
            return -12;
        }
        if (!segment_bounds_ok(ph->p_offset, ph->p_filesz, file_size)) {
            return -13;
        }
        if (ph->p_memsz == 0) {
            continue;
        }
        if ((uint64_t)ph->p_vaddr < min_vaddr) {
            min_vaddr = ph->p_vaddr;
        }
        if ((uint64_t)ph->p_vaddr + ph->p_memsz > max_vaddr) {
            max_vaddr = (uint64_t)ph->p_vaddr + ph->p_memsz;
        }
        segments++;
    }

    if (segments == 0 || min_vaddr >= max_vaddr) {
        return -14;
    }

    uint64_t span = max_vaddr - min_vaddr;
    if (span > ELF_IMAGE_MAX) {
        return -15;
    }

    k_bzero(g_elf_image, (uint32_t)span);

    for (uint16_t i = 0; i < h->e_phnum; i++) {
        uint32_t off = h->e_phoff + (uint32_t)i * h->e_phentsize;
        const Elf32Phdr *ph = (const Elf32Phdr *)(file + off);
        if (ph->p_type != PT_LOAD || ph->p_memsz == 0) {
            continue;
        }
        uint64_t image_off = (uint64_t)ph->p_vaddr - min_vaddr;
        if (image_off + ph->p_memsz > span) {
            return -16;
        }
        if (ph->p_filesz > 0) {
            k_bcopy(&g_elf_image[image_off], &file[ph->p_offset], ph->p_filesz);
        }
    }

    if ((uint64_t)h->e_entry < min_vaddr || (uint64_t)h->e_entry >= max_vaddr) {
        return -17;
    }

    out->entry = (uintptr_t)h->e_entry;
    out->loaded_entry = (uintptr_t)&g_elf_image[(uint64_t)h->e_entry - min_vaddr];
    out->image_size = (uint32_t)span;
    out->segments = segments;
    g_last_entry = out->entry;
    g_loaded_entry = out->loaded_entry;
    return 0;
}

static int load_elf64_segments(const uint8_t *file, uint32_t file_size, const Elf64Ehdr *h, ElfImageInfo *out) {
    uint64_t min_vaddr = ~0ull;
    uint64_t max_vaddr = 0;
    uint16_t segments = 0;

    uint64_t ph_table_size = (uint64_t)h->e_phnum * (uint64_t)h->e_phentsize;
    if (!segment_bounds_ok(h->e_phoff, ph_table_size, file_size)) {
        return -10;
    }

    for (uint16_t i = 0; i < h->e_phnum; i++) {
        uint64_t off = h->e_phoff + (uint64_t)i * h->e_phentsize;
        if (!segment_bounds_ok(off, sizeof(Elf64Phdr), file_size)) {
            return -11;
        }
        const Elf64Phdr *ph = (const Elf64Phdr *)(file + off);
        if (ph->p_type != PT_LOAD) {
            continue;
        }
        if (ph->p_filesz > ph->p_memsz) {
            return -12;
        }
        if (!segment_bounds_ok(ph->p_offset, ph->p_filesz, file_size)) {
            return -13;
        }
        if (ph->p_memsz == 0) {
            continue;
        }
        if (ph->p_vaddr < min_vaddr) {
            min_vaddr = ph->p_vaddr;
        }
        if (ph->p_vaddr + ph->p_memsz > max_vaddr) {
            max_vaddr = ph->p_vaddr + ph->p_memsz;
        }
        segments++;
    }

    if (segments == 0 || min_vaddr >= max_vaddr) {
        return -14;
    }

    uint64_t span = max_vaddr - min_vaddr;
    if (span > ELF_IMAGE_MAX) {
        return -15;
    }

    k_bzero(g_elf_image, (uint32_t)span);

    for (uint16_t i = 0; i < h->e_phnum; i++) {
        uint64_t off = h->e_phoff + (uint64_t)i * h->e_phentsize;
        const Elf64Phdr *ph = (const Elf64Phdr *)(file + off);
        if (ph->p_type != PT_LOAD || ph->p_memsz == 0) {
            continue;
        }
        uint64_t image_off = ph->p_vaddr - min_vaddr;
        if (image_off + ph->p_memsz > span) {
            return -16;
        }
        if (ph->p_filesz > 0) {
            k_bcopy(&g_elf_image[image_off], &file[ph->p_offset], (uint32_t)ph->p_filesz);
        }
    }

    if (h->e_entry < min_vaddr || h->e_entry >= max_vaddr) {
        return -17;
    }

    out->entry = (uintptr_t)h->e_entry;
    out->loaded_entry = (uintptr_t)&g_elf_image[h->e_entry - min_vaddr];
    out->image_size = (uint32_t)span;
    out->segments = segments;
    g_last_entry = out->entry;
    g_loaded_entry = out->loaded_entry;
    return 0;
}

static int valid_magic(const uint8_t *ident) {
    return ident[0] == ELF_MAGIC0 && ident[1] == ELF_MAGIC1 && ident[2] == ELF_MAGIC2 && ident[3] == ELF_MAGIC3;
}

uintptr_t elf_last_entry(void) {
    return g_last_entry;
}

uintptr_t elf_loaded_entry(void) {
    return g_loaded_entry;
}

int elf_load_from_fs(const char *path, ElfImageInfo *out) {
    if (!path || !out) {
        return -1;
    }

    int size = fs_size(path);
    if (size <= 0) {
        return -2;
    }
    if (size > ELF_BUF_MAX) {
        return -9;
    }

    int n = fs_read(path, (char *)g_elf_buf, size);
    if (n < 64) {
        return -3;
    }

    if (!valid_magic(g_elf_buf)) {
        return -4;
    }
    if (g_elf_buf[5] != ELFDATA2LSB) {
        return -5;
    }

    if (g_elf_buf[4] == ELFCLASS32) {
        Elf32Ehdr *h = (Elf32Ehdr *)g_elf_buf;
        if (h->e_type != ET_EXEC && h->e_type != ET_DYN) {
            return -6;
        }
        if (h->e_machine != EM_ARM && h->e_machine != EM_AARCH64) {
            return -7;
        }
        out->bits = 32;
        out->machine = h->e_machine;
        out->type = h->e_type;
        out->phnum = h->e_phnum;
        return load_elf32_segments(g_elf_buf, (uint32_t)n, h, out);
    }

    if (g_elf_buf[4] == ELFCLASS64) {
        Elf64Ehdr *h = (Elf64Ehdr *)g_elf_buf;
        if (h->e_type != ET_EXEC && h->e_type != ET_DYN) {
            return -6;
        }
        if (h->e_machine != EM_ARM && h->e_machine != EM_AARCH64) {
            return -7;
        }
        out->bits = 64;
        out->machine = h->e_machine;
        out->type = h->e_type;
        out->phnum = h->e_phnum;
        return load_elf64_segments(g_elf_buf, (uint32_t)n, h, out);
    }

    return -8;
}
