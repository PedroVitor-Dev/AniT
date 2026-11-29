#ifndef ANIT_PS5_STORAGE_H
#define ANIT_PS5_STORAGE_H

typedef enum {
    STORAGE_UNTESTED,
    STORAGE_INACCESSIBLE,
    STORAGE_NO_READABLE_EPISODE,
    STORAGE_READABLE_EPISODE
} StorageResult;

StorageResult probe_usb_storage(void);
StorageResult probe_internal_storage(void);

#endif
