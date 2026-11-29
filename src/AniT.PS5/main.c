#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdbool.h>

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

static int draw(SDL_Window *window, bool connected, int selected, bool confirmed)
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
    SDL_Rect status = { width / 8, height / 5, width * 3 / 4, height / 28 };

    if (SDL_FillRect(surface, NULL, background) < 0 ||
        SDL_FillRect(surface, &status, connected ? accent : waiting) < 0) {
        return -1;
    }

    for (int index = 0; index < 2; ++index) {
        SDL_Rect card = { width * (1 + 3 * index) / 8, height / 3, width / 3, height / 3 };
        const Uint32 color = index == selected ? (confirmed ? success : accent) : inactive;
        if (SDL_FillRect(surface, &card, color) < 0) {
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

    SDL_Window *window = SDL_CreateWindow("AniT - DualSense",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1280, 720, SDL_WINDOW_FULLSCREEN);
    if (!window) {
        SDL_Log("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GameController *controller = open_controller();
    bool running = true;
    bool confirmed = false;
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
                confirmed = false;
            } else if (event.type == SDL_CONTROLLERBUTTONDOWN && controller &&
                       event.cbutton.which ==
                           SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller))) {
                switch (event.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                    selected = event.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
                    confirmed = false;
                    break;
                case SDL_CONTROLLER_BUTTON_A:
                    confirmed = true;
                    break;
                case SDL_CONTROLLER_BUTTON_B:
                    running = false;
                    break;
                }
            }
        }

        if (running && draw(window, controller != NULL, selected, confirmed) < 0) {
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
