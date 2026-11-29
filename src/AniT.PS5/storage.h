#ifndef ANIT_PS5_STORAGE_H
#define ANIT_PS5_STORAGE_H
#include <limits.h>

typedef enum {
    STORAGE_UNTESTED,
    STORAGE_INACCESSIBLE,
    STORAGE_NO_READABLE_EPISODE,
    STORAGE_READABLE_EPISODE
} StorageResult;

StorageResult probe_usb_storage(char episode[PATH_MAX]);
StorageResult probe_internal_storage(char episode[PATH_MAX]);

#endif
