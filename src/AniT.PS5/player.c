#include "player.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/mathematics.h>
#include <libswscale/swscale.h>

typedef struct {
    bool playing;
    bool paused;
    bool quit;
    Uint64 paused_at;
    Uint64 clock_start;
} PlaybackControls;

static bool wait_for_frame(PlaybackControls *controls, SDL_JoystickID controller, Uint64 offset)
{
    while (controls->playing) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                controls->quit = true;
                controls->playing = false;
            } else if (event.type == SDL_CONTROLLERDEVICEREMOVED &&
                       event.cdevice.which == controller) {
                controls->playing = false;
            } else if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.which == controller) {
                if (event.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                    controls->playing = false;
                } else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
                    const Uint64 now = SDL_GetTicks64();
                    if (controls->paused) {
                        controls->clock_start += now - controls->paused_at;
                    } else {
                        controls->paused_at = now;
                    }
                    controls->paused = !controls->paused;
                }
            }
        }
        if (!controls->paused && SDL_GetTicks64() >= controls->clock_start + offset) {
            break;
        }
        if (controls->playing) {
            SDL_Delay(5);
        }
    }
    return controls->playing;
}

static int next_frame(AVFormatContext *media, AVCodecContext *decoder, int stream,
                      AVPacket *packet, AVFrame *frame)
{
    for (;;) {
        int result = avcodec_receive_frame(decoder, frame);
        if (result != AVERROR(EAGAIN)) {
            return result;
        }

        while ((result = av_read_frame(media, packet)) >= 0 && packet->stream_index != stream) {
            av_packet_unref(packet);
        }
        if (result == AVERROR_EOF) {
            result = avcodec_send_packet(decoder, NULL);
        } else if (result >= 0) {
            result = avcodec_send_packet(decoder, packet);
            av_packet_unref(packet);
        }
        if (result < 0) {
            return result;
        }
    }
}

static int draw_frame(SDL_Window *window, SDL_Surface **image, struct SwsContext **scaler,
                      const AVFrame *frame, AVRational aspect)
{
    SDL_Surface *screen = SDL_GetWindowSurface(window);
    if (!screen || frame->width <= 0 || frame->height <= 0) {
        return -1;
    }

    double ratio = (double)frame->width / frame->height;
    if (aspect.num > 0 && aspect.den > 0) {
        ratio *= av_q2d(aspect);
    }
    SDL_Rect area = { 0, 0, screen->w, screen->h };
    if (ratio > (double)screen->w / screen->h) {
        area.h = SDL_max(1, (int)(screen->w / ratio));
        area.y = (screen->h - area.h) / 2;
    } else {
        area.w = SDL_max(1, (int)(screen->h * ratio));
        area.x = (screen->w - area.w) / 2;
    }
    if (!*image || (*image)->w != area.w || (*image)->h != area.h) {
        SDL_FreeSurface(*image);
        *image = SDL_CreateRGBSurfaceWithFormat(0, area.w, area.h, 32, SDL_PIXELFORMAT_RGBA32);
        if (!*image || SDL_SetSurfaceBlendMode(*image, SDL_BLENDMODE_NONE) < 0) {
            return -1;
        }
    }

    *scaler = sws_getCachedContext(*scaler, frame->width, frame->height, frame->format,
        area.w, area.h, AV_PIX_FMT_RGBA, SWS_BILINEAR, NULL, NULL, NULL);
    if (!*scaler || SDL_LockSurface(*image) < 0) {
        return -1;
    }
    uint8_t *pixels[4] = { (*image)->pixels };
    int pitches[4] = { (*image)->pitch };
    const int lines = sws_scale(*scaler, (const uint8_t *const *)frame->data, frame->linesize,
                               0, frame->height, pixels, pitches);
    SDL_UnlockSurface(*image);
    if (lines != area.h || SDL_FillRect(screen, NULL, 0) < 0 ||
        SDL_BlitSurface(*image, NULL, screen, &area) < 0) {
        return -1;
    }
    return SDL_UpdateWindowSurface(window);
}

bool play_video(SDL_Window *window, SDL_JoystickID controller, const char *path)
{
    AVFormatContext *media = NULL;
    AVCodecContext *decoder = NULL;
    AVPacket *packet = NULL;
    AVFrame *frame = NULL;
    SDL_Surface *image = NULL;
    struct SwsContext *scaler = NULL;
    AVDictionary *options = NULL;
    const AVCodec *codec = NULL;
    PlaybackControls controls = { .playing = true };

    int result = av_dict_set(&options, "protocol_whitelist", "file", 0);
    if (result < 0) goto cleanup;
    result = avformat_open_input(&media, path, NULL, &options);
    if (result < 0) goto cleanup;
    result = avformat_find_stream_info(media, NULL);
    if (result < 0) goto cleanup;
    const int stream = av_find_best_stream(media, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (stream < 0) {
        result = stream;
        goto cleanup;
    }

    AVStream *video = media->streams[stream];
    decoder = avcodec_alloc_context3(codec);
    packet = av_packet_alloc();
    frame = av_frame_alloc();
    if (!decoder || !packet || !frame) {
        result = AVERROR(ENOMEM);
        goto cleanup;
    }
    result = avcodec_parameters_to_context(decoder, video->codecpar);
    if (result < 0) goto cleanup;
    result = avcodec_open2(decoder, codec, NULL);
    if (result < 0) goto cleanup;

    const AVRational rate = av_guess_frame_rate(media, video, NULL);
    const int64_t frame_ms = rate.num > 0 && rate.den > 0
        ? av_rescale_q(1, av_inv_q(rate), (AVRational){1, 1000}) : 42;
    int64_t first_pts = AV_NOPTS_VALUE;
    int64_t offset = 0;
    controls.clock_start = SDL_GetTicks64();

    while (wait_for_frame(&controls, controller, 0) &&
           (result = next_frame(media, decoder, stream, packet, frame)) >= 0) {
        if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
            if (first_pts == AV_NOPTS_VALUE) first_pts = frame->best_effort_timestamp;
            offset = av_rescale_q(frame->best_effort_timestamp, video->time_base,
                                  (AVRational){1, 1000}) -
                av_rescale_q(first_pts, video->time_base, (AVRational){1, 1000});
        }
        if (!wait_for_frame(&controls, controller, (Uint64)SDL_max(offset, 0))) {
            break;
        }
        if (draw_frame(window, &image, &scaler, frame,
                       av_guess_sample_aspect_ratio(media, video, frame)) < 0) {
            SDL_Log("Video output failed: %s", SDL_GetError());
            break;
        }
        offset += frame_ms;
    }

cleanup:
    if (result < 0 && result != AVERROR_EOF) {
        char message[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(result, message, sizeof message);
        SDL_Log("Video playback failed: %s", message);
    }
    sws_freeContext(scaler);
    SDL_FreeSurface(image);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&decoder);
    avformat_close_input(&media);
    av_dict_free(&options);
    return !controls.quit;
}
