#ifndef ANIT_MOVIE_H
#define ANIT_MOVIE_H
#include <stdint.h>
typedef struct {
    uint32_t *pixels;
    unsigned stride, x, y, width, height, duration_ms;
} MovieFrame;
extern const char movie_unavailable[];
const char *movie_open(const char *path);
const char *movie_next(MovieFrame *frame, int *finished);
void movie_close(void);
#endif
