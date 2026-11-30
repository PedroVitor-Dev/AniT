#ifndef ANIT_LAN_H
#define ANIT_LAN_H
#include <stdint.h>
#include <stddef.h>
const char *lan_open(int64_t *length);
int lan_read(int64_t offset, void *dst, size_t count);
#endif
