#define _XOPEN_SOURCE 700

#include "library.h"
#include "player.h"
#include "progress.h"
#include "ui.h"

#include <SDL_ttf.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    char *name;
    bool folder;
} Entry;

typedef struct {
    Entry *items;
    size_t count;
} Directory;

static const char *const usb_root = "/mnt";
static const char *const internal_root = "/data/AniT";

static bool usb_mount(const char *name)
{
    return strlen(name) == 4 && strncmp(name, "usb", 3) == 0 &&
        name[3] >= '0' && name[3] <= '3';
}

static void clear_directory(Directory *directory)
{
    for (size_t index = 0; index < directory->count; ++index) {
        free(directory->items[index].name);
    }
    free(directory->items);
    *directory = (Directory){0};
}

static int compare_entries(const void *left, const void *right)
{
    const Entry *a = left;
    const Entry *b = right;
    if (a->folder != b->folder) {
        return a->folder ? -1 : 1;
    }
    return strcasecmp(a->name, b->name);
}

static bool read_directory(const char *path, Directory *directory)
{
    clear_directory(directory);
    DIR *handle = opendir(path);
    if (!handle) {
        return false;
    }

    size_t capacity = 0;
    bool success = false;
    const bool mount_list = strcmp(path, usb_root) == 0;
    for (;;) {
        errno = 0;
        const struct dirent *item = readdir(handle);
        if (!item) {
            success = errno == 0;
            break;
        }
        if (item->d_name[0] == '.' || (mount_list && !usb_mount(item->d_name))) {
            continue;
        }

        struct stat info;
        if (fstatat(dirfd(handle), item->d_name, &info, AT_SYMLINK_NOFOLLOW) < 0) {
            continue;
        }
        const bool folder = S_ISDIR(info.st_mode);
        if (!folder && (mount_list || !S_ISREG(info.st_mode) || !is_video(item->d_name))) {
            continue;
        }

        if (directory->count == capacity) {
            if (capacity > SIZE_MAX / sizeof(Entry) / 2) {
                break;
            }
            capacity = capacity ? capacity * 2 : 32;
            Entry *entries = realloc(directory->items, capacity * sizeof *entries);
            if (!entries) {
                break;
            }
            directory->items = entries;
        }
        char *name = strdup(item->d_name);
        if (!name) {
            break;
        }
        directory->items[directory->count++] = (Entry){ name, folder };
    }
    closedir(handle);
    if (success && directory->count > 1) {
        qsort(directory->items, directory->count, sizeof(Entry), compare_entries);
    } else if (!success) {
        clear_directory(directory);
    }
    return success;
}

static const char *settings_path(bool usb)
{
    return usb ? "/data/AniT/usb-folder.txt" : "/data/AniT/internal-folder.txt";
}

static void load_folder(bool usb, char path[PATH_MAX])
{
    const char *root = usb ? usb_root : internal_root;
    SDL_strlcpy(path, root, PATH_MAX);
    FILE *file = fopen(settings_path(usb), "r");
    if (!file) {
        return;
    }
    char saved[PATH_MAX];
    char resolved[PATH_MAX];
    const bool read_line = fgets(saved, sizeof saved, file) && strchr(saved, '\n');
    fclose(file);
    if (!read_line) {
        return;
    }
    saved[strcspn(saved, "\r\n")] = '\0';
    if (!realpath(saved, resolved) || strcmp(saved, resolved) != 0) {
        return;
    }
    const size_t root_length = strlen(root);
    if (strncmp(resolved, root, root_length) != 0 || resolved[root_length] != '/') {
        return;
    }
    if (usb) {
        char mount[5];
        SDL_strlcpy(mount, resolved + root_length + 1, sizeof mount);
        const char next = resolved[root_length + 1 + strlen(mount)];
        if (!usb_mount(mount) || (next != '\0' && next != '/')) {
            return;
        }
    }
    SDL_strlcpy(path, resolved, PATH_MAX);
}

static bool save_folder(bool usb, const char *path)
{
    if (strpbrk(path, "\r\n") || (usb && strcmp(path, usb_root) == 0)) {
        return false;
    }
    if (mkdir(internal_root, 0755) < 0 && errno != EEXIST) {
        return false;
    }
    char temporary[PATH_MAX];
    snprintf(temporary, sizeof temporary, "%s.XXXXXX", settings_path(usb));
    const int descriptor = mkstemp(temporary);
    if (descriptor < 0) {
        return false;
    }
    FILE *file = fdopen(descriptor, "w");
    if (!file) {
        close(descriptor);
        unlink(temporary);
        return false;
    }
    const bool written = fprintf(file, "%s\n", path) >= 0;
    const bool closed = fclose(file) == 0;
    const bool saved = written && closed && rename(temporary, settings_path(usb)) == 0;
    if (!saved) {
        unlink(temporary);
    }
    return saved;
}

static void draw_text(SDL_Surface *screen, TTF_Font *font, const char *text, int x, int y)
{
    ui_draw_text(screen, font, text, x, y, screen->w - x * 2, (SDL_Color){235, 242, 250, 255});
}

static bool entry_path(char output[PATH_MAX], const char *folder, const Entry *entry)
{
    const int length = snprintf(output, PATH_MAX, "%s/%s", folder, entry->name);
    return length > 0 && length < PATH_MAX;
}

