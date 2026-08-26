#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

void mouse_initialize(void);
void mouse_handle_byte(uint8_t byte);

int mouse_get_x(void);
int mouse_get_y(void);
int mouse_get_left_button(void);
int mouse_get_right_button(void);

#endif
