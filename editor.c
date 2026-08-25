#include "editor.h"
#include "terminal.h"
#include "keyboard.h"
#include "fs.h"

/* Max file size is 1024 as per fs.h */
#define EDITOR_MAX_BUF 1024

static char editor_buf[EDITOR_MAX_BUF];
static int  editor_len = 0;
static int  editor_cursor = 0;
static char editor_filename[FS_MAX_NAME];

/* Helper to copy string */
static void my_strcpy(char* dest, const char* src, int max)
{
    int i = 0;
    while (src[i] && i < max - 1)
    {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

static void editor_draw_status(void)
{
    /* We don't have a direct cursor positioning API easily without modifying terminal.c, 
       so we will just redraw the entire screen on every keypress for simplicity. */
    terminal_clear();
    
    /* Draw text */
    for (int i = 0; i < editor_len; i++)
    {
        if (i == editor_cursor)
        {
            /* Simple cursor representation */
            terminal_putchar('_'); 
        }
        terminal_putchar(editor_buf[i]);
    }
    if (editor_cursor == editor_len)
    {
        terminal_putchar('_'); /* Cursor at the end */
    }
    
    /* Draw status bar at the bottom */
    terminal_write("\n\n--- [Ctrl+S: Save]  [Ctrl+X: Exit] ---\n");
    terminal_write("File: ");
    terminal_write(editor_filename);
    terminal_write("\n");
}

void editor_start(const char* filename)
{
    my_strcpy(editor_filename, filename, FS_MAX_NAME);
    
    /* Read file */
    int bytes = fs_read_file(filename, editor_buf, EDITOR_MAX_BUF);
    if (bytes >= 0)
    {
        editor_len = bytes;
    }
    else
    {
        editor_len = 0;
    }
    editor_cursor = editor_len;
    
    editor_draw_status();
    
    while (1)
    {
        int c = keyboard_getchar();
        
        if (c == KEY_CTRL_X || c == KEY_CTRL_Q)
        {
            /* Exit */
            terminal_clear();
            return;
        }
        else if (c == KEY_CTRL_S)
        {
            /* Save */
            editor_buf[editor_len] = '\0';
            fs_write_file(editor_filename, editor_buf);
        }
        else if (c == KEY_LEFT)
        {
            if (editor_cursor > 0) editor_cursor--;
        }
        else if (c == KEY_RIGHT)
        {
            if (editor_cursor < editor_len) editor_cursor++;
        }
        else if (c == KEY_HOME)
        {
            editor_cursor = 0;
        }
        else if (c == KEY_END)
        {
            editor_cursor = editor_len;
        }
        else if (c == '\b')
        {
            if (editor_cursor > 0)
            {
                for (int i = editor_cursor; i < editor_len; i++)
                {
                    editor_buf[i - 1] = editor_buf[i];
                }
                editor_cursor--;
                editor_len--;
            }
        }
        else if ((c < 128 && c >= 32) || c == '\n' || c == '\t')
        {
            if (editor_len < EDITOR_MAX_BUF - 1)
            {
                /* Insert character */
                for (int i = editor_len; i > editor_cursor; i--)
                {
                    editor_buf[i] = editor_buf[i - 1];
                }
                editor_buf[editor_cursor] = (char)c;
                editor_cursor++;
                editor_len++;
            }
        }
        
        editor_draw_status();
    }
}