static bool draw_library(SDL_Window *window, TTF_Font *font, const char *path,
                         const Directory *directory, size_t selected, const char *message)
{
    SDL_Surface *screen = SDL_GetWindowSurface(window);
    if (!screen) {
        return false;
    }
    SDL_FillRect(screen, NULL, SDL_MapRGB(screen->format, 15, 22, 35));
    const int left = screen->w / 18;
    const int row_height = screen->h / 12;
    draw_text(screen, font, path, left, row_height / 2);
    draw_text(screen, font, message, left, row_height * 2);
    const size_t first = selected / 7 * 7;
    for (size_t index = first; index < directory->count && index - first < 7; ++index) {
        const Entry *entry = &directory->items[index];
        const int y = (3 + (int)(index - first)) * row_height;
        if (index == selected) {
            SDL_Rect row = {left, y, screen->w - left * 2, row_height};
            SDL_FillRect(screen, &row, SDL_MapRGB(screen->format, 27, 91, 145));
        }
        char episode[PATH_MAX];
        const bool resumable = !entry->folder && entry_path(episode, path, entry) &&
            progress_position(false, episode) > 0;
        const char *label = entry->folder ? "Pasta" : (resumable ? "Continuar" : "Vídeo");
        draw_text(screen, font, label, left + 8, y + 4);
        draw_text(screen, font, entry->name, left + screen->w / 6, y + 4);
    }
    draw_text(screen, font, "X Abrir    Triângulo Salvar pasta    Círculo Voltar    Options Atualizar",
        left, 11 * row_height);
    return SDL_UpdateWindowSurface(window) == 0;
}

StorageResult browse_local_library(SDL_Window *window, SDL_JoystickID controller,
                                  bool usb, bool *running)
{
    SDL_Surface *screen = SDL_GetWindowSurface(window);
    TTF_Font *font = ui_open_font(screen ? SDL_max(16, screen->h / 34) : 24);
    if (!font) {
        SDL_Log("Local library font: %s", TTF_GetError());
        return STORAGE_INACCESSIBLE;
    }

    char path[PATH_MAX];
    load_folder(usb, path);
    const char *root = usb ? usb_root : internal_root;
    Directory directory = {0};
    size_t selected = 0;
    bool refresh = true;
    bool browsing = true;
    StorageResult result = STORAGE_INACCESSIBLE;
    const char *message = "";
    while (browsing && *running) {
        if (refresh) {
            bool readable = read_directory(path, &directory);
            if (!readable && strcmp(path, root) != 0) {
                SDL_strlcpy(path, root, sizeof path);
                readable = read_directory(path, &directory);
                message = "Pasta indisponível. Voltou ao início.";
            } else {
                message = readable ? "" : "Pasta indisponível.";
            }
            if (readable && !directory.count && !*message) {
                message = usb ? "Sem pastas ou episódios. Conecte o USB e atualize." : "Pasta vazia.";
            }
            if (readable && result == STORAGE_INACCESSIBLE) {
                result = STORAGE_NO_READABLE_EPISODE;
            }
            selected = directory.count ? SDL_min(selected, directory.count - 1) : 0;
            refresh = false;
        }
        if (!draw_library(window, font, path, &directory, selected, message)) {
            break;
        }

        SDL_Event event;
        if (!SDL_WaitEventTimeout(&event, 750)) {
            if (usb && strcmp(path, root) != 0 && access(path, R_OK | X_OK) < 0) {
                refresh = true;
            }
            continue;
        }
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
                if (selected + 1 < directory.count) ++selected;
                break;
            case SDL_CONTROLLER_BUTTON_START:
                refresh = true;
                break;
            case SDL_CONTROLLER_BUTTON_Y:
                message = save_folder(usb, path) ? "Pasta inicial salva." : "Não foi possível salvar.";
                break;
            case SDL_CONTROLLER_BUTTON_B:
                if (strcmp(path, root) == 0) {
                    browsing = false;
                } else {
                    *strrchr(path, '/') = '\0';
                    selected = 0;
                    refresh = true;
                }
                break;
            case SDL_CONTROLLER_BUTTON_A:
                if (directory.count) {
                    const Entry *entry = &directory.items[selected];
                    char next[PATH_MAX];
                    if (!entry_path(next, path, entry)) {
                        message = "Caminho muito longo.";
                        break;
                    }
                    if (entry->folder) {
                        SDL_strlcpy(path, next, sizeof path);
                        selected = 0;
                    } else {
                        result = STORAGE_READABLE_EPISODE;
                        PlaybackResult action = play_video(window, controller, next, next);
                        while (action == PLAYBACK_NEXT && selected + 1 < directory.count &&
                               !directory.items[selected + 1].folder) {
                            if (!entry_path(next, path, &directory.items[selected + 1])) {
                                break;
                            }
                            ++selected;
                            action = play_video(window, controller, next, next);
                        }
                        *running = action != PLAYBACK_QUIT;
                        SDL_GameController *pad = SDL_GameControllerFromInstanceID(controller);
                        browsing = pad && SDL_GameControllerGetAttached(pad);
                    }
                    refresh = true;
                }
                break;
            }
        }
    }
    clear_directory(&directory);
    TTF_CloseFont(font);
    return result;
}
