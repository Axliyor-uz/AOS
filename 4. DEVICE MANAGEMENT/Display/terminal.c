#include "terminal.h"
#include "boot_info.h"
#include "graphics.h"

#define VGA_MEMORY ((volatile uint16_t*)0xB8000)

static uint8_t  terminal_color  = 0x0F;
static uint16_t cursor_x;
static uint16_t cursor_y;
static uint16_t terminal_width  = VGA_WIDTH;
static uint16_t terminal_height = VGA_HEIGHT;
static int      framebuffer_mode;
static uint32_t scale = 1;   /* glyph scale: 1 = normal, 2 = 2x, etc. */

static uint16_t bounds_x = 0;
static uint16_t bounds_y = 0;
static uint16_t bounds_w = 0;
static uint16_t bounds_h = 0;

/* Color translation for standard VGA to hex (simplified) */
static uint32_t vga_color_to_hex(uint8_t color)
{
    /* Simplified mapping */
    switch (color & 0x0F)
    {
        case 0x00: return 0x1E1E1E; /* Terminal background */
        case 0x01: return 0x0000AA;
        case 0x02: return 0x00AA00;
        case 0x03: return 0x00AAAA;
        case 0x04: return 0xAA0000;
        case 0x05: return 0xAA00AA;
        case 0x06: return 0xAA5500;
        case 0x07: return 0xAAAAAA;
        case 0x08: return 0x555555;
        case 0x09: return 0x5555FF;
        case 0x0A: return 0x55FF55;
        case 0x0B: return 0x55FFFF;
        case 0x0C: return 0xFF5555;
        case 0x0D: return 0xFF55FF;
        case 0x0E: return 0xFFFF55;
        case 0x0F: return 0xCCCCCC; /* Terminal text */
    }
    return 0xCCCCCC;
}

/* Recompute character-grid dimensions from current scale. */
static void terminal_recalc_size(void)
{
    if (framebuffer_mode)
    {
        uint16_t w = bounds_w ? bounds_w : boot_info_framebuffer_width();
        uint16_t h = bounds_h ? bounds_h : boot_info_framebuffer_height();
        terminal_width  = (uint16_t)(w  / (6 * scale));
        terminal_height = (uint16_t)(h / (8 * scale));
    }
    else
    {
        terminal_width  = VGA_WIDTH;
        terminal_height = VGA_HEIGHT;
    }
}

void terminal_set_bounds(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    bounds_x = x;
    bounds_y = y;
    bounds_w = w;
    bounds_h = h;
    terminal_recalc_size();
    terminal_clear();
}

void terminal_set_color(uint8_t color)
{
    terminal_color = color;
}

void terminal_clear(void)
{
    if (framebuffer_mode)
    {
        uint16_t w = bounds_w ? bounds_w : boot_info_framebuffer_width();
        uint16_t h = bounds_h ? bounds_h : boot_info_framebuffer_height();
        graphics_fill_rect(bounds_x, bounds_y, w, h, 0x1E1E1E);
    }
    else
    {
        for (uint16_t y = 0; y < VGA_HEIGHT; y++)
        {
            for (uint16_t x = 0; x < VGA_WIDTH; x++)
            {
                VGA_MEMORY[y * VGA_WIDTH + x] = ((uint16_t)terminal_color << 8) | ' ';
            }
        }
    }
    cursor_x = 0;
    cursor_y = 0;
}

void terminal_initialize(void)
{
    framebuffer_mode = boot_info_has_framebuffer();
    scale            = 1;
    terminal_color   = 0x0F;
    bounds_x = 0; bounds_y = 0; bounds_w = 0; bounds_h = 0;
    terminal_recalc_size();
    terminal_clear();
}

void terminal_putchar(char character)
{
    if (character == '\n') { terminal_newline(); return; }
    if (character == '\t') { cursor_x += 4; if (cursor_x >= terminal_width) terminal_newline(); return; }
    if (character == '\b') { terminal_backspace(); return; }

    if (framebuffer_mode)
    {
        uint32_t x = bounds_x + cursor_x * 6 * scale;
        uint32_t y = bounds_y + cursor_y * 8 * scale;
        
        /* Draw the character */
        graphics_draw_char(x, y, character, vga_color_to_hex(terminal_color), scale);
    }
    else
    {
        VGA_MEMORY[cursor_y * VGA_WIDTH + cursor_x] = ((uint16_t)terminal_color << 8) | (uint8_t)character;
    }
    cursor_x++;
    if (cursor_x >= terminal_width) terminal_newline();
}

void terminal_write(const char* str)
{
    while (*str) terminal_putchar(*str++);
}

void terminal_newline(void)
{
    cursor_x = 0;
    cursor_y++;
    if (cursor_y >= terminal_height)
    {
        /* Simple clear on scroll */
        terminal_clear();
    }
}

void terminal_backspace(void)
{
    if (cursor_x == 0) return;
    cursor_x--;
    if (framebuffer_mode)
    {
        uint32_t x = bounds_x + cursor_x * 6 * scale;
        uint32_t y = bounds_y + cursor_y * 8 * scale;
        graphics_fill_rect(x, y, 6 * scale, 8 * scale, 0x1E1E1E);
    }
    else
    {
        VGA_MEMORY[cursor_y * VGA_WIDTH + cursor_x] = ((uint16_t)terminal_color << 8) | ' ';
    }
}


/*
 * Zoom in: increase scale (max 4×), clear and redraw.
 */
void terminal_zoom_in(void)
{
    if (!framebuffer_mode) return;
    if (scale >= 4) return;
    scale++;
    terminal_recalc_size();
    cursor_x = 0;
    cursor_y = 0;
    terminal_clear();
}


/*
 * Zoom out: decrease scale (min 1×), clear and redraw.
 */
void terminal_zoom_out(void)
{
    if (!framebuffer_mode) return;
    if (scale <= 1) return;
    scale--;
    terminal_recalc_size();
    cursor_x = 0;
    cursor_y = 0;
    terminal_clear();
}


/*
 * Return the current scale factor.
 */
uint32_t terminal_get_scale(void)
{
    return scale;
}

uint16_t terminal_get_width(void)
{
    return terminal_width;
}

uint16_t terminal_get_height(void)
{
    return terminal_height;
}