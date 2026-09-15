#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>

/*
 * Special key codes returned by keyboard_getchar().
 * Values 0-127 are standard ASCII.
 * Values 128+ are special keys.
 *
 * Ctrl+letter returns the ASCII control code (1-26):
 *   Ctrl+S = 19, Ctrl+Q = 17, Ctrl+X = 24
 */

#define KEY_ESC      27

#define KEY_CTRL_S   19
#define KEY_CTRL_Q   17
#define KEY_CTRL_X   24

#define KEY_UP      128
#define KEY_DOWN    129
#define KEY_LEFT    130
#define KEY_RIGHT   131
#define KEY_HOME    132
#define KEY_END     133


/* Returns an ASCII value, a KEY_* constant above, or 0 for unknown. */
int keyboard_getchar(void);
int keyboard_process_scancode(uint8_t scancode);

#endif