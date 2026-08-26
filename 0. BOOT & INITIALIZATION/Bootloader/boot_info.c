#include "boot_info.h"
#include "terminal.h"

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289
#define MULTIBOOT_TAG_TYPE_END 0
#define MULTIBOOT_TAG_TYPE_FRAMEBUFFER 8

static uint32_t boot_magic;
static uint32_t boot_address;
static uint32_t boot_total_size;
static uint64_t framebuffer_address;
static uint32_t framebuffer_pitch;
static uint32_t framebuffer_width;
static uint32_t framebuffer_height;
static uint8_t framebuffer_bpp;
static int framebuffer_found;

static void print_hex(uint32_t value)
{
    const char* digits = "0123456789ABCDEF";
    int shift;
    int started = 0;

    for (shift = 28; shift >= 0; shift -= 4)
    {
        uint32_t digit = (value >> shift) & 0xF;

        if (digit != 0 || started || shift == 0)
        {
            terminal_putchar(digits[digit]);
            started = 1;
        }
    }
}

static void print_decimal(uint32_t value)
{
    char digits[10];
    int length = 0;

    if (value == 0)
    {
        terminal_putchar('0');
        return;
    }

    while (value != 0)
    {
        digits[length++] = (char)('0' + value % 10);
        value /= 10;
    }

    while (length > 0)
    {
        terminal_putchar(digits[--length]);
    }
}

void boot_info_initialize(uint32_t magic, uint32_t address)
{
    boot_magic = magic;
    boot_address = address;
    boot_total_size = 0;
    framebuffer_found = 0;

    if (magic != MULTIBOOT2_BOOTLOADER_MAGIC || address == 0)
    {
        return;
    }

    boot_total_size = *(uint32_t*)(uintptr_t)address;
    uint8_t* current = (uint8_t*)(uintptr_t)(address + 8);
    uint8_t* end = (uint8_t*)(uintptr_t)(address + boot_total_size);

    while (current < end)
    {
        uint32_t type = *(uint32_t*)current;
        uint32_t size = *(uint32_t*)(current + 4);

        if (size < 8 || current + size > end)
        {
            break;
        }

        if (type == MULTIBOOT_TAG_TYPE_FRAMEBUFFER && size >= 32)
        {
            framebuffer_address = *(uint64_t*)(current + 8);
            framebuffer_pitch = *(uint32_t*)(current + 16);
            framebuffer_width = *(uint32_t*)(current + 20);
            framebuffer_height = *(uint32_t*)(current + 24);
            framebuffer_bpp = *(uint8_t*)(current + 28);
            framebuffer_found = 1;
        }

        if (type == MULTIBOOT_TAG_TYPE_END)
        {
            break;
        }

        current += (size + 7) & ~7;
    }
}

void boot_info_print(void)
{
    terminal_write("\nBoot environment:\n");
    terminal_write("  Bootloader: GRUB Multiboot2\n");
    terminal_write("  Multiboot magic: ");
    terminal_write(boot_magic == MULTIBOOT2_BOOTLOADER_MAGIC ? "valid\n" : "invalid\n");
    terminal_write("  Info address: 0x");
    print_hex(boot_address);
    terminal_write("\n  Info size: ");
    print_decimal(boot_total_size);
    terminal_write(" bytes\n");
    if (!framebuffer_found)
    {
        terminal_write("  Video mode: VGA text mode (no framebuffer tag)\n\n");
        return;
    }

    terminal_write("  Video mode: framebuffer ");
    print_decimal(framebuffer_width);
    terminal_putchar('x');
    print_decimal(framebuffer_height);
    terminal_putchar('x');
    print_decimal(framebuffer_bpp);
    terminal_write(" bpp\n  Framebuffer address: 0x");
    print_hex((uint32_t)framebuffer_address);
    terminal_write("\n  Framebuffer pitch: ");
    print_decimal(framebuffer_pitch);
    terminal_write(" bytes\n\n");
}

int boot_info_has_framebuffer(void)
{
    return framebuffer_found && (framebuffer_bpp == 24 || framebuffer_bpp == 32);
}

uint64_t boot_info_framebuffer_address(void)
{
    return framebuffer_address;
}

uint32_t boot_info_framebuffer_pitch(void)
{
    return framebuffer_pitch;
}

uint32_t boot_info_framebuffer_width(void)
{
    return framebuffer_width;
}

uint32_t boot_info_framebuffer_height(void)
{
    return framebuffer_height;
}

uint8_t boot_info_framebuffer_bpp(void)
{
    return framebuffer_bpp;
}