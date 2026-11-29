#include "ui.h"

extern const unsigned char anit_font[];
extern const int anit_font_size;

TTF_Font *ui_open_font(int size)
{
    SDL_RWops *source = SDL_RWFromConstMem(anit_font, anit_font_size);
    return source ? TTF_OpenFontRW(source, 1, size) : NULL;
}

void ui_draw_text(SDL_Surface *screen, TTF_Font *font, const char *text,
                  int x, int y, int width, SDL_Color color)
{
    if (!*text || width <= 0) {
        return;
    }
    SDL_Surface *label = TTF_RenderUTF8_Blended(font, text, color);
    if (label) {
        SDL_Rect source = {0, 0, SDL_min(label->w, width), label->h};
        SDL_Rect destination = {x, y, 0, 0};
        SDL_BlitSurface(label, &source, screen, &destination);
        SDL_FreeSurface(label);
    }
}
