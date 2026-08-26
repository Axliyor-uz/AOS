#include "graphics.h"
#include "boot_info.h"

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

void graphics_pixel(uint32_t x, uint32_t y, uint32_t color)
{
    if (x >= boot_info_framebuffer_width() || y >= boot_info_framebuffer_height())
        return;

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

void graphics_fill_rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color)
{
    for (uint32_t j = 0; j < height; j++)
    {
        for (uint32_t i = 0; i < width; i++)
        {
            graphics_pixel(x + i, y + j, color);
        }
    }
}

void graphics_draw_rect(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color)
{
    for (uint32_t i = 0; i < width; i++)
    {
        graphics_pixel(x + i, y, color);
        graphics_pixel(x + i, y + height - 1, color);
    }
    for (uint32_t j = 0; j < height; j++)
    {
        graphics_pixel(x, y + j, color);
        graphics_pixel(x + width - 1, y + j, color);
    }
}

void graphics_draw_char(uint32_t x, uint32_t y, char c, uint32_t color, uint32_t scale)
{
    for (uint8_t row = 0; row < 7; row++)
    {
        uint8_t bits = glyph_row(c, row);
        for (uint8_t column = 0; column < 5; column++)
        {
            if (bits & (1 << (4 - column)))
            {
                for (uint32_t sy = 0; sy < scale; sy++)
                {
                    for (uint32_t sx = 0; sx < scale; sx++)
                    {
                        graphics_pixel(x + column * scale + sx, y + row * scale + sy, color);
                    }
                }
            }
        }
    }
}

void graphics_draw_string(uint32_t x, uint32_t y, const char* str, uint32_t color, uint32_t scale)
{
    uint32_t cx = x;
    while (*str)
    {
        graphics_draw_char(cx, y, *str, color, scale);
        cx += 6 * scale;
        str++;
    }
}
