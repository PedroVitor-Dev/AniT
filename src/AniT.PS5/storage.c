#define _POSIX_C_SOURCE 200809L

#include "storage.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static int is_video(const char *name)
{
    static const char *const extensions[] = {
        ".mkv", ".mp4", ".avi", ".mov", ".webm", ".m4v", ".wmv"
    };
    const char *extension = strrchr(name, '.');
    if (!extension) {
        return 0;
    }

    for (size_t index = 0; index < sizeof extensions / sizeof extensions[0]; ++index) {
        if (strcasecmp(extension, extensions[index]) == 0) {
            return 1;
        }
    }
    return 0;
}

static int read_episode_sample(int directory, const char *name)
{
    int file = openat(directory, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (file < 0) {
        return 0;
    }

    struct stat info;
    unsigned char sample;
    const int readable = fstat(file, &info) == 0 && S_ISREG(info.st_mode) &&
        read(file, &sample, sizeof sample) == 1;
    close(file);
    return readable;
}

static StorageResult probe_folder(const char *path, char episode[PATH_MAX])
{
    DIR *directory = opendir(path);
    if (!directory) {
        const int error = errno;
        fprintf(stderr, "%s: %s\n", path, strerror(error));
        return STORAGE_INACCESSIBLE;
    }

    const int directory_fd = dirfd(directory);
    StorageResult result = STORAGE_NO_READABLE_EPISODE;
    for (;;) {
        errno = 0;
        const struct dirent *entry = readdir(directory);
        if (!entry) {
            if (errno != 0) {
                const int error = errno;
                fprintf(stderr, "%s: %s\n", path, strerror(error));
                result = STORAGE_INACCESSIBLE;
            } else {
                fprintf(stderr, "%s: no readable episode\n", path);
            }
            break;
        }
        if (is_video(entry->d_name) && read_episode_sample(directory_fd, entry->d_name)) {
            const int length = snprintf(episode, PATH_MAX, "%s/%s", path, entry->d_name);
            if (length < 0 || length >= PATH_MAX) {
                continue;
            }
            fprintf(stderr, "%s: read OK\n", episode);
            result = STORAGE_READABLE_EPISODE;
            break;
        }
    }

    closedir(directory);
    return result;
}

StorageResult probe_usb_storage(char episode[PATH_MAX])
{
    static const char *const folders[] = {
        "/mnt/usb0/AniT", "/mnt/usb1/AniT", "/mnt/usb2/AniT", "/mnt/usb3/AniT"
    };
    StorageResult best_result = STORAGE_INACCESSIBLE;
    for (size_t index = 0; index < sizeof folders / sizeof folders[0]; ++index) {
        const StorageResult result = probe_folder(folders[index], episode);
        if (result == STORAGE_READABLE_EPISODE) {
            return result;
        }
        if (result == STORAGE_NO_READABLE_EPISODE) {
            best_result = result;
        }
    }
    return best_result;
}

StorageResult probe_internal_storage(char episode[PATH_MAX])
{
    return probe_folder("/data/AniT/episodes", episode);
}
