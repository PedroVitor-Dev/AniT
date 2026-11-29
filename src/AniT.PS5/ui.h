#ifndef ANIT_PS5_UI_H
#define ANIT_PS5_UI_H

#include <SDL_ttf.h>

TTF_Font *ui_open_font(int size);
void ui_draw_text(SDL_Surface *screen, TTF_Font *font, const char *text,
                  int x, int y, int width, SDL_Color color);

#endif
