#ifndef ANIT_PS5_NETWORK_H
#define ANIT_PS5_NETWORK_H

#include "storage.h"
#include <SDL.h>

StorageResult browse_network_library(SDL_Window *window, SDL_JoystickID controller, bool *running);

#endif
