#include "fs.h"
#include "types.h"
#include "virtio_blk.h"

#define FS_MAX_FILES 64
#define FS_NAME_MAX  24
#define FS_DATA_MAX  256
#define FS_DISK_MAGIC 0x4c465331u
#define FS_DISK_VERSION 1u
#define FS_DISK_LBA_START 8u
#define FS_SECTOR_SIZE 512u

typedef struct FsNode {
    char name[FS_NAME_MAX];
    uint8_t data[FS_DATA_MAX];
    int size;
    int left;
    int right;
    int used;
} FsNode;

static FsNode g_nodes[FS_MAX_FILES];
static int g_root = -1;

typedef struct {
    uint32_t magic;
    uint32_t version;
    int32_t root;
    FsNode nodes[FS_MAX_FILES];
    uint32_t checksum;
} FsDiskImage;

#define FS_DISK_IMAGE_SECTORS ((uint32_t)((sizeof(FsDiskImage) + FS_SECTOR_SIZE - 1u) / FS_SECTOR_SIZE))

static FsDiskImage g_fs_image;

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

static uint32_t fs_checksum_image(const FsDiskImage *img) {
    const uint8_t *bytes = (const uint8_t *)img;
    uint32_t sum = 0;
    uint32_t limit = (uint32_t)((uintptr_t)&img->checksum - (uintptr_t)img);
    for (uint32_t i = 0; i < limit; i++) {
        sum = (sum << 5) - sum + bytes[i];
    }
    return sum;
}

static void fs_clear_memory(void) {
    for (int i = 0; i < FS_MAX_FILES; i++) {
        g_nodes[i].used = 0;
    }
    g_root = -1;
}

static int fs_persist_read_image(FsDiskImage *img) {
    uint8_t sector[FS_SECTOR_SIZE];
    uint8_t *dst = (uint8_t *)img;
    uint32_t remaining = (uint32_t)sizeof(FsDiskImage);
    for (uint32_t i = 0; i < FS_DISK_IMAGE_SECTORS; i++) {
        if (virtio_blk_read_sector(FS_DISK_LBA_START + i, sector) < 0) {
            return -1;
        }
        uint32_t chunk = (remaining > FS_SECTOR_SIZE) ? FS_SECTOR_SIZE : remaining;
        k_bcopy(dst, sector, chunk);
        dst += chunk;
        remaining -= chunk;
    }
    return 0;
}

static int fs_persist_write_image(const FsDiskImage *img) {
    uint8_t sector[FS_SECTOR_SIZE];
    const uint8_t *src = (const uint8_t *)img;
    uint32_t remaining = (uint32_t)sizeof(FsDiskImage);
    for (uint32_t i = 0; i < FS_DISK_IMAGE_SECTORS; i++) {
        k_bzero(sector, FS_SECTOR_SIZE);
        uint32_t chunk = (remaining > FS_SECTOR_SIZE) ? FS_SECTOR_SIZE : remaining;
        k_bcopy(sector, src, chunk);
        if (virtio_blk_write_sector(FS_DISK_LBA_START + i, sector) < 0) {
            return -1;
        }
        src += chunk;
        remaining -= chunk;
    }
    return 0;
}

static int fs_persist_load(void) {
    if (!virtio_blk_is_ready()) {
        return -1;
    }
    if (virtio_blk_capacity_sectors() < (FS_DISK_LBA_START + FS_DISK_IMAGE_SECTORS)) {
        return -1;
    }

    FsDiskImage *image = &g_fs_image;
    if (fs_persist_read_image(image) < 0) {
        return -1;
    }
    if (image->magic != FS_DISK_MAGIC || image->version != FS_DISK_VERSION) {
        return -1;
    }
    if (image->checksum != fs_checksum_image(image)) {
        return -1;
    }
    if (image->root < -1 || image->root >= FS_MAX_FILES) {
        return -1;
    }

    k_bcopy(g_nodes, image->nodes, (uint32_t)sizeof(g_nodes));
    g_root = image->root;
    return 0;
}

static void fs_persist_sync(void) {
    if (!virtio_blk_is_ready()) {
        return;
    }
    if (virtio_blk_capacity_sectors() < (FS_DISK_LBA_START + FS_DISK_IMAGE_SECTORS)) {
        return;
    }

    FsDiskImage *image = &g_fs_image;
    image->magic = FS_DISK_MAGIC;
    image->version = FS_DISK_VERSION;
    image->root = g_root;
    k_bcopy(image->nodes, g_nodes, (uint32_t)sizeof(g_nodes));
    image->checksum = fs_checksum_image(image);
    (void)fs_persist_write_image(image);
}

static int k_strcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) {
        a++;
        b++;
    }
    return (int)(unsigned char)(*a) - (int)(unsigned char)(*b);
}

