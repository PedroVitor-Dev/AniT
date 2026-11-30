#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <langinfo.h>
#include <stdlib.h>

/* PacBrew's iconv queries the codeset when running in the default C locale. */
char *__wrap_nl_langinfo(nl_item item)
{
    static char ascii[] = "ANSI_X3.4-1968";
    static char empty[] = "";
    return item == CODESET ? ascii : empty;
}

int __wrap____mb_cur_max(void)
{
    return __mb_cur_max > 0 ? __mb_cur_max : 1;
}

/* The native display test reads the DualSense independently of SDL. */
int __wrap_PS5_Keyboard_Init(void)
{
    return 0;
}

int __wrap_PS5_Keyboard_Open(void)
{
    return 0;
}

int __wrap_PS5_Keyboard_PumpEvents(void)
{
    return 0;
}

int anit_display_open(SDL_Window **window)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        return -1;
    }
    *window = SDL_CreateWindow("AniT", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                              1280, 720, SDL_WINDOW_FULLSCREEN);
    if (!*window) {
        SDL_Quit();
        return -1;
    }
    return 0;
}

int anit_display_draw(SDL_Window *window, int selected, int confirmed)
{
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    if (!surface) {
        return -1;
    }
    const Uint32 background = SDL_MapRGB(surface->format, 15, 22, 35);
    const Uint32 muted = SDL_MapRGB(surface->format, 32, 50, 71);
    const Uint32 blue = SDL_MapRGB(surface->format, 47, 167, 255);
    const Uint32 green = SDL_MapRGB(surface->format, 46, 204, 138);
    const int margin = surface->w / 12;
    const int spacing = surface->w / 35;
    const int width = (surface->w - 2 * margin - 2 * spacing) / 3;
    if (SDL_FillRect(surface, NULL, background) < 0) {
        return -1;
    }
    for (int index = 0; index < 3; ++index) {
        SDL_Rect card = {margin + index * (width + spacing), surface->h / 3,
                         width, surface->h / 3};
        Uint32 color = muted;
        if (index == selected) {
            color = confirmed ? green : blue;
        }
        if (SDL_FillRect(surface, &card, color) < 0) {
            return -1;
        }
    }
    return SDL_UpdateWindowSurface(window);
}

void anit_display_close(SDL_Window *window)
{
    SDL_DestroyWindow(window);
    SDL_Quit();
}
