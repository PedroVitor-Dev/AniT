#define _POSIX_C_SOURCE 200809L

#include "progress.h"

#include <SDL.h>
#include <jansson.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static const char progress_path[] = "/data/AniT/progress.json";
static json_t *saved;

static json_t *episodes(bool network)
{
    if (!saved) {
        saved = json_load_file(progress_path, JSON_REJECT_DUPLICATES, NULL);
        if (!json_is_object(saved)) {
            json_decref(saved);
            saved = json_object();
        }
    }
    const char *source = network ? "lan" : "local";
    json_t *items = json_object_get(saved, source);
    if (!json_is_object(items)) {
        if (json_object_set_new(saved, source, json_object()) < 0) {
            return NULL;
        }
        items = json_object_get(saved, source);
    }
    return items;
}

int64_t progress_position(bool network, const char *episode)
{
    const json_int_t position = json_integer_value(json_object_get(episodes(network), episode));
    return position > 0 ? position : 0;
}

static bool write_progress(void)
{
    if (mkdir("/data/AniT", 0755) < 0 && errno != EEXIST) {
        return false;
    }
    char temporary[] = "/data/AniT/progress.XXXXXX";
    const int fd = mkstemp(temporary);
    if (fd < 0) {
        return false;
    }

    FILE *file = fdopen(fd, "w");
    if (!file) {
        close(fd);
        unlink(temporary);
        return false;
    }
    const bool written = json_dumpf(saved, file, JSON_COMPACT) == 0 &&
        fflush(file) == 0 && fsync(fd) == 0;
    const bool closed = fclose(file) == 0;
    if (!written || !closed || rename(temporary, progress_path) != 0) {
        unlink(temporary);
        return false;
    }
    return true;
}

bool progress_save(bool network, const char *episode, int64_t position_ms)
{
    json_t *items = episodes(network);
    if (!items) {
        return false;
    }
    if (position_ms >= 1000) {
        if (json_object_set_new(items, episode, json_integer(position_ms)) < 0) {
            return false;
        }
    } else {
        json_object_del(items, episode);
    }
    if (!write_progress()) {
        SDL_Log("Could not save episode progress in /data/AniT.");
        return false;
    }
    return true;
}

void progress_close(void)
{
    json_decref(saved);
    saved = NULL;
}
