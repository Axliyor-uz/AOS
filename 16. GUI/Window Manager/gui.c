#include "gui.h"
#include "graphics.h"
#include "terminal.h"
#include "mouse.h"
#include "keyboard.h"
#include "shell.h"
#include "boot_info.h"

/* -----------------------------------------------------------------------
 * Colors  — curated dark-mode palette
 * --------------------------------------------------------------------- */
#define COL_DESKTOP      0x1A1A2E   /* deep navy background               */
#define COL_TOPBAR       0x16213E   /* top panel                           */
#define COL_TOPBAR_TEXT  0xE0E0E0
#define COL_TASKBAR      0x0F3460   /* bottom taskbar                      */
#define COL_TASKBAR_TEXT 0xE0E0E0
#define COL_TASKBAR_BTN  0x533483   /* "Applications" button               */
#define COL_WIN_TITLE    0x2980B9   /* window title bar                    */
#define COL_WIN_BODY     0x1E1E1E   /* terminal body (matches terminal.c)  */
#define COL_WIN_BORDER   0x3A506B
#define COL_WIN_CLOSE    0xE74C3C   /* red close button                    */
#define COL_ICON_BG      0x222244   /* desktop icon backdrop               */
#define COL_ICON_TEXT    0xCCCCCC
#define COL_CURSOR       0xFFFFFF   /* white arrow cursor                  */

/* -----------------------------------------------------------------------
 * Cursor save/restore (pixel-under-cursor buffer)
 * We use a bigger cursor now: 8x12 arrow.
 * --------------------------------------------------------------------- */
#define CURSOR_W  8
#define CURSOR_H  12
static uint32_t cursor_saved[CURSOR_W * CURSOR_H];
static int cursor_saved_x = 0;
static int cursor_saved_y = 0;
static int cursor_saved_valid = 0;

/* Arrow cursor bitmap  (1 = white pixel, 0 = transparent) */
static const uint8_t cursor_bmp[CURSOR_H] = {
    0x80, /* 1....... */
    0xC0, /* 11...... */
    0xE0, /* 111..... */
    0xF0, /* 1111.... */
    0xF8, /* 11111... */
    0xFC, /* 111111.. */
    0xFE, /* 1111111. */
    0xF0, /* 1111.... */
    0xD8, /* 11.11... */
    0x88, /* 1...1... */
    0x0C, /* ....11.. */
    0x04, /* .....1.. */
};

/* -----------------------------------------------------------------------
 * Window state
 * --------------------------------------------------------------------- */
static int  terminal_open   = 0;    /* 1 = window visible */
static int  win_x, win_y;           /* top-left of window (title bar)   */
static int  win_w, win_h;           /* total window size inc. title bar */
#define     TITLE_H  20             /* title bar height                 */

/* Dragging state */
static int  dragging       = 0;
static int  drag_offset_x  = 0;
static int  drag_offset_y  = 0;
static int  prev_left      = 0;     /* debounce for clicks              */

/* Screen metrics */
static uint32_t screen_w, screen_h;

/* -----------------------------------------------------------------------
 * Helpers
 * --------------------------------------------------------------------- */
static inline uint8_t inb(uint16_t port)
{
    uint8_t ret;
    __asm__ volatile ( "inb %1, %0" : "=a"(ret) : "Nd"(port) );
    return ret;
}

static uint32_t read_pixel(uint32_t x, uint32_t y)
{
    if (x >= boot_info_framebuffer_width() || y >= boot_info_framebuffer_height())
        return 0;
    volatile uint8_t* address = (volatile uint8_t*)(uintptr_t)
        (boot_info_framebuffer_address() + y * boot_info_framebuffer_pitch());
    if (boot_info_framebuffer_bpp() == 32)
        return ((volatile uint32_t*)address)[x];
    uint32_t color = 0;
    color |= address[x * 3];
    color |= (address[x * 3 + 1] << 8);
    color |= (address[x * 3 + 2] << 16);
    return color;
}

