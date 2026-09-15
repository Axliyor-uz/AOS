#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdint.h>

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

void terminal_initialize(void);

void terminal_clear(void);

void terminal_set_bounds(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

void terminal_putchar(char c);

void terminal_write(const char* str);

void terminal_backspace(void);

void terminal_newline(void);

void terminal_set_color(uint8_t color);

/* Zoom: scale text up or down (framebuffer mode only, range 1–4). */
void     terminal_zoom_in(void);
void     terminal_zoom_out(void);
uint32_t terminal_get_scale(void);

uint16_t terminal_get_width(void);
uint16_t terminal_get_height(void);

#endif