static int k_strlen(const char *s) {
    int len = 0;
    while (*s++) {
        len++;
    }
    return len;
}

static int k_strncpy(char *dst, const char *src, int max) {
    int i = 0;
    while (i < (max - 1) && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
    return i;
}

static int alloc_node(void) {
    for (int i = 0; i < FS_MAX_FILES; i++) {
        if (!g_nodes[i].used) {
            g_nodes[i].used = 1;
            g_nodes[i].left = -1;
            g_nodes[i].right = -1;
            g_nodes[i].size = 0;
            g_nodes[i].name[0] = 0;
            return i;
        }
    }
    return -1;
}

void fs_init(void) {
    fs_clear_memory();
    if (fs_persist_load() < 0) {
        fs_persist_sync();
    }
}

int fs_reset(void) {
    fs_clear_memory();
    fs_persist_sync();
    return 0;
}

static int insert_node(int root, int node) {
    if (root < 0) {
        return node;
    }
    int cmp = k_strcmp(g_nodes[node].name, g_nodes[root].name);
    if (cmp < 0) {
        g_nodes[root].left = insert_node(g_nodes[root].left, node);
    } else if (cmp > 0) {
        g_nodes[root].right = insert_node(g_nodes[root].right, node);
    } else {
        return root;
    }
    return root;
}

static int find_node(int root, const char *name) {
    int cur = root;
    while (cur >= 0) {
        int cmp = k_strcmp(name, g_nodes[cur].name);
        if (cmp == 0) {
            return cur;
        }
        cur = (cmp < 0) ? g_nodes[cur].left : g_nodes[cur].right;
    }
    return -1;
}

int fs_create(const char *name) {
    if (!name || name[0] == 0) {
        return -1;
    }
    if (k_strlen(name) >= FS_NAME_MAX) {
        return -2;
    }
    if (find_node(g_root, name) >= 0) {
        return 0;
    }
    int n = alloc_node();
    if (n < 0) {
        return -3;
    }
    k_strncpy(g_nodes[n].name, name, FS_NAME_MAX);
    g_root = insert_node(g_root, n);
    fs_persist_sync();
    return 0;
}

int fs_write(const char *name, const char *data, int len) {
    if (!name || !data || len < 0) {
        return -1;
    }
    if (len > FS_DATA_MAX) {
        len = FS_DATA_MAX;
    }
    int n = find_node(g_root, name);
    if (n < 0) {
        int rc = fs_create(name);
        if (rc < 0) {
            return rc;
        }
        n = find_node(g_root, name);
        if (n < 0) {
            return -2;
        }
    }
    for (int i = 0; i < len; i++) {
        g_nodes[n].data[i] = (uint8_t)data[i];
    }
    g_nodes[n].size = len;
    fs_persist_sync();
    return len;
}

int fs_read(const char *name, char *out, int max) {
    if (!name || !out || max <= 0) {
        return -1;
    }
    int n = find_node(g_root, name);
    if (n < 0) {
        return -2;
    }
    int len = g_nodes[n].size;
    if (len > max) {
        len = max;
    }
    for (int i = 0; i < len; i++) {
        out[i] = (char)g_nodes[n].data[i];
    }
    return len;
}

int fs_read_at(const char *name, char *out, int max, int offset) {
    if (!name || !out || max <= 0 || offset < 0) {
        return -1;
    }
    int n = find_node(g_root, name);
    if (n < 0) {
        return -2;
    }
    int size = g_nodes[n].size;
    if (offset >= size) {
        return 0;
    }
    int len = size - offset;
    if (len > max) {
        len = max;
    }
    for (int i = 0; i < len; i++) {
        out[i] = (char)g_nodes[n].data[offset + i];
    }
    return len;
}

int fs_size(const char *name) {
    if (!name) {
        return -1;
    }
    int n = find_node(g_root, name);
    if (n < 0) {
        return -2;
    }
    return g_nodes[n].size;
}

static int list_inorder(int node, char *out, int max, int *pos) {
    if (node < 0) {
        return 0;
    }
    list_inorder(g_nodes[node].left, out, max, pos);
    const char *name = g_nodes[node].name;
    for (int i = 0; name[i] && *pos < max; i++) {
        out[(*pos)++] = name[i];
    }
    if (*pos < max) {
        out[(*pos)++] = '\n';
    }
    list_inorder(g_nodes[node].right, out, max, pos);
    return 0;
}

int fs_list(char *out, int max) {
    if (!out || max <= 0) {
        return -1;
    }
    int pos = 0;
    list_inorder(g_root, out, max, &pos);
    if (pos < max) {
        out[pos] = 0;
    }
    return pos;
}
