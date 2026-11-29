#include "storage.h"
#include <string.h>
#include <strings.h>

bool is_video(const char *name)
{
    static const char *const extensions[] = {
        ".mkv", ".mp4", ".avi", ".mov", ".webm", ".m4v", ".wmv"
    };
    const char *extension = strrchr(name, '.');
    if (!extension) {
        return false;
    }

    for (size_t index = 0; index < sizeof extensions / sizeof extensions[0]; ++index) {
        if (strcasecmp(extension, extensions[index]) == 0) {
            return true;
        }
    }
    return false;
}
