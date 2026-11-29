#ifndef ANIT_PS5_PROGRESS_H
#define ANIT_PS5_PROGRESS_H

#include <stdbool.h>
#include <stdint.h>

int64_t progress_position(bool network, const char *episode);
bool progress_save(bool network, const char *episode, int64_t position_ms);
void progress_close(void);

#endif
