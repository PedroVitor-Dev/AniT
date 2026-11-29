#ifndef ANIT_PS5_STORAGE_H
#define ANIT_PS5_STORAGE_H
#include <limits.h>
#include <stdbool.h>

typedef enum {
    STORAGE_UNTESTED,
    STORAGE_INACCESSIBLE,
    STORAGE_NO_READABLE_EPISODE,
    STORAGE_READABLE_EPISODE
} StorageResult;

bool is_video(const char *name);

#endif
