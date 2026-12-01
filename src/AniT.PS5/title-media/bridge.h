#ifndef ANIT_BRIDGE_H
#define ANIT_BRIDGE_H
#include <stdint.h>

enum { BRIDGE_WEEK_MS = 604800000 };
int bridge_hex(const char *text, unsigned length);
int bridge_seed(const char *video, const char *episode, const char *profile,
                uint64_t identity, int64_t position);
int bridge_get(const char *video, uint64_t identity, char *result, unsigned capacity);
int bridge_attach(const char *video, uint64_t identity, int64_t *position);
int bridge_is_linked(void);
int bridge_checkpoint(int64_t position, int finished);
#endif
