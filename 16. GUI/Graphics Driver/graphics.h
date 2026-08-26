#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>

void graphics_pixel(uint32_t x, uint32_t y, uint32_t color);
void graphics_fill_rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color);
void graphics_draw_rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color);
void graphics_draw_char(uint32_t x, uint32_t y, char c, uint32_t color, uint32_t scale);
void graphics_draw_string(uint32_t x, uint32_t y, const char* str, uint32_t color, uint32_t scale);

#endif
