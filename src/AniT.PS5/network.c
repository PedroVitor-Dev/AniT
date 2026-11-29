#include "network.h"
#include "player.h"
#include "progress.h"
#include "ui.h"

#include <SDL.h>
#include <stdbool.h>
#include <jansson.h>
#include <libavformat/avio.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool load_catalog_url(char url[PATH_MAX])
{
    FILE *config = fopen("/data/AniT/lan.txt", "r");
    if (!config) {
        SDL_Log("Configure /data/AniT/lan.txt with the AniT catalog URL.");
        return false;
    }
    const bool read_line = fgets(url, PATH_MAX, config) != NULL;
    const bool complete = read_line && (strchr(url, '\n') || feof(config));
    fclose(config);
    if (!complete) {
        return false;
    }
    url[strcspn(url, "\r\n")] = '\0';
    if (strncmp(url, "http://", 7) != 0) {
        return false;
    }
    const char *authority = url + 7;
    const size_t authority_length = strspn(authority, "0123456789.:");
    const char *path = authority + authority_length;
    return authority_length > 0 && *path == '/' &&
        strspn(path + 1, "0123456789abcdef") == 48 &&
        strcmp(path + 49, "/catalog") == 0;
}

static json_t *download_catalog(const char *url)
{
    const size_t limit = 2 * 1024 * 1024;
    char *body = malloc(limit);
    if (!body) {
        return NULL;
    }
    AVIOContext *input = NULL;
    AVDictionary *options = NULL;
    int result = av_dict_set(&options, "protocol_whitelist", "http,tcp", 0);
    if (result >= 0) result = av_dict_set(&options, "rw_timeout", "5000000", 0);
    if (result >= 0) result = avio_open2(&input, url, AVIO_FLAG_READ, NULL, &options);
    av_dict_free(&options);
    size_t length = 0;
    if (result >= 0) {
        while (length < limit &&
               (result = avio_read_partial(input, (unsigned char *)body + length,
                                           (int)(limit - length))) > 0) {
            length += (size_t)result;
        }
        avio_closep(&input);
    }

    json_t *catalog = NULL;
    if (result == AVERROR_EOF && length < limit) {
        catalog = json_loadb(body, length, JSON_REJECT_DUPLICATES, NULL);
    }
    free(body);
    return catalog;
}

static json_t *list_episodes(json_t *catalog, const char *url)
{
    json_t *items = json_object_get(catalog, "episodes");
    if (!json_is_array(items)) {
        return NULL;
    }

    json_t *valid = json_array();
    if (!valid) {
        return NULL;
    }
    const char *access_path = strchr(url + 7, '/');
    const size_t base_length = strlen(url) - 8;
    const size_t path_length = base_length - (size_t)(access_path - url);
    json_t *item = NULL;
    size_t index = 0;
    json_array_foreach(items, index, item) {
        const char *name = json_string_value(json_object_get(item, "name"));
        const char *route = json_string_value(json_object_get(item, "url"));
        if (!name || !route || strncmp(route, access_path, path_length) != 0 ||
            strncmp(route + path_length, "/media/", 7) != 0) {
            continue;
        }
        const char *id = route + path_length + 7;
        if (!*id || id[strspn(id, "0123456789")] != '\0') {
            continue;
        }
        if (json_array_append(valid, item) < 0) {
            json_decref(valid);
            return NULL;
        }
    }
    return valid;
}

