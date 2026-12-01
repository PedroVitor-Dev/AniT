#ifndef ANIT_RECEIVE_H
#define ANIT_RECEIVE_H
#include <stdint.h>
const char *receive_start(void);
void receive_tick(uint64_t now);
void receive_stop(void);
const char *receive_address(void);
const char *receive_pin(void);
int receive_to_usb(void);
unsigned receive_revision(void);
#endif
