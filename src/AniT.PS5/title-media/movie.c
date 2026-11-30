#include "movie.h"
#include "lan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MINIMP4_IMPLEMENTATION
#include "minimp4.h"
#include "h264bsd_decoder.h"

enum { MAX_WIDTH = 1280, MAX_HEIGHT = 720, CACHE_SIZE = 131072 };
static MP4D_demux_t mp4;
static storage_t decoder;
static int initialized, parsed, remote;
static unsigned track, sample;
static int64_t position_ms, seek_ms;
static int64_t size, cache_at;
static size_t cached;
static unsigned char cache[CACHE_SIZE], packet[2 * 1024 * 1024];
static uint32_t rgb[MAX_WIDTH * MAX_HEIGHT];

#ifdef ANIT_PS5
extern int sceKernelOpen(const char *, int, int);
extern int sceKernelClose(int);
extern int64_t sceKernelRead(int, void *, size_t);
extern int64_t sceKernelLseek(int, int64_t, int);
static int fd = -1;
static int open_file(const char *path) { fd = sceKernelOpen(path, 0, 0); return fd >= 0; }
static int64_t seek_file(int64_t off, int origin) { return sceKernelLseek(fd, off, origin); }
static int64_t read_file(void *dst, size_t n) { return sceKernelRead(fd, dst, n); }
static void close_file(void) { if (fd >= 0) sceKernelClose(fd); fd = -1; }
#else
static FILE *fp;
static int open_file(const char *path) { fp = fopen(path, "rb"); return fp != NULL; }
static int64_t seek_file(int64_t off, int origin) {
    return _fseeki64(fp, off, origin) ? -1 : _ftelli64(fp);
}
static int64_t read_file(void *dst, size_t n) { return fread(dst, 1, n, fp); }
static void close_file(void) { if (fp) fclose(fp); fp = NULL; }
#endif

static int read_at(int64_t off, void *dst, size_t n, void *unused)
{
    (void)unused;
    if (off < 0 || off > size || n > (uint64_t)(size - off)) return 1;
    if (off >= cache_at && off - cache_at <= (int64_t)cached &&
        n <= cached - (size_t)(off - cache_at)) {
        memcpy(dst, cache + (off - cache_at), n);
        return 0;
    }
    if (remote) {
        if (n >= CACHE_SIZE) return !lan_read(off, dst, n);
        size_t refill = size - off < CACHE_SIZE ? (size_t)(size - off) : CACHE_SIZE;
        cached = 0;
        if (!lan_read(off, cache, refill)) return 1;
        cache_at = off;
        cached = refill;
        memcpy(dst, cache, n);
        return 0;
    }
    if (seek_file(off, SEEK_SET) != off) return 1;
    if (n >= CACHE_SIZE) return read_file(dst, n) != (int64_t)n;
    int64_t count = read_file(cache, CACHE_SIZE);
    cached = count > 0 ? (size_t)count : 0;
    cache_at = off;
    if (cached < n) return 1;
    memcpy(dst, cache, n);
    return 0;
}

void movie_close(void)
{
    if (initialized) h264bsdShutdown(&decoder);
    if (parsed) MP4D_close(&mp4);
    close_file();
    position_ms = seek_ms = 0;
    initialized = parsed = remote = 0;
    cached = sample = cache_at = 0;
}

static int feed(unsigned char *nal, unsigned bytes)
{
    while (bytes) {
        u32 used = 0;
        u32 result = h264bsdDecode(&decoder, nal, bytes, sample, &used);
        if (result >= H264BSD_ERROR || used > bytes ||
            (!used && result != H264BSD_HDRS_RDY && result != H264BSD_PIC_RDY)) return 0;
        if (result == H264BSD_HDRS_RDY &&
            (h264bsdPicWidth(&decoder) > MAX_WIDTH / 16 ||
             h264bsdPicHeight(&decoder) > MAX_HEIGHT / 16)) return 0;
        nal += used;
        bytes -= used;
    }
    return 1;
}

static const char *reset_decoder(void)
{
    if (initialized) h264bsdShutdown(&decoder);
    initialized = 0;
    if (h264bsdInit(&decoder, 1)) return "Memoria insuficiente para o video.";
    initialized = 1;
    for (int kind = 0; kind < 2; ++kind) {
        for (int index = 0; ; ++index) {
            int n = 0;
            const void *data = kind ? MP4D_read_pps(&mp4, track, index, &n) :
                                      MP4D_read_sps(&mp4, track, index, &n);
            if (!data) {
                if (!index) return "Parametros H.264 ausentes.";
                break;
            }
            if (n <= 0 || (size_t)n > sizeof packet) return "Parametros H.264 invalidos.";
            memcpy(packet, data, n);
            if (!feed(packet, n)) return "Perfil H.264 incompativel.";
        }
    }
    return NULL;
}

const char movie_unavailable[] = "Arquivo indisponivel.";

