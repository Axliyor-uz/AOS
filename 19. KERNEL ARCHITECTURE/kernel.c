#include "terminal.h"
#include "shell.h"
#include "boot_info.h"

void kernel_main(uint32_t multiboot_magic, uint32_t multiboot_info_address)
{
    boot_info_initialize(multiboot_magic, multiboot_info_address);

    /*
     * Initialize VGA terminal.
     */
    terminal_initialize();

    /*
     * Start shell.
     */
    shell_run();

    /*
     * Should never reach here.
     */
    while (1)
    {
        __asm__ volatile ("hlt");
    }
}