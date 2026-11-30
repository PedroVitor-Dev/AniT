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
int64_t movie_position(void);
int movie_identity(uint64_t *id);
const char *movie_seek_to(int64_t target);
const char *movie_seek(int seconds);
void movie_close(void);
#endif
