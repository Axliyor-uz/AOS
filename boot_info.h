#ifndef BOOT_INFO_H
#define BOOT_INFO_H

#include <stdint.h>

void boot_info_initialize(uint32_t magic, uint32_t address);
void boot_info_print(void);
int boot_info_has_framebuffer(void);
uint64_t boot_info_framebuffer_address(void);
uint32_t boot_info_framebuffer_pitch(void);
uint32_t boot_info_framebuffer_width(void);
uint32_t boot_info_framebuffer_height(void);
uint8_t boot_info_framebuffer_bpp(void);

#endif