#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdbool.h>
#include "network.h"
#include "player.h"
#include "storage.h"

static SDL_GameController *open_controller(void)
{
    const int count = SDL_NumJoysticks();
    for (int index = 0; index < count; ++index) {
        if (SDL_IsGameController(index)) {
            SDL_GameController *controller = SDL_GameControllerOpen(index);
            if (controller) {
                return controller;
            }
        }
    }
    return NULL;
}

enum Source { USB_SOURCE, INTERNAL_SOURCE, LAN_SOURCE, SOURCE_COUNT };

static int draw(SDL_Window *window, bool connected, int selected, const StorageResult results[SOURCE_COUNT])
{
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    if (!surface) {
        return -1;
    }

    const int width = surface->w;
    const int height = surface->h;
    const Uint32 background = SDL_MapRGB(surface->format, 15, 22, 35);
    const Uint32 inactive = SDL_MapRGB(surface->format, 51, 65, 85);
    const Uint32 accent = SDL_MapRGB(surface->format, 47, 167, 255);
    const Uint32 success = SDL_MapRGB(surface->format, 46, 204, 138);
    const Uint32 waiting = SDL_MapRGB(surface->format, 241, 167, 71);
    const Uint32 unavailable = SDL_MapRGB(surface->format, 220, 65, 65);
    SDL_Rect status = { width / 8, height / 5, width * 3 / 4, height / 28 };

    if (SDL_FillRect(surface, NULL, background) < 0 ||
        SDL_FillRect(surface, &status, connected ? accent : waiting) < 0) {
        return -1;
    }

    for (int index = 0; index < SOURCE_COUNT; ++index) {
        SDL_Rect card = { width * (2 + 5 * index) / 18, height / 3, width * 2 / 9, height / 3 };
        if (SDL_FillRect(surface, &card, index == selected ? accent : inactive) < 0) {
            return -1;
        }

        SDL_Rect indicator = { card.x + card.w / 8, card.y + card.h / 4,
            card.w * 3 / 4, card.h / 2 };
        Uint32 color = background;
        switch (results[index]) {
        case STORAGE_READABLE_EPISODE: color = success; break;
        case STORAGE_NO_READABLE_EPISODE: color = waiting; break;
        case STORAGE_INACCESSIBLE: color = unavailable; break;
        case STORAGE_UNTESTED: break;
        }
        if (SDL_FillRect(surface, &indicator, color) < 0) {
            return -1;
        }
    }

    return SDL_UpdateWindowSurface(window);
}

int main(void)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow("AniT - Storage",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1280, 720, SDL_WINDOW_FULLSCREEN);
    if (!window) {
        SDL_Log("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GameController *controller = open_controller();
    bool running = true;
    StorageResult results[SOURCE_COUNT] = { STORAGE_UNTESTED };
    int selected = 0;
    int result = 0;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_CONTROLLERDEVICEADDED && !controller) {
                controller = open_controller();
            } else if (event.type == SDL_CONTROLLERDEVICEREMOVED && controller &&
                       !SDL_GameControllerGetAttached(controller)) {
                SDL_GameControllerClose(controller);
                controller = open_controller();
            } else if (event.type == SDL_CONTROLLERBUTTONDOWN && controller &&
                       event.cbutton.which ==
                           SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller))) {
                switch (event.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                    selected = event.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT
                        ? SDL_min(selected + 1, SOURCE_COUNT - 1) : SDL_max(selected - 1, 0);
                    break;
                case SDL_CONTROLLER_BUTTON_A:
                {
                    char episode[PATH_MAX];
                    switch (selected) {
                    case USB_SOURCE: results[selected] = probe_usb_storage(episode); break;
                    case INTERNAL_SOURCE: results[selected] = probe_internal_storage(episode); break;
                    case LAN_SOURCE: results[selected] = find_network_episode(episode); break;
                    }
                    if (results[selected] == STORAGE_READABLE_EPISODE) {
                        running = play_video(window, event.cbutton.which, episode);
                        if (!SDL_GameControllerGetAttached(controller)) {
                            SDL_GameControllerClose(controller);
                            controller = open_controller();
                        }
                    }
                    break;
                }
                case SDL_CONTROLLER_BUTTON_B:
                    running = false;
                    break;
                }
            }
        }

        if (running && draw(window, controller != NULL, selected, results) < 0) {
            SDL_Log("Draw failed: %s", SDL_GetError());
            result = 1;
            break;
        }
        SDL_Delay(16);
    }

    if (controller) {
        SDL_GameControllerClose(controller);
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
