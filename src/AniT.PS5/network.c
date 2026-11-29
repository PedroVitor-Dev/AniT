#include "network.h"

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

StorageResult find_network_episode(char episode[PATH_MAX])
{
    char url[PATH_MAX];
    if (!load_catalog_url(url)) {
        return STORAGE_INACCESSIBLE;
    }
    json_t *catalog = download_catalog(url);
    json_t *items = json_object_get(catalog, "episodes");
    if (!json_is_array(items)) {
        SDL_Log("AniT LAN catalog unavailable or invalid.");
        json_decref(catalog);
        return STORAGE_INACCESSIBLE;
    }

    // Media routes use the same access path and origin as the catalog URL.
    const char *access_path = strchr(url + 7, '/');
    const size_t base_length = strlen(url) - 8;
    const size_t path_length = base_length - (size_t)(access_path - url);
    const json_t *item = NULL;
    size_t index = 0;
    StorageResult result = STORAGE_NO_READABLE_EPISODE;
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
        SDL_Log("LAN %zu: %s", index + 1, name);
        if (result == STORAGE_NO_READABLE_EPISODE) {
            const int length = snprintf(episode, PATH_MAX, "%.*s/media/%s",
                (int)base_length, url, id);
            if (length > 0 && length < PATH_MAX) {
                result = STORAGE_READABLE_EPISODE;
            }
        }
    }
    json_decref(catalog);
    return result;
}