/* hit-test helpers */
static int hit(int mx, int my, int rx, int ry, int rw, int rh)
{
    return mx >= rx && mx < rx + rw && my >= ry && my < ry + rh;
}

/* simple strlen */
static int slen(const char* s) { int n = 0; while (s[n]) n++; return n; }

/* -----------------------------------------------------------------------
 * Cursor drawing
 * --------------------------------------------------------------------- */
static void erase_cursor(void)
{
    if (!cursor_saved_valid) return;
    for (int y = 0; y < CURSOR_H; y++)
        for (int x = 0; x < CURSOR_W; x++)
            graphics_pixel(cursor_saved_x + x, cursor_saved_y + y,
                           cursor_saved[y * CURSOR_W + x]);
    cursor_saved_valid = 0;
}

static void draw_cursor(int cx, int cy)
{
    erase_cursor();
    cursor_saved_x = cx;
    cursor_saved_y = cy;
    for (int y = 0; y < CURSOR_H; y++)
    {
        for (int x = 0; x < CURSOR_W; x++)
        {
            cursor_saved[y * CURSOR_W + x] = read_pixel(cx + x, cy + y);
            if (cursor_bmp[y] & (1 << (7 - x)))
                graphics_pixel(cx + x, cy + y, COL_CURSOR);
        }
    }
    cursor_saved_valid = 1;
}

/* -----------------------------------------------------------------------
 * Desktop icon drawing
 * --------------------------------------------------------------------- */
static void draw_icon(int cx, int cy, const char* label, const uint8_t* bitmap8)
{
    /* Icon background 36x36 */
    graphics_fill_rect(cx, cy, 36, 36, COL_ICON_BG);
    graphics_draw_rect(cx, cy, 36, 36, 0x444466);

    /* 8x8 bitmap inside, centered, scaled 2x */
    int bx = cx + 2;
    int by = cy + 2;
    for (int r = 0; r < 8; r++)
    {
        uint8_t row = bitmap8[r];
        for (int c = 0; c < 8; c++)
        {
            if (row & (1 << (7 - c)))
            {
                graphics_fill_rect(bx + c * 4, by + r * 4, 4, 4, 0xFFFFFF);
            }
        }
    }

    /* Label below */
    int lw = slen(label) * 6;
    int lx = cx + (36 - lw) / 2;
    if (lx < 0) lx = cx;
    graphics_draw_string(lx, cy + 40, label, COL_ICON_TEXT, 1);
}

/* 8x8 bitmaps for desktop icons */
static const uint8_t icon_terminal[8] = {
    0xFF, /*  ████████  */
    0x81, /*  █      █  */
    0xA1, /*  █ █   ██  */
    0x91, /*  █  █   █  */
    0x89, /*  █   █  █  */
    0x81, /*  █      █  */
    0x81, /*  █      █  */
    0xFF, /*  ████████  */
};

static const uint8_t icon_files[8] = {
    0x7C, /*  .█████..  */
    0x44, /*  .█...█..  */
    0x7E, /*  .██████.  */
    0x42, /*  .█....█.  */
    0x42, /*  .█....█.  */
    0x42, /*  .█....█.  */
    0x42, /*  .█....█.  */
    0x7E, /*  .██████.  */
};

static const uint8_t icon_settings[8] = {
    0x18, /*  ...██...  */
    0x7E, /*  .██████.  */
    0xDB, /*  ██.██.██  */
    0x7E, /*  .██████.  */
    0x7E, /*  .██████.  */
    0xDB, /*  ██.██.██  */
    0x7E, /*  .██████.  */
    0x18, /*  ...██...  */
};

/* -----------------------------------------------------------------------
 * Drawing routines
 * --------------------------------------------------------------------- */
static void draw_topbar(void)
{
    /* Top panel */
    graphics_fill_rect(0, 0, screen_w, 22, COL_TOPBAR);
    graphics_draw_string(8, 6, "UOS", 0xFFFFFF, 1);

    /* Fake time on the right */
    graphics_draw_string(screen_w - 42, 6, "22:10", COL_TOPBAR_TEXT, 1);
}

