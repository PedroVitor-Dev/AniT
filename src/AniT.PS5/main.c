#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdbool.h>
#include "library.h"
#include "network.h"
#include "progress.h"
#include "storage.h"
#include "ui.h"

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

static int draw(SDL_Window *window, TTF_Font *title, TTF_Font *text, bool connected,
                int selected, const StorageResult results[SOURCE_COUNT])
{
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    if (!surface) {
        return -1;
    }

    const int width = surface->w;
    const int height = surface->h;
    const Uint32 background = SDL_MapRGB(surface->format, 15, 22, 35);
    const Uint32 inactive = SDL_MapRGB(surface->format, 28, 41, 59);
    const Uint32 accent = SDL_MapRGB(surface->format, 47, 167, 255);
    const Uint32 focused = SDL_MapRGB(surface->format, 29, 65, 98);
    const SDL_Color white = {245, 249, 253, 255};
    const SDL_Color muted = {191, 207, 224, 255};
    const SDL_Color warning = {255, 191, 125, 255};
    const int margin = width / 14;
    const int gap = width / 40;
    const int card_width = (width - 2 * margin - 2 * gap) / SOURCE_COUNT;
    const int pad = width / 55;
    const char *const labels[SOURCE_COUNT] = {"Pendrive USB", "Armazenamento interno", "Rede local"};
    const char *const descriptions[SOURCE_COUNT] = {
        "Episódios no pendrive", "Pastas do PS5", "Biblioteca do computador"
    };

    if (SDL_FillRect(surface, NULL, background) < 0) {
        return -1;
    }
    ui_draw_text(surface, title, "AniT", margin, height / 10, width - margin * 2, white);
    ui_draw_text(surface, text, "Escolha uma origem", margin, height / 5, width - margin * 2, muted);

    for (int index = 0; index < SOURCE_COUNT; ++index) {
        SDL_Rect card = {margin + (card_width + gap) * index, height / 3, card_width, height / 3};
        if (SDL_FillRect(surface, &card, index == selected ? focused : inactive) < 0) {
            return -1;
        }

        SDL_Rect rail = {card.x, card.y, card.w, SDL_max(3, height / 120)};
        if (index == selected && SDL_FillRect(surface, &rail, accent) < 0) {
            return -1;
        }
        const int label_width = card.w - pad * 2;
        ui_draw_text(surface, text, labels[index], card.x + pad, card.y + card.h / 4, label_width, white);
        ui_draw_text(surface, text, descriptions[index], card.x + pad, card.y + card.h / 2, label_width, muted);
        if (results[index] == STORAGE_INACCESSIBLE) {
            ui_draw_text(surface, text, "Origem indisponível", card.x + pad,
                         card.y + card.h * 3 / 4, label_width, warning);
        }
    }

    ui_draw_text(surface, text, connected ? "← →  Mover     X  Abrir     Círculo  Sair" : "Conecte um DualSense",
                 margin, height * 5 / 6, width - margin * 2, connected ? muted : warning);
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

    SDL_Window *window = SDL_CreateWindow("AniT",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1280, 720, SDL_WINDOW_FULLSCREEN);
    if (!window) {
        SDL_Log("SDL_CreateWindow: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    if (TTF_Init() < 0) {
        SDL_Log("TTF_Init: %s", TTF_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    TTF_Font *title = ui_open_font(surface ? SDL_max(26, surface->h / 15) : 48);
    TTF_Font *text = ui_open_font(surface ? SDL_max(14, surface->h / 32) : 23);
    if (!title || !text) {
        SDL_Log("AniT font: %s", TTF_GetError());
        if (title) TTF_CloseFont(title);
        if (text) TTF_CloseFont(text);
        TTF_Quit();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_GameController *controller = open_controller();
    bool running = true;
    StorageResult results[SOURCE_COUNT] = { STORAGE_UNTESTED };
    int selected = 0;
    int result = 0;

    while (running) {
        if (draw(window, title, text, controller != NULL, selected, results) < 0) {
            SDL_Log("Draw failed: %s", SDL_GetError());
            result = 1;
            break;
        }
        SDL_Event event;
        if (SDL_WaitEvent(&event)) {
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
                    if (selected == LAN_SOURCE) {
                        results[selected] = browse_network_library(window, event.cbutton.which, &running);
                    } else {
                        results[selected] = browse_local_library(window, event.cbutton.which,
                            selected == USB_SOURCE, &running);
                    }
                    if (!SDL_GameControllerGetAttached(controller)) {
                        SDL_GameControllerClose(controller);
                        controller = open_controller();
                    }
                    break;
                }
                case SDL_CONTROLLER_BUTTON_B:
                    running = false;
                    break;
                }
            }
        } else {
            SDL_Log("Input failed: %s", SDL_GetError());
            result = 1;
            break;
        }
    }

    if (controller) {
        SDL_GameControllerClose(controller);
    }
    TTF_CloseFont(text);
    TTF_CloseFont(title);
    TTF_Quit();
    progress_close();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
