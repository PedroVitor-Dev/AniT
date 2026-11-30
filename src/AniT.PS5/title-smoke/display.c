#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <langinfo.h>
#include <stdlib.h>

static char display_error[256];

static int failed(const char *stage)
{
    const char *detail = SDL_GetError();
    SDL_snprintf(display_error, sizeof display_error, "AniT: %s: %s", stage,
                 *detail ? detail : "sem detalhe da SDL2");
    return -1;
}

const char *anit_display_error(void)
{
    return display_error;
}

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

/* PacBrew creates another ABGR surface for the single software window
 * after allocating its display surface. Keep those pixels in title storage. */
static _Alignas(64) Uint32 window_pixels[1080][1920];

extern SDL_Surface *__real_SDL_CreateRGBSurfaceWithFormat_REAL(
    Uint32 flags, int w, int h, int depth, Uint32 format);

SDL_Surface *__wrap_SDL_CreateRGBSurfaceWithFormat_REAL(
    Uint32 flags, int w, int h, int depth, Uint32 format)
{
    if (flags == 0 && depth == 0 && format == SDL_PIXELFORMAT_ABGR8888) {
        if (w <= 0 || h <= 0 || w > 1920 || h > 1080) {
            SDL_SetError("dimensoes da janela: %dx%d", w, h);
            return NULL;
        }
        return SDL_CreateRGBSurfaceWithFormatFrom(window_pixels, w, h, 32,
                                                  sizeof window_pixels[0], format);
    }
    return __real_SDL_CreateRGBSurfaceWithFormat_REAL(flags, w, h, depth, format);
}

int anit_display_open(SDL_Window **window)
{
    SDL_SetMainReady();
    SDL_SetHintWithPriority(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0", SDL_HINT_OVERRIDE);
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        return failed("inicializar video");
    }
    SDL_DisplayMode mode;
    if (SDL_GetDesktopDisplayMode(0, &mode) < 0) {
        failed("consultar modo de video");
        SDL_Quit();
        return -1;
    }
    *window = SDL_CreateWindow("AniT", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                              mode.w, mode.h, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!*window) {
        failed("criar janela");
        SDL_Quit();
        return -1;
    }
    return 0;
}

int anit_display_draw(SDL_Window *window, int selected, int confirmed)
{
    SDL_ClearError();
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    if (!surface) {
        return failed("obter superficie");
    }
    const Uint32 background = SDL_MapRGB(surface->format, 15, 22, 35);
    const Uint32 muted = SDL_MapRGB(surface->format, 32, 50, 71);
    const Uint32 blue = SDL_MapRGB(surface->format, 47, 167, 255);
    const Uint32 green = SDL_MapRGB(surface->format, 46, 204, 138);
    const int margin = surface->w / 12;
    const int spacing = surface->w / 35;
    const int width = (surface->w - 2 * margin - 2 * spacing) / 3;
    if (SDL_FillRect(surface, NULL, background) < 0) {
        return failed("desenhar fundo");
    }
    for (int index = 0; index < 3; ++index) {
        SDL_Rect card = {margin + index * (width + spacing), surface->h / 3,
                         width, surface->h / 3};
        Uint32 color = muted;
        if (index == selected) {
            color = confirmed ? green : blue;
        }
        if (SDL_FillRect(surface, &card, color) < 0) {
            return failed("desenhar cartao");
        }
    }
    return SDL_UpdateWindowSurface(window) < 0 ? failed("apresentar quadro") : 0;
}

void anit_display_close(SDL_Window *window)
{
    SDL_DestroyWindow(window);
    SDL_Quit();
}