static void draw_taskbar(void)
{
    uint32_t bar_y = screen_h - 28;
    graphics_fill_rect(0, bar_y, screen_w, 28, COL_TASKBAR);

    /* "Applications" button */
    graphics_fill_rect(4, bar_y + 4, 90, 20, COL_TASKBAR_BTN);
    graphics_draw_rect(4, bar_y + 4, 90, 20, 0x7B68EE);
    graphics_draw_string(10, bar_y + 10, "Applications", 0xFFFFFF, 1);

    /* Terminal button in taskbar (if open) */
    if (terminal_open)
    {
        graphics_fill_rect(100, bar_y + 4, 70, 20, 0x2C3E50);
        graphics_draw_rect(100, bar_y + 4, 70, 20, 0x5A7A9A);
        graphics_draw_string(106, bar_y + 10, "Terminal", 0xFFFFFF, 1);
    }

    /* Monitor icon on far right */
    graphics_draw_string(screen_w - 18, bar_y + 10, "//", 0xBBBBBB, 1);
}

static void draw_desktop_bg(void)
{
    /* Fill the area between top bar and taskbar */
    graphics_fill_rect(0, 22, screen_w, screen_h - 22 - 28, COL_DESKTOP);
}

static void draw_desktop_icons(void)
{
    int ix = 30;
    int iy = 50;
    draw_icon(ix, iy, "Term", icon_terminal);
    draw_icon(ix, iy + 70, "Files", icon_files);
    draw_icon(ix, iy + 140, "Config", icon_settings);
}

static void draw_terminal_window(void)
{
    if (!terminal_open) return;

    /* Shadow */
    graphics_fill_rect(win_x + 3, win_y + 3, win_w, win_h, 0x0A0A14);

    /* Title bar */
    graphics_fill_rect(win_x, win_y, win_w, TITLE_H, COL_WIN_TITLE);
    graphics_draw_string(win_x + 8, win_y + 6, "Terminal", 0xFFFFFF, 1);

    /* Close button [X] */
    int close_x = win_x + win_w - 18;
    int close_y = win_y + 2;
    graphics_fill_rect(close_x, close_y, 16, 16, COL_WIN_CLOSE);
    graphics_draw_char(close_x + 5, close_y + 4, 'X', 0xFFFFFF, 1);

    /* Body border */
    graphics_draw_rect(win_x - 1, win_y - 1, win_w + 2, win_h + 2, COL_WIN_BORDER);

    /* Body (the terminal renders into this) */
    graphics_fill_rect(win_x, win_y + TITLE_H, win_w, win_h - TITLE_H, COL_WIN_BODY);
}

static void redraw_all(void)
{
    draw_desktop_bg();
    draw_topbar();
    draw_desktop_icons();
    draw_terminal_window();
    draw_taskbar();
}

/* -----------------------------------------------------------------------
 * Open / close terminal
 * --------------------------------------------------------------------- */
static void open_terminal(void)
{
    if (terminal_open) return;
    terminal_open = 1;

    /* Center the window */
    win_w = (int)screen_w - 160;
    win_h = (int)screen_h - 100;
    if (win_w < 200) win_w = 200;
    if (win_h < 120) win_h = 120;
    win_x = ((int)screen_w - win_w) / 2;
    win_y = 30;

    redraw_all();

    /* Tell the terminal to render inside the window body */
    terminal_set_bounds(win_x, win_y + TITLE_H, win_w, win_h - TITLE_H);

    terminal_write("UOS 0.1 (Uhliyor Operating System)\n");
    terminal_write("Type 'help' for available commands.\n\n");

    shell_initialize();

    /* Print the shell prompt via a dummy newline */
    terminal_write("uos> ");
}

