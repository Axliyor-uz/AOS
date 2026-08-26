#include "mouse.h"
#include "boot_info.h"

static int mouse_x = 0;
static int mouse_y = 0;
static int mouse_left = 0;
static int mouse_right = 0;

static uint8_t mouse_cycle = 0;
static int8_t  mouse_byte[3];

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile ( "outb %0, %1" : : "a"(val), "Nd"(port) );
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t ret;
    __asm__ volatile ( "inb %1, %0" : "=a"(ret) : "Nd"(port) );
    return ret;
}

static void mouse_wait(uint8_t a_type)
{
    uint32_t timeout = 100000;
    if (a_type == 0)
    {
        while (timeout--)
        {
            if ((inb(0x64) & 1) == 1) return;
        }
    }
    else
    {
        while (timeout--)
        {
            if ((inb(0x64) & 2) == 0) return;
        }
    }
}

static void mouse_write(uint8_t write)
{
    mouse_wait(1);
    outb(0x64, 0xD4);
    mouse_wait(1);
    outb(0x60, write);
}

static uint8_t mouse_read(void)
{
    mouse_wait(0);
    return inb(0x60);
}

void mouse_initialize(void)
{
    mouse_x = boot_info_framebuffer_width() / 2;
    mouse_y = boot_info_framebuffer_height() / 2;

    mouse_wait(1);
    outb(0x64, 0xA8); /* Enable auxiliary device */

    mouse_wait(1);
    outb(0x64, 0x20); /* Get COMPAQ status */
    mouse_wait(0);
    uint8_t status = inb(0x60) | 2;
    mouse_wait(1);
    outb(0x64, 0x60); /* Set COMPAQ status */
    mouse_wait(1);
    outb(0x60, status);

    mouse_write(0xF6); /* Set defaults */
    mouse_read();

    mouse_write(0xF4); /* Enable data reporting */
    mouse_read();
}

void mouse_handle_byte(uint8_t byte)
{
    switch (mouse_cycle)
    {
        case 0:
            if (byte & 0x08)
            {
                mouse_byte[0] = byte;
                mouse_cycle++;
            }
            break;
        case 1:
            mouse_byte[1] = byte;
            mouse_cycle++;
            break;
        case 2:
            mouse_byte[2] = byte;
            
            /* Process packet */
            mouse_left = mouse_byte[0] & 0x01;
            mouse_right = mouse_byte[0] & 0x02;

            int dx = mouse_byte[1];
            int dy = mouse_byte[2];
            
            /* Apply delta */
            mouse_x += dx;
            mouse_y -= dy; /* Y is flipped */

            /* Clamp */
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_x >= (int)boot_info_framebuffer_width()) mouse_x = boot_info_framebuffer_width() - 1;
            if (mouse_y >= (int)boot_info_framebuffer_height()) mouse_y = boot_info_framebuffer_height() - 1;

            mouse_cycle = 0;
            break;
    }
}

int mouse_get_x(void) { return mouse_x; }
int mouse_get_y(void) { return mouse_y; }
int mouse_get_left_button(void) { return mouse_left; }
int mouse_get_right_button(void) { return mouse_right; }
