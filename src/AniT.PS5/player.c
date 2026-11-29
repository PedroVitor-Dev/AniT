#include "player.h"
#include "progress.h"
#include "ui.h"

#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/mathematics.h>
#include <libswscale/swscale.h>

typedef struct {
    bool playing;
    bool paused;
    PlaybackResult action;
    int seek_seconds;
    Uint64 seek_requested_at;
    Uint64 paused_at;
    Uint64 clock_start;
    SDL_Window *window;
    TTF_Font *font;
} PlaybackControls;

static void show_pause_controls(const PlaybackControls *controls)
{
    SDL_Surface *screen = SDL_GetWindowSurface(controls->window);
    if (!screen || !controls->font) {
        return;
    }
    const int margin = screen->w / 14;
    SDL_Rect panel = {margin, screen->h * 4 / 5, screen->w - margin * 2, screen->h / 9};
    SDL_FillRect(screen, &panel, SDL_MapRGB(screen->format, 15, 22, 35));
    ui_draw_text(screen, controls->font, "Pausado    X Retomar    ← →  10 s    R1 Próximo    Círculo Voltar",
        panel.x + margin / 4, panel.y + panel.h / 4, panel.w - margin / 2,
        (SDL_Color){245, 249, 253, 255});
    SDL_UpdateWindowSurface(controls->window);
}

static bool wait_for_frame(PlaybackControls *controls, SDL_JoystickID controller, Uint64 offset)
{
    while (controls->playing) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                controls->action = PLAYBACK_QUIT;
                controls->playing = false;
            } else if (event.type == SDL_CONTROLLERDEVICEREMOVED &&
                       event.cdevice.which == controller) {
                controls->playing = false;
            } else if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.which == controller) {
                if (event.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                    controls->playing = false;
                } else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
                    controls->action = PLAYBACK_NEXT;
                    controls->playing = false;
                } else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
                    const Uint64 now = SDL_GetTicks64();
                    if (controls->paused) {
                        controls->clock_start += now - controls->paused_at;
                    } else {
                        controls->paused_at = now;
                    }
                    controls->paused = !controls->paused;
                    if (controls->paused) {
                        show_pause_controls(controls);
                    }
                } else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT ||
                           event.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
                    controls->seek_seconds =
                        event.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT ? -10 : 10;
                    controls->seek_requested_at = SDL_GetTicks64();
                }
            }
        }
        if (controls->seek_seconds ||
            (!controls->paused && SDL_GetTicks64() >= controls->clock_start + offset)) {
            break;
        }
        if (controls->playing) {
            SDL_Delay(5);
        }
    }
    return controls->playing && !controls->seek_seconds;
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