static void close_terminal(void)
{
    if (!terminal_open) return;
    terminal_open = 0;
    dragging = 0;
    redraw_all();
}

/* -----------------------------------------------------------------------
 * Event processing
 * --------------------------------------------------------------------- */
static void handle_mouse_click(int mx, int my, int left)
{
    /* Detect rising edge (button just pressed) */
    int just_pressed = left && !prev_left;
    int just_released = !left && prev_left;
    prev_left = left;

    /* --- Dragging logic --- */
    if (dragging)
    {
        if (just_released || !left)
        {
            dragging = 0;
        }
        else
        {
            /* Move window */
            int new_x = mx - drag_offset_x;
            int new_y = my - drag_offset_y;

            /* Clamp */
            if (new_x < 0) new_x = 0;
            if (new_y < 22) new_y = 22;
            if (new_x + win_w > (int)screen_w) new_x = (int)screen_w - win_w;
            if (new_y + win_h > (int)screen_h - 28) new_y = (int)screen_h - 28 - win_h;

            if (new_x != win_x || new_y != win_y)
            {
                win_x = new_x;
                win_y = new_y;
                erase_cursor();
                redraw_all();
                terminal_set_bounds(win_x, win_y + TITLE_H, win_w, win_h - TITLE_H);
            }
        }
        return;
    }

    if (!just_pressed) return;

    /* --- Close button --- */
    if (terminal_open)
    {
        int close_x = win_x + win_w - 18;
        int close_y = win_y + 2;
        if (hit(mx, my, close_x, close_y, 16, 16))
        {
            erase_cursor();
            close_terminal();
            return;
        }
    }

    /* --- Title bar drag --- */
    if (terminal_open && hit(mx, my, win_x, win_y, win_w, TITLE_H))
    {
        dragging = 1;
        drag_offset_x = mx - win_x;
        drag_offset_y = my - win_y;
        return;
    }

    /* --- Desktop "Term" icon --- */
    if (hit(mx, my, 30, 50, 36, 50))
    {
        erase_cursor();
        open_terminal();
        return;
    }

    /* --- Taskbar "Applications" button (toggle terminal) --- */
    if (hit(mx, my, 4, (int)screen_h - 28 + 4, 90, 20))
    {
        erase_cursor();
        if (terminal_open)
            close_terminal();
        else
            open_terminal();
        return;
    }
}

/* -----------------------------------------------------------------------
 * Main GUI entry point
 * --------------------------------------------------------------------- */
void gui_start(void)
{
    if (!boot_info_has_framebuffer())
    {
        terminal_write("GUI requires framebuffer graphics.\n");
        return;
    }

    screen_w = boot_info_framebuffer_width();
    screen_h = boot_info_framebuffer_height();

    /* Start with terminal closed — show the desktop */
    terminal_open = 0;
    dragging = 0;
    prev_left = 0;

    /* Draw everything */
    graphics_fill_rect(0, 0, screen_w, screen_h, COL_DESKTOP);
    redraw_all();

    mouse_initialize();
    int mx = mouse_get_x();
    int my = mouse_get_y();
    draw_cursor(mx, my);

    /* Main event loop */
    while (1)
    {
        uint8_t status = inb(0x64);
        if (!(status & 1)) continue;

        uint8_t data = inb(0x60);

        if (status & 0x20)
        {
            /* Mouse byte */
            mouse_handle_byte(data);

            int nmx = mouse_get_x();
            int nmy = mouse_get_y();

            /* Handle clicks */
            int left = mouse_get_left_button();
            handle_mouse_click(nmx, nmy, left);

            /* Redraw cursor if moved */
            if (nmx != mx || nmy != my)
            {
                mx = nmx;
                my = nmy;
                draw_cursor(mx, my);
            }
        }
        else
        {
            /* Keyboard byte */
            int c = keyboard_process_scancode(data);
            if (c != 0 && terminal_open)
            {
                erase_cursor();
                shell_handle_key(c);
                draw_cursor(mx, my);
            }
        }
    }
}
