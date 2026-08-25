#include "terminal.h"
#include "boot_info.h"

#define VGA_MEMORY ((volatile uint16_t*)0xB8000)

static uint8_t  terminal_color  = 0x0F;
static uint16_t cursor_x;
static uint16_t cursor_y;
static uint16_t terminal_width  = VGA_WIDTH;
static uint16_t terminal_height = VGA_HEIGHT;
static int      framebuffer_mode;
static uint32_t scale = 1;   /* glyph scale: 1 = normal, 2 = 2x, etc. */

/* Recompute character-grid dimensions from current scale. */
static void terminal_recalc_size(void)
{
    if (framebuffer_mode)
    {
        terminal_width  = (uint16_t)(boot_info_framebuffer_width()  / (6 * scale));
        terminal_height = (uint16_t)(boot_info_framebuffer_height() / (8 * scale));
    }
    else
    {
        terminal_width  = VGA_WIDTH;
        terminal_height = VGA_HEIGHT;
    }
}

static uint8_t glyph_row(char character, uint8_t row)
{
    static const uint8_t digits[10][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12}
    };
    static const uint8_t letters[26][7] = {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
        {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14}, {7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
        {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
    };
    if (character >= '0' && character <= '9') return digits[character - '0'][row];
    if (character >= 'a' && character <= 'z') character = (char)(character - 'a' + 'A');
    if (character >= 'A' && character <= 'Z') return letters[character - 'A'][row];
    if (character == '-') return row == 3 ? 31 : 0;
    if (character == '_') return row == 6 ? 31 : 0;
    if (character == '.') return row == 6 ? 4 : 0;
    if (character == ':') return row == 2 || row == 5 ? 4 : 0;
    if (character == '/') return row < 7 ? (uint8_t)(1 << (6 - row)) : 0;
    if (character == '>') return row == 2 ? 2 : row == 3 ? 4 : row == 4 ? 2 : 0;
    if (character == '<') return row == 2 ? 8 : row == 3 ? 4 : row == 4 ? 8 : 0;
    if (character == '!') return row < 6 ? 4 : 0;
    if (character == '\'') return row < 2 ? 4 : 0;
    if (character == ' ') return 0;
    return row == 0 || row == 6 ? 31 : 17;
}
static void framebuffer_pixel(uint32_t x, uint32_t y, uint32_t color)
{
    volatile uint8_t* address = (volatile uint8_t*)(uintptr_t)
        (boot_info_framebuffer_address() + y * boot_info_framebuffer_pitch());

    if (boot_info_framebuffer_bpp() == 32)
    {
        ((volatile uint32_t*)address)[x] = color;
    }
    else
    {
        address[x * 3] = (uint8_t)color;
        address[x * 3 + 1] = (uint8_t)(color >> 8);
        address[x * 3 + 2] = (uint8_t)(color >> 16);
    }
}

void terminal_set_color(uint8_t color)
{
    terminal_color = color;
}

void terminal_clear(void)
{
    if (framebuffer_mode)
    {
        for (uint32_t y = 0; y < boot_info_framebuffer_height(); y++)
        for (uint32_t x = 0; x < boot_info_framebuffer_width(); x++) framebuffer_pixel(x, y, 0);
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
        uint32_t x = cursor_x * 6 * scale;
        uint32_t y = cursor_y * 8 * scale;
        for (uint8_t row = 0; row < 7; row++)
        {
            uint8_t bits = glyph_row(character, row);
            for (uint8_t column = 0; column < 5; column++)
            {
                if (bits & (1 << (4 - column)))
                {
                    /* Draw a scale×scale block for each set bit. */
                    for (uint32_t sy = 0; sy < scale; sy++)
                    for (uint32_t sx = 0; sx < scale; sx++)
                        framebuffer_pixel(x + column * scale + sx,
                                          y + row    * scale + sy,
                                          0x00FFFFFF);
                }
            }
        }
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
    if (cursor_y >= terminal_height) terminal_clear();
}

void terminal_backspace(void)
{
    if (cursor_x == 0) return;
    cursor_x--;
    if (framebuffer_mode)
    {
        uint32_t x = cursor_x * 6 * scale;
        uint32_t y = cursor_y * 8 * scale;
        for (uint32_t row = 0; row < 8 * scale; row++)
        for (uint32_t col = 0; col < 6 * scale; col++)
            framebuffer_pixel(x + col, y + row, 0);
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