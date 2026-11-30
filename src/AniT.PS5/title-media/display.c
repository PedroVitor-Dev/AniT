#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "movie.h"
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

extern const unsigned char anit_menu_start[], anit_menu_end[];
static SDL_Surface *menu;

int anit_display_draw(SDL_Window *window, int selected)
{
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    if (!surface) return failed("obter superficie");
    if (!menu) {
        SDL_RWops *data = SDL_RWFromConstMem(anit_menu_start, (int)(anit_menu_end - anit_menu_start));
        if (!data) return failed("ler menu");
        SDL_Surface *bmp = SDL_LoadBMP_RW(data, 1);
        if (!bmp) return failed("abrir menu");
        menu = SDL_ConvertSurface(bmp, surface->format, 0);
        SDL_FreeSurface(bmp);
        if (!menu) return failed("preparar menu");
    }
    if (SDL_BlitScaled(menu, NULL, surface, NULL) < 0) return failed("desenhar menu");
    SDL_Rect marker = {(56 + 286 * selected) * surface->w / 960, 352 * surface->h / 540,
                       268 * surface->w / 960, 7 * surface->h / 540};
    SDL_FillRect(surface, &marker, SDL_MapRGB(surface->format, 72, 188, 255));
    return SDL_UpdateWindowSurface(window) < 0 ? failed("apresentar menu") : 0;
}

int anit_display_frame(SDL_Window *window, const MovieFrame *frame)
{
    SDL_Surface *out = SDL_GetWindowSurface(window);
    if (!out) return failed("obter superficie");
    SDL_Surface *image = SDL_CreateRGBSurfaceWithFormatFrom(
        frame->pixels + frame->y * frame->stride + frame->x,
        frame->width, frame->height, 32, frame->stride * 4, SDL_PIXELFORMAT_ABGR8888);
    if (!image) return failed("preparar quadro");
    SDL_SetSurfaceBlendMode(image, SDL_BLENDMODE_NONE);
    int w = out->w, h = (int)((int64_t)w * frame->height / frame->width);
    if (h > out->h) {
        h = out->h;
        w = (int)((int64_t)h * frame->width / frame->height);
    }
    SDL_Rect dst = {(out->w - w)/2, (out->h - h)/2, w, h};
    SDL_FillRect(out, NULL, 0);
    int ret = SDL_BlitScaled(image, NULL, out, &dst);
    SDL_FreeSurface(image);
    if (ret < 0) return failed("ampliar quadro");
    return SDL_UpdateWindowSurface(window) < 0 ? failed("apresentar video") : 0;
}
void anit_display_close(SDL_Window *window)
{
    SDL_FreeSurface(menu);
    menu = NULL;
    SDL_DestroyWindow(window);
    SDL_Quit();
}
