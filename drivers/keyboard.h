#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "types.h"

#define KEY_UP    0x100
#define KEY_DOWN  0x101
#define KEY_LEFT  0x102
#define KEY_RIGHT 0x103
#define KEY_HOME  0x104
#define KEY_END   0x105
#define KEY_F1    0x110
#define KEY_F2    0x111
#define KEY_F3    0x112
#define KEY_F4    0x113

void keyboard_init(void);
void keyboard_enable_irq(void);
char keyboard_getchar(void);
int keyboard_getkey(void);
int keyboard_poll_key(void);

#endif