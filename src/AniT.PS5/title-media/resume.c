#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "movie.h"
#include "bridge.h"

extern int sceKernelOpen(const char *, int, int);
extern int sceKernelClose(int);
extern int64_t sceKernelRead(int, void *, size_t);
extern int64_t sceKernelWrite(int, const void *, size_t);
extern int sceKernelMkdir(const char *, int);
extern int sceKernelRename(const char *, const char *);
extern int sceKernelUnlink(const char *);

static char path[128];

const char *resume_open(int user_id, const char *source)
{
    uint64_t id;
    path[0] = 0;
    int64_t linked_position;
    if (!movie_identity(&id)) {
        bridge_attach(NULL, 0, &linked_position);
        return NULL;
    }
    int linked = bridge_attach(source, id, &linked_position);
    snprintf(path, sizeof path, "/data/AniT/resume-%08x-%016llx.json",
             (unsigned)user_id, (unsigned long long)id);
    if (linked) return linked_position ? movie_seek_to(linked_position) : NULL;
    int fd = sceKernelOpen(path, O_RDONLY, 0);
    if (fd < 0) return NULL;
    char json[96] = {0};
    int64_t n = sceKernelRead(fd, json, sizeof json - 1);
    sceKernelClose(fd);
    long long ms = 0;
    if (n <= 0 || sscanf(json, "{\"position_ms\":%lld}", &ms) != 1 || ms <= 0 ||
        ms > 604800000) return NULL;
    return movie_seek_to(ms);
}

int resume_save(void)
{
    if (!path[0]) return 1;
    char tmp[144], json[80];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int n = snprintf(json, sizeof json, "{\"position_ms\":%lld}\n", (long long)movie_position());
    sceKernelMkdir("/data/AniT", 0755);
    int fd = sceKernelOpen(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return 0;
    int ok = sceKernelWrite(fd, json, n) == n;
    if (sceKernelClose(fd) < 0) ok = 0;
    if (ok && sceKernelRename(tmp, path) >= 0) return 1;
    sceKernelUnlink(tmp);
    return 0;
}

void resume_finished(void)
{
    if (path[0]) sceKernelUnlink(path);
    path[0] = 0;
}
