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
char keyboard_getchar(void)
{
    static int shift_pressed = 0;

    while (1)
    {
        /*
         * Keyboard controller status port.
         */
        uint8_t status = inb(0x64);

        /*
         * Bit 0:
         *
         * 1 = keyboard data available
         * 0 = no data
         */
        if (!(status & 1))
        {
            continue;
        }

        /*
         * Read scancode.
         */
        uint8_t scancode = inb(0x60);


        /*
         * LEFT SHIFT pressed.
         *
         * Set 1 scancode:
         * 0x2A = Left Shift press
         */
        if (scancode == 0x2A)
        {
            shift_pressed = 1;
            continue;
        }


        /*
         * RIGHT SHIFT pressed.
         *
         * 0x36 = Right Shift press
         */
        if (scancode == 0x36)
        {
            shift_pressed = 1;
            continue;
        }


        /*
         * LEFT SHIFT released.
         *
         * 0xAA = Left Shift release
         */
        if (scancode == 0xAA)
        {
            shift_pressed = 0;
            continue;
        }


        /*
         * RIGHT SHIFT released.
         *
         * 0xB6 = Right Shift release
         */
        if (scancode == 0xB6)
        {
            shift_pressed = 0;
            continue;
        }


        /*
         * Key release.
         *
         * Set 1 uses bit 7 for release.
         */
        if (scancode & 0x80)
        {
            continue;
        }


        /*
         * Only process valid scancodes.
         */
        if (scancode < 128)
        {
            char c;

            if (shift_pressed)
            {
                c = keyboard_shift_map[scancode];
            }
            else
            {
                c = keyboard_map[scancode];
            }

            if (c != 0)
            {
                return c;
            }
        }
    }
}