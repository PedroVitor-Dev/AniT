#ifndef ANIT_PS5_PLAYER_H
#define ANIT_PS5_PLAYER_H

#include <SDL.h>
#include <stdbool.h>

typedef enum { PLAYBACK_BACK, PLAYBACK_NEXT, PLAYBACK_QUIT } PlaybackResult;

PlaybackResult play_video(SDL_Window *window, SDL_JoystickID controller, const char *path,
                          const char *episode);

#endif