const char *movie_open(const char *path)
{
    movie_close();
    remote = path == NULL;
    if (remote) {
        const char *error = lan_open(&size);
        if (error) return error;
    } else if (!open_file(path)) return movie_unavailable;
    if (!remote) size = seek_file(0, SEEK_END);
    if (size <= 0 || !MP4D_open(&mp4, read_at, NULL, size)) return "MP4 invalido.";
    parsed = 1;
    for (track = 0; track < mp4.track_count; ++track)
        if (mp4.track[track].object_type_indication == MP4_OBJECT_TYPE_AVC) break;
    if (track == mp4.track_count) return "MP4 sem video H.264.";
    MP4D_track_t *t = &mp4.track[track];
    if (t->CodecDescription.avc1.AVCProfileIndication != 66 ||
        t->SampleDescription.video.width > MAX_WIDTH || t->SampleDescription.video.height > MAX_HEIGHT)
        return "Use H.264 Baseline ate 1280x720.";
    if (!t->sample_count || !t->timescale) return "Faixa de video vazia.";
    return reset_decoder();
}

int64_t movie_position(void) { return position_ms; }

int movie_identity(uint64_t *id)
{
    unsigned char block[1024];
    uint64_t hash = UINT64_C(14695981039346656037) ^ (uint64_t)size;
    size_t n = size < (int64_t)sizeof block ? (size_t)size : sizeof block;
    int64_t offsets[] = {0, (size - (int64_t)n) / 2, size - (int64_t)n};
    for (int part = 0; part < 3; ++part) {
        if (read_at(offsets[part], block, n, NULL)) return 0;
        for (size_t i = 0; i < n; ++i) hash = (hash ^ block[i]) * UINT64_C(1099511628211);
    }
    *id = hash;
    return 1;
}

const char *movie_seek(int seconds)
{
    return movie_seek_to(position_ms + (int64_t)seconds * 1000);
}

const char *movie_seek_to(int64_t target)
{
    MP4D_track_t *t = &mp4.track[track];
    if (t->timestamp_count < t->sample_count || !t->timestamp) return "Timeline indisponivel.";

    if (target < 0) target = 0;
    unsigned lo = 0, hi = t->sample_count;
    uint64_t units = (uint64_t)target * t->timescale / 1000;
    while (lo + 1 < hi) {
        unsigned mid = lo + (hi-lo)/2;
        if (t->timestamp[mid] > units) hi = mid;
        else lo = mid;
    }
    sample = MP4D_nearest_sync_frame(&mp4, track, lo);
    seek_ms = (int64_t)t->timestamp[lo] * 1000 / t->timescale;
    position_ms = seek_ms;
    return reset_decoder();
}

const char *movie_next(MovieFrame *frame, int *finished)
{
    MP4D_track_t *t = &mp4.track[track];
    *finished = 0;
    frame->pixels = NULL;
    if (sample >= t->sample_count) { *finished = 1; return NULL; }
    unsigned n, dts, pts, duration;
    int sync;
    int64_t off = MP4D_frame_offset(&mp4, track, sample++, &n, &dts, &pts, &duration, &sync);
    if (!n || n > sizeof packet || read_at(off, packet, n, NULL)) return "Falha ao ler quadro MP4.";
    unsigned prefix = 1 + t->CodecDescription.avc1.lengthSizeMinusOne;
    for (unsigned pos = 0; pos < n;) {
        if (n - pos < prefix) return "Quadro MP4 incompleto.";
        unsigned len = 0;
        for (unsigned j = 0; j < prefix; ++j) len = (len << 8) | packet[pos++];
        if (!len || len > n - pos || !feed(packet + pos, len)) return "Falha ao decodificar H.264.";
        pos += len;
    }
    u32 id, key, errors, crop;
    u8 *yuv = h264bsdNextOutputPicture(&decoder, &id, &key, &errors);
    if (!yuv) return NULL;
    int64_t stamp = (int64_t)pts * 1000 / t->timescale;
    if (stamp < seek_ms) return NULL;
    position_ms = stamp;
    seek_ms = 0;
    unsigned w = h264bsdPicWidth(&decoder) * 16, h = h264bsdPicHeight(&decoder) * 16;
    if (!w || !h || w > MAX_WIDTH || h > MAX_HEIGHT) return "Resolucao incompativel.";
    h264bsdCroppingParams(&decoder, &crop, &frame->x, &frame->width, &frame->y, &frame->height);
    if (!crop) { frame->width = w; frame->height = h; }
    if (frame->x >= w || frame->y >= h || !frame->width || frame->width > w-frame->x ||
        !frame->height || frame->height > h-frame->y) return "Recorte H.264 invalido.";
    h264bsdConvertToRGBA(w, h, yuv, rgb);
    frame->stride = w;
    frame->pixels = rgb;
    frame->duration_ms = (unsigned)((uint64_t)duration * 1000 / t->timescale);
    if (!frame->duration_ms) frame->duration_ms = 1;
    return NULL;
}