static bool draw_network(SDL_Window *window, TTF_Font *font, json_t *items, size_t selected)
{
    SDL_Surface *screen = SDL_GetWindowSurface(window);
    if (!screen) return false;
    const SDL_Color white = {245, 249, 253, 255};
    const SDL_Color muted = {191, 207, 224, 255};
    const int margin = screen->w / 14;
    const int width = screen->w - margin * 2;
    const int row = screen->h / 12;
    SDL_FillRect(screen, NULL, SDL_MapRGB(screen->format, 15, 22, 35));
    ui_draw_text(screen, font, "Rede local", margin, row, width, white);

    const size_t count = json_array_size(items);
    if (!count) {
        ui_draw_text(screen, font, "Nenhum episódio disponível.", margin, row * 3, width, muted);
    }
    const size_t first = selected / 7 * 7;
    for (size_t index = first; index < count && index - first < 7; ++index) {
        const int y = row * (3 + (int)(index - first));
        if (index == selected) {
            SDL_Rect focus = {margin, y, width, row};
            SDL_FillRect(screen, &focus, SDL_MapRGB(screen->format, 27, 91, 145));
        }
        const char *name = json_string_value(json_object_get(json_array_get(items, index), "name"));
        const bool resumable = progress_position(true, name) > 0;
        const int status_width = resumable ? screen->w / 7 : 0;
        ui_draw_text(screen, font, name, margin + row / 5, y + row / 8, width - row / 2 - status_width, white);
        if (resumable) {
            ui_draw_text(screen, font, "Continuar", margin + width - status_width,
                         y + row / 8, status_width, muted);
        }
    }
    ui_draw_text(screen, font, "↑ ↓  Mover     X  Reproduzir     Círculo  Voltar",
                 margin, 11 * row, width, muted);
    return SDL_UpdateWindowSurface(window) == 0;
}

StorageResult browse_network_library(SDL_Window *window, SDL_JoystickID controller, bool *running)
{
    char url[PATH_MAX];
    if (!load_catalog_url(url)) {
        return STORAGE_INACCESSIBLE;
    }
    json_t *catalog = download_catalog(url);
    json_t *items = list_episodes(catalog, url);
    json_decref(catalog);
    if (!items) {
        SDL_Log("AniT LAN catalog unavailable or invalid.");
        return STORAGE_INACCESSIBLE;
    }
    SDL_Surface *screen = SDL_GetWindowSurface(window);
    TTF_Font *font = ui_open_font(screen ? SDL_max(16, screen->h / 32) : 23);
    if (!font) {
        json_decref(items);
        return STORAGE_INACCESSIBLE;
    }

    const size_t count = json_array_size(items);
    size_t selected = 0;
    bool browsing = true;
    while (browsing && *running && draw_network(window, font, items, selected)) {
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) break;
        if (event.type == SDL_QUIT) {
            *running = false;
        } else if (event.type == SDL_CONTROLLERDEVICEREMOVED && event.cdevice.which == controller) {
            browsing = false;
        } else if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.which == controller) {
            switch (event.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_DPAD_UP:
                if (selected > 0) --selected;
                break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                if (selected + 1 < count) ++selected;
                break;
            case SDL_CONTROLLER_BUTTON_A:
                if (count) {
                    const int origin_length = (int)(strchr(url + 7, '/') - url);
                    for (;;) {
                        const json_t *item = json_array_get(items, selected);
                        const char *route = json_string_value(json_object_get(item, "url"));
                        const char *name = json_string_value(json_object_get(item, "name"));
                        char episode[PATH_MAX];
                        const int length = snprintf(episode, sizeof episode, "%.*s%s", origin_length, url, route);
                        if (length <= 0 || (size_t)length >= sizeof episode) {
                            break;
                        }
                        const PlaybackResult action = play_video(window, controller, episode, name);
                        *running = action != PLAYBACK_QUIT;
                        if (action != PLAYBACK_NEXT || selected + 1 >= count) {
                            break;
                        }
                        ++selected;
                    }
                    SDL_GameController *pad = SDL_GameControllerFromInstanceID(controller);
                    browsing = pad && SDL_GameControllerGetAttached(pad);
                }
                break;
            case SDL_CONTROLLER_BUTTON_B:
                browsing = false;
                break;
            }
        }
    }
    TTF_CloseFont(font);
    json_decref(items);
    return count ? STORAGE_READABLE_EPISODE : STORAGE_NO_READABLE_EPISODE;
}