PlaybackResult play_video(SDL_Window *window, SDL_JoystickID controller, const char *path,
                          const char *episode)
{
    AVFormatContext *media = NULL;
    AVCodecContext *decoder = NULL;
    AVPacket *packet = NULL;
    AVFrame *frame = NULL;
    SDL_Surface *image = NULL;
    struct SwsContext *scaler = NULL;
    AVDictionary *options = NULL;
    const AVCodec *codec = NULL;
    SDL_Surface *screen = SDL_GetWindowSurface(window);
    PlaybackControls controls = {
        .playing = true,
        .window = window,
        .font = ui_open_font(screen ? SDL_max(16, screen->h / 32) : 23)
    };

    const bool network = SDL_strncmp(path, "http://", 7) == 0;
    const Uint64 open_started = SDL_GetTicks64();
    Uint64 last_checkpoint = open_started;
    Uint64 seek_started = 0;
    bool first_frame = true;
    bool completed = false;
    int64_t position_ms = -1;
    const int64_t resume_ms = progress_position(network, episode);
    int64_t checkpoint_position = resume_ms;
    int result = av_dict_set(&options, "protocol_whitelist", network ? "http,tcp" : "file", 0);
    if (result >= 0 && network) {
        result = av_dict_set(&options, "rw_timeout", "5000000", 0);
    }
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
    int64_t segment_start = AV_NOPTS_VALUE;
    int64_t position = AV_NOPTS_VALUE;
    int64_t seek_target = AV_NOPTS_VALUE;
    int64_t offset = 0;
    controls.clock_start = SDL_GetTicks64();

    while (controls.playing) {
        if (controls.seek_seconds) {
            const int seconds = controls.seek_seconds;
            controls.seek_seconds = 0;
            if (position != AV_NOPTS_VALUE) {
                const int64_t delta = av_rescale_q(seconds, (AVRational){1, 1}, video->time_base);
                int64_t target = SDL_max(first_pts, position + delta);
                if (video->duration > 0) {
                    const int64_t margin = av_rescale_q(1, (AVRational){1, 1}, video->time_base);
                    target = SDL_min(target, first_pts + SDL_max(0, video->duration - margin));
                }
                const int seek_result = av_seek_frame(media, stream, target, AVSEEK_FLAG_BACKWARD);
                if (seek_result >= 0) {
                    avcodec_flush_buffers(decoder);
                    seek_started = controls.paused ? 0 : controls.seek_requested_at;
                    seek_target = target;
                    position = target;
                    segment_start = AV_NOPTS_VALUE;
                    offset = 0;
                    controls.clock_start = SDL_GetTicks64();
                    if (controls.paused) {
                        controls.paused_at = controls.clock_start;
                    }
                } else {
                    SDL_Log("Video seek failed (%d).", seek_result);
                }
            }
            continue;
        }
        if (!wait_for_frame(&controls, controller, 0)) {
            continue;
        }
        result = next_frame(media, decoder, stream, packet, frame);
        if (result < 0) {
            completed = result == AVERROR_EOF && seek_target == AV_NOPTS_VALUE && position_ms >= 0;
            break;
        }
        if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
            const int64_t pts = frame->best_effort_timestamp;
            if (first_pts == AV_NOPTS_VALUE) {
                first_pts = pts;
                if (resume_ms > 0) {
                    const int64_t delta = av_rescale_q(resume_ms, (AVRational){1, 1000}, video->time_base);
                    if ((video->duration <= 0 || delta < video->duration) && delta > 0 &&
                        av_seek_frame(media, stream, pts + delta, AVSEEK_FLAG_BACKWARD) >= 0) {
                        avcodec_flush_buffers(decoder);
                        seek_target = pts + delta;
                        controls.clock_start = SDL_GetTicks64();
                        continue;
                    }
                }
            }
            if (seek_target != AV_NOPTS_VALUE && pts < seek_target) {
                continue;
            }
            seek_target = AV_NOPTS_VALUE;
            if (segment_start == AV_NOPTS_VALUE) segment_start = pts;
            offset = av_rescale_q(pts - segment_start, video->time_base, (AVRational){1, 1000});
        }
        if (!wait_for_frame(&controls, controller, (Uint64)SDL_max(offset, 0))) {
            continue;
        }
        if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
            position = frame->best_effort_timestamp;
        }
        if (draw_frame(window, &image, &scaler, frame,
                       av_guess_sample_aspect_ratio(media, video, frame)) < 0) {
            SDL_Log("Video output failed: %s", SDL_GetError());
            break;
        }
        const Uint64 presented_at = SDL_GetTicks64();
        if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
            position_ms = av_rescale_q(position - first_pts, video->time_base, (AVRational){1, 1000});
            position_ms = SDL_max(0, position_ms);
            if (presented_at - last_checkpoint >= 15000) {
                if (progress_save(network, episode, position_ms)) {
                    checkpoint_position = position_ms;
                }
                last_checkpoint = presented_at;
            }
        }
        if (first_frame) {
            SDL_Log("Playback [%s] first frame: %llu ms", network ? "LAN" : "local",
                    (unsigned long long)(presented_at - open_started));
            first_frame = false;
        }
        if (seek_started != 0) {
            SDL_Log("Playback [%s] first frame after seek: %llu ms", network ? "LAN" : "local",
                    (unsigned long long)(presented_at - seek_started));
            seek_started = 0;
        }
        offset += frame_ms;
    }

cleanup:
    if (completed) {
        progress_save(network, episode, 0);
    } else if (position_ms >= 0 && position_ms != checkpoint_position) {
        progress_save(network, episode, position_ms);
    }
    if (controls.font) {
        TTF_CloseFont(controls.font);
    }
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
    return controls.action;
}
