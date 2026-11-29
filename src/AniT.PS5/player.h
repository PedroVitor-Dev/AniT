#ifndef ANIT_PS5_PLAYER_H
#define ANIT_PS5_PLAYER_H

#include <SDL.h>
#include <stdbool.h>

bool play_video(SDL_Window *window, SDL_JoystickID controller, const char *path);

#endif
