#include "bridge.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

extern int sceKernelOpen(const char *, int, int);
extern int sceKernelClose(int);
extern int64_t sceKernelRead(int, void *, size_t);
extern int64_t sceKernelWrite(int, const void *, size_t);
extern int sceKernelRename(const char *, const char *);
extern int sceKernelUnlink(const char *);

typedef struct {
    char episode[33], profile[33];
    unsigned long long identity;
    long long position;
    unsigned state;
} Record;

static Record active;
static char active_path[120];

int bridge_hex(const char *text, unsigned length)
{
    return strlen(text) == length && strspn(text, "0123456789abcdef") == length;
}

static void sidecar(char *out, size_t capacity, const char *video)
{
    snprintf(out, capacity, "%s.anit", video);
}

static int read_record(const char *path, uint64_t identity, Record *record)
{
    int fd = sceKernelOpen(path, O_RDONLY, 0);
    if (fd < 0) return 0;
    char data[128] = {0};
    int64_t count = sceKernelRead(fd, data, sizeof data - 1);
    sceKernelClose(fd);
    return count > 0 &&
        sscanf(data, "%32s %32s %llx %lld %u", record->episode, record->profile,
               &record->identity, &record->position, &record->state) == 5 &&
        bridge_hex(record->episode, 32) && bridge_hex(record->profile, 32) &&
        record->identity == identity && record->position >= 0 &&
        record->position <= BRIDGE_WEEK_MS && record->state <= 2;
}

static int write_record(const char *path, const Record *record)
{
    char staging[128], data[128];
    snprintf(staging, sizeof staging, "%s.tmp", path);
    int bytes = snprintf(data, sizeof data, "%s %s %016llx %lld %u\n", record->episode,
                         record->profile, record->identity, record->position, record->state);
    int fd = sceKernelOpen(staging, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return 0;
    int ok = sceKernelWrite(fd, data, bytes) == bytes;
    if (sceKernelClose(fd) < 0) ok = 0;
    if (ok && sceKernelRename(staging, path) >= 0) return 1;
    sceKernelUnlink(staging);
    return 0;
}

int bridge_seed(const char *video, const char *episode, const char *profile,
                uint64_t identity, int64_t position)
{
    char path[120];
    sidecar(path, sizeof path, video);
    if (!episode[0]) {
        int fd = sceKernelOpen(path, O_RDONLY, 0);
        if (fd < 0) return 1;
        sceKernelClose(fd);
        return sceKernelUnlink(path) >= 0;
    }
    Record record = {.identity = identity, .position = position};
    memcpy(record.episode, episode, sizeof record.episode);
    memcpy(record.profile, profile, sizeof record.profile);
    return write_record(path, &record);
}

int bridge_get(const char *video, uint64_t identity, char *result, unsigned capacity)
{
    char path[120];
    Record record;
    sidecar(path, sizeof path, video);
    if (!read_record(path, identity, &record) || record.state == 0) return 0;
    int n = snprintf(result, capacity, "%s %s %lld %u\n", record.episode,
                     record.profile, record.position, record.state);
    return n > 0 && (unsigned)n < capacity;
}

int bridge_attach(const char *video, uint64_t identity, int64_t *position)
{
    active_path[0] = 0;
    if (!video) return 0;
    char path[120];
    sidecar(path, sizeof path, video);
    if (!read_record(path, identity, &active)) return 0;
    strcpy(active_path, path);
    *position = active.state == 2 ? 0 : active.position;
    return 1;
}

int bridge_is_linked(void) { return active_path[0] != 0; }

int bridge_checkpoint(int64_t position, int finished)
{
    if (!active_path[0]) return 1;
    active.position = position;
    active.state = finished ? 2 : 1;
    return write_record(active_path, &active);
}
