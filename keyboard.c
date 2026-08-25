#include "keyboard.h"
#include "shell.h"
#include <stdint.h>

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile (
        "inb %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}


/*
 * Normal keyboard characters.
 */
static const char keyboard_map[128] =
{
    0,    27,   '1', '2', '3', '4', '5', '6',
    '7',  '8',  '9', '0', '-', '=', '\b', '\t',

    'q',  'w',  'e', 'r', 't', 'y', 'u', 'i',
    'o',  'p',  '[', ']', '\n', 0,   'a', 's',

    'd',  'f',  'g', 'h', 'j', 'k', 'l', ';',
    '\'', '`',  0,   '\\', 'z', 'x', 'c', 'v',

    'b',  'n',  'm', ',', '.', '/', 0,   '*',
    0,    ' ',  0,   0,    0,   0,   0,   0,

    0,    0,    0,   0,   0,   0,   0,   0,
    0,    0,    0,   0,   0,   0,   0,   0,

    0,    0,    0,   0,   0,   0,   0,   0,
    0,    0,   0,   0,   0,   0,   0,   0,

    0,    0,    0,   0,   0,   0,   0,   0,
    0,    0,    0,   0,   0,   0,   0,   0
};


/*
 * Shifted characters.
 */
static const char keyboard_shift_map[128] =
{
    0,    27,   '!', '@', '#', '$', '%', '^',
    '&',  '*',  '(', ')', '_', '+', '\b', '\t',

    'Q',  'W',  'E', 'R', 'T', 'Y', 'U', 'I',
    'O',  'P',  '{', '}', '\n', 0,   'A', 'S',

    'D',  'F',  'G', 'H', 'J', 'K', 'L', ':',
    '"',  '~',  0,   '|', 'Z', 'X', 'C', 'V',

    'B',  'N',  'M', '<', '>', '?', 0,   '*',
    0,    ' ',  0,   0,    0,   0,   0,   0,

    0,    0,    0,   0,   0,   0,   0,   0,
    0,    0,    0,   0,   0,   0,   0,   0,

    0,    0,    0,   0,   0,   0,   0,   0,
    0,    0,    0,   0,   0,   0,   0,   0,

    0,    0,    0,   0,   0,   0,   0,   0,
    0,    0,   0,   0,   0,   0,   0,   0
};


/*
 * Return one character from the keyboard.
 */
int keyboard_getchar(void)
{
    static int shift_pressed = 0;
    static int ctrl_pressed  = 0;
    static int e0_prefix     = 0;

    while (1)
    {
        uint8_t status = inb(0x64);

        if (!(status & 1)) continue;

        uint8_t scancode = inb(0x60);

        if (scancode == 0xE0)
        {
            e0_prefix = 1;
            continue;
        }

        /* Shift */
        if (scancode == 0x2A || scancode == 0x36) { shift_pressed = 1; continue; }
        if (scancode == 0xAA || scancode == 0xB6) { shift_pressed = 0; continue; }

        /* Ctrl */
        if (scancode == 0x1D) { ctrl_pressed = 1; continue; }
        if (scancode == 0x9D) { ctrl_pressed = 0; continue; }

        /* Key release */
        if (scancode & 0x80)
        {
            e0_prefix = 0;
            continue;
        }

        if (e0_prefix)
        {
            e0_prefix = 0;
            switch (scancode)
            {
                case 0x48: return KEY_UP;
                case 0x50: return KEY_DOWN;
                case 0x4B: return KEY_LEFT;
                case 0x4D: return KEY_RIGHT;
                case 0x47: return KEY_HOME;
                case 0x4F: return KEY_END;
            }
        }

        if (scancode < 128)
        {
            char c = shift_pressed ? keyboard_shift_map[scancode] : keyboard_map[scancode];

            if (ctrl_pressed && c >= 'a' && c <= 'z')
            {
                /* Convert to ASCII control code (1-26) */
                return c - 'a' + 1;
            }
            if (ctrl_pressed && c >= 'A' && c <= 'Z')
            {
                return c - 'A' + 1;
            }

            if (c != 0) return c;
        }
    }
}