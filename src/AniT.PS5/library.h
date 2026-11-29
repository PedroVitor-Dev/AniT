#ifndef ANIT_PS5_LIBRARY_H
#define ANIT_PS5_LIBRARY_H

#include "storage.h"
#include <SDL.h>
#include <stdbool.h>

StorageResult browse_local_library(SDL_Window *window, SDL_JoystickID controller,
                                  bool usb, bool *running);

#endif
