/*
 * shell.c - AOS Interactive Shell
 */

#include "terminal.h"
#include "keyboard.h"
#include "shell.h"
#include "boot_info.h"
#include "fs.h"
#include "editor.h"
#include "gui.h"

#define INPUT_BUFFER_SIZE 128


static char input_buffer[INPUT_BUFFER_SIZE];

static int input_length = 0;


/* -----------------------------------------------------------------------
 * String helpers
 * --------------------------------------------------------------------- */

/*
 * Compare two strings.
 * Returns 1 if equal, 0 if different.
 */
static int string_equals(const char* a, const char* b)
{
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        if (a[i] != b[i])
            return 0;
        i++;
    }

    return a[i] == b[i];
}

/*
 * Check whether string starts with prefix.
 */
static int string_starts_with(const char* str, const char* prefix)
{
    int i = 0;

    while (prefix[i] != '\0')
    {
        if (str[i] != prefix[i])
            return 0;
        i++;
    }

    return 1;
}

/*
 * Clear input buffer.
 */
static void clear_input_buffer(void)
{
    for (int i = 0; i < INPUT_BUFFER_SIZE; i++)
        input_buffer[i] = '\0';
    input_length = 0;
}


/* -----------------------------------------------------------------------
 * Shell prompt  (shows current VFS path)
 * --------------------------------------------------------------------- */

static void shell_prompt(void)
{
    char path[FS_PATH_BUF];
    fs_get_path(path, FS_PATH_BUF);
    terminal_write("AOS:");
    terminal_write(path);
    terminal_write("> ");
}


/* -----------------------------------------------------------------------
 * Commands
 * --------------------------------------------------------------------- */

/*
 * HELP command.
 */
static void command_help(void)
{
    terminal_write("\nAvailable commands:\n");
    terminal_write("  help                - Show this help\n");
    terminal_write("  clear               - Clear the screen\n");
    terminal_write("  echo <text>         - Print text\n");
    terminal_write("  about               - About AOS\n");
    terminal_write("  version             - Show kernel version\n");
    terminal_write("  hello               - Say hello\n");
    terminal_write("  uname               - Print system information\n");
    terminal_write("  whoami              - Print current user\n");
    terminal_write("  date                - Show system date/time\n");
    terminal_write("  uptime              - Show system uptime\n");
    terminal_write("  video               - Show boot video mode\n");
    terminal_write("  man <cmd>           - Show command manual\n");
    terminal_write("  ls                  - List directory contents\n");
    terminal_write("  pwd                 - Print working directory\n");
    terminal_write("  cd <dir>            - Change directory (.. = up, / = root)\n");
    terminal_write("  cat <file>          - Show file contents\n");
    terminal_write("  mkdir <dir>         - Create a directory\n");
    terminal_write("  touch <file>        - Create an empty file\n");
    terminal_write("  write <file> <text> - Write text into a file\n");
    terminal_write("  rm <name>           - Remove a file or empty directory\n");
    terminal_write("  reboot              - Restart the system\n");
    terminal_write("\n");
}


/*
 * ABOUT command.
 */
static void command_about(void)
{
    terminal_write("\n");
    terminal_write("AOS - Ahliyor Operating System\n");
    terminal_write("Version: 0.1\n");
    terminal_write("Architecture: x86-64\n");
    terminal_write("Kernel: C + Assembly\n");
    terminal_write("Bootloader: GRUB Multiboot2\n");
    terminal_write("Display: boot-selected video mode\n");
    boot_info_print();
    terminal_write("\n");
}


/*
 * VERSION command.
 */
static void command_version(void)
{
    terminal_write("\nAOS kernel v0.1 (x86-64)\n\n");
}


/*
 * HELLO command.
 */
static void command_hello(void)
{
    terminal_write("\nHello from AOS!\n\n");
}


/*
 * UNAME command.
 */
static void command_uname(void)
{
    terminal_write("\nAOS 0.1 x86_64 AOS-Kernel\n\n");
}


/*
 * WHOAMI command.
 */
static void command_whoami(void)
{
    terminal_write("\nroot\n\n");
}


/*
 * DATE command.
 */
static void command_date(void)
{
    terminal_write("\nMon Aug 25 00:00:00 UTC 2026\n\n");
}


/*
 * UPTIME command.
 */
static void command_uptime(void)
{
    terminal_write("\nup 0 minutes, 1 user, load average: 0.00\n\n");
}


/*
 * REBOOT command.
 */
static void command_reboot(void)
{
    terminal_write("\nRebooting...\n");

    __asm__ volatile (
        "cli\n"
        "1:\n"
        "inb $0x64, %%al\n"
        "testb $0x02, %%al\n"
        "jnz 1b\n"
        "movb $0xFE, %%al\n"
        "outb %%al, $0x64\n"
        :
        :
        : "al", "memory"
    );

    while (1)
    {
        __asm__ volatile ("hlt");
    }
}

/*
 * POWEROFF command.
 */
static void command_poweroff(void)
{
    terminal_write("\nPowering off...\n");

    /* Bochs/QEMU ACPI poweroff */
    __asm__ volatile ("outw %1, %0" : : "dN" ((uint16_t)0xB004), "a" ((uint16_t)0x2000));
    /* QEMU debug exit */
    __asm__ volatile ("outw %1, %0" : : "dN" ((uint16_t)0x604), "a" ((uint16_t)0x2000));
    /* VirtualBox ACPI poweroff */
    __asm__ volatile ("outw %1, %0" : : "dN" ((uint16_t)0x4004), "a" ((uint16_t)0x3400));

    __asm__ volatile ("cli");
    while (1)
    {
        __asm__ volatile ("hlt");
    }
}


/*
 * GUI command.
 */
static void command_gui(void)
{
    gui_start();
}

/*
 * ECHO command.
 */
static void command_echo(void)
{
    /* Skip "echo" and any following spaces. */
    int i = 4;
    while (input_buffer[i] == ' ') i++;

    terminal_write("\n");
    while (input_buffer[i] != '\0')
    {
        terminal_putchar(input_buffer[i]);
        i++;
    }
    terminal_write("\n\n");
}


/*
 * LS command — delegates to VFS.
 */
static void command_ls(void)
{
    fs_ls();
}


/*
 * PWD command — uses VFS path.
 */
static void command_pwd(void)
{
    char path[FS_PATH_BUF];
    fs_get_path(path, FS_PATH_BUF);
    terminal_write("\n");
    terminal_write(path);
    terminal_write("\n\n");
}


/*
 * CD command.
 * Usage: cd <dir>   |  cd ..  |  cd /
 */
static void command_cd(void)
{
    /* Skip "cd" and spaces. */
    int i = 2;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        /* bare "cd" — go to root */
        fs_cd("/");
        return;
    }

    /* Collect the directory name token. */
    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    terminal_write("\n");
    fs_cd(name);
}


/*
 * CAT command — delegates to VFS.
 * Usage: cat <file>
 */
static void command_cat(void)
{
    /* Skip "cat" and spaces. */
    int i = 3;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        terminal_write("\nUsage: cat <file>\n\n");
        return;
    }

    /* Collect filename. */
    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    fs_cat(name);
}


/*
 * MKDIR command — delegates to VFS.
 * Usage: mkdir <dir>
 */
static void command_mkdir(void)
{
    /* Skip "mkdir" and spaces. */
    int i = 5;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        terminal_write("\nUsage: mkdir <directory>\n\n");
        return;
    }

    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    terminal_write("\n");
    if (fs_mkdir(name) == 0)
        terminal_write("\n");
}


/*
 * TOUCH command — delegates to VFS.
 * Usage: touch <file>
 */
static void command_touch(void)
{
    /* Skip "touch" and spaces. */
    int i = 5;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        terminal_write("\nUsage: touch <file>\n\n");
        return;
    }

    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    terminal_write("\n");
    if (fs_touch(name) == 0)
        terminal_write("\n");
}

/*
 * OPEN command — open file in full screen editor.
 * Usage: open <file>
 */
static void command_open(void)
{
    /* Skip "open" and spaces. */
    int i = 4;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        terminal_write("\nUsage: open <file>\n\n");
        return;
    }

    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    editor_start(name);
}


/*
 * WRITE command — writes text into a file via VFS.
 * Usage: write <file> <text ...>
 */
static void command_write(void)
{
    /* Skip "write" and spaces. */
    int i = 5;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        terminal_write("\nUsage: write <file> <text>\n\n");
        return;
    }

    /* Collect filename. */
    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    /* Skip space(s) between filename and content. */
    while (input_buffer[i] == ' ') i++;

    /* Rest of line is content. */
    const char* content = &input_buffer[i];

    terminal_write("\n");
    if (fs_write_file(name, content) == 0)
        terminal_write("\n");
}


/*
 * RM command — removes a file or empty directory via VFS.
 * Usage: rm <name>
 */
static void command_rm(void)
{
    /* Skip "rm" and spaces. */
    int i = 2;
    while (input_buffer[i] == ' ') i++;

    if (input_buffer[i] == '\0')
    {
        terminal_write("\nUsage: rm <file|directory>\n\n");
        return;
    }

    char name[FS_MAX_NAME];
    int j = 0;
    while (input_buffer[i] != '\0' && input_buffer[i] != ' ' &&
           j < FS_MAX_NAME - 1)
    {
        name[j++] = input_buffer[i++];
    }
    name[j] = '\0';

    terminal_write("\n");
    if (fs_remove(name) == 0)
        terminal_write("\n");
}


/*
 * MAN command.
 */
static void command_man(void)
{
    int i = 3;
    while (input_buffer[i] == ' ') i++;

    terminal_write("\n");

    if (input_buffer[i] == '\0')
    {
        terminal_write("Usage: man <command>\n");
        terminal_write("Commands: help clear echo about version hello uname whoami\n");
        terminal_write("          date uptime video man ls pwd cd cat mkdir touch\n");
        terminal_write("          write rm reboot\n\n");
        return;
    }

    /* ---- per-command manual entries ---- */

    if (string_equals(&input_buffer[i], "help"))
    { terminal_write("help - Show all available commands.\n\n"); return; }

    if (string_equals(&input_buffer[i], "clear"))
    { terminal_write("clear - Clear the terminal screen.\n\n"); return; }

    if (string_equals(&input_buffer[i], "echo"))
    { terminal_write("echo <text> - Print text to the terminal.\n\n"); return; }

    if (string_equals(&input_buffer[i], "about"))
    { terminal_write("about - Show information about AOS.\n\n"); return; }

    if (string_equals(&input_buffer[i], "version"))
    { terminal_write("version - Show the AOS kernel version.\n\n"); return; }

    if (string_equals(&input_buffer[i], "hello"))
    { terminal_write("hello - Print a greeting.\n\n"); return; }

    if (string_equals(&input_buffer[i], "uname"))
    { terminal_write("uname - Print system name and architecture.\n\n"); return; }

    if (string_equals(&input_buffer[i], "whoami"))
    { terminal_write("whoami - Print the current user name.\n\n"); return; }

    if (string_equals(&input_buffer[i], "date"))
    { terminal_write("date - Show the current system date and time.\n\n"); return; }

    if (string_equals(&input_buffer[i], "uptime"))
    { terminal_write("uptime - Show how long the system has been running.\n\n"); return; }

    if (string_equals(&input_buffer[i], "video"))
    { terminal_write("video - Show the boot environment and video mode.\n\n"); return; }

    if (string_equals(&input_buffer[i], "man"))
    { terminal_write("man <command> - Show help for a command.\n\n"); return; }

    if (string_equals(&input_buffer[i], "ls"))
    { terminal_write("ls - List the contents of the current directory.\n\n"); return; }

    if (string_equals(&input_buffer[i], "pwd"))
    { terminal_write("pwd - Print the current working directory path.\n\n"); return; }

    if (string_equals(&input_buffer[i], "cd"))
    { terminal_write("cd <dir> - Change directory. Use '..' to go up, '/' for root.\n\n"); return; }

    if (string_equals(&input_buffer[i], "cat"))
    { terminal_write("cat <file> - Print the contents of a file.\n\n"); return; }

    if (string_equals(&input_buffer[i], "mkdir"))
    { terminal_write("mkdir <dir> - Create a new directory in the current location.\n\n"); return; }

    if (string_equals(&input_buffer[i], "touch"))
    { terminal_write("touch <file> - Create an empty file in the current location.\n\n"); return; }

    if (string_equals(&input_buffer[i], "write"))
    { terminal_write("write <file> <text> - Write (overwrite) text into a file.\n\n"); return; }

    if (string_equals(&input_buffer[i], "rm"))
    { terminal_write("rm <name> - Remove a file or an empty directory.\n\n"); return; }

    if (string_equals(&input_buffer[i], "reboot"))
    { terminal_write("reboot - Restart the system.\n\n"); return; }

    terminal_write("No manual entry for ");
    terminal_write(&input_buffer[i]);
    terminal_write(".\n\n");
}


/* -----------------------------------------------------------------------
 * Command dispatch
 * --------------------------------------------------------------------- */

static void execute_command(void)
{
    if (input_length == 0)
        return;

    /* help */
    if (string_equals(input_buffer, "help"))
    { command_help(); return; }

    /* clear */
    if (string_equals(input_buffer, "clear"))
    { terminal_clear(); return; }

    /* about */
    if (string_equals(input_buffer, "about"))
    { command_about(); return; }

    /* version */
    if (string_equals(input_buffer, "version"))
    { command_version(); return; }

    /* hello */
    if (string_equals(input_buffer, "hello"))
    { command_hello(); return; }

    /* uname */
    if (string_equals(input_buffer, "uname") ||
        (string_starts_with(input_buffer, "uname") && input_buffer[5] == ' '))
    { command_uname(); return; }

    /* whoami */
    if (string_equals(input_buffer, "whoami"))
    { command_whoami(); return; }

    /* date */
    if (string_equals(input_buffer, "date"))
    { command_date(); return; }

    /* uptime */
    if (string_equals(input_buffer, "uptime"))
    { command_uptime(); return; }

    /* video */
    if (string_equals(input_buffer, "video"))
    { boot_info_print(); return; }

    /* reboot */
    if (string_equals(input_buffer, "reboot"))
    { command_reboot(); return; }

    /* poweroff */
    if (string_equals(input_buffer, "poweroff") || string_equals(input_buffer, "shutdown"))
    { command_poweroff(); return; }

    /* man */
    if (string_equals(input_buffer, "man") ||
        (string_starts_with(input_buffer, "man") && input_buffer[3] == ' '))
    { command_man(); return; }

    /* echo */
    if (string_starts_with(input_buffer, "echo") &&
        (input_buffer[4] == '\0' || input_buffer[4] == ' '))
    { command_echo(); return; }

    /* ls */
    if (string_equals(input_buffer, "ls"))
    { command_ls(); return; }

    /* pwd */
    if (string_equals(input_buffer, "pwd"))
    { command_pwd(); return; }

    /* cd */
    if (string_equals(input_buffer, "cd") ||
        (string_starts_with(input_buffer, "cd") && input_buffer[2] == ' '))
    { command_cd(); return; }

    /* cat */
    if (string_equals(input_buffer, "cat") ||
        (string_starts_with(input_buffer, "cat") && input_buffer[3] == ' '))
    { command_cat(); return; }

    /* mkdir */
    if (string_equals(input_buffer, "mkdir") ||
        (string_starts_with(input_buffer, "mkdir") && input_buffer[5] == ' '))
    { command_mkdir(); return; }

    /* touch */
    if (string_equals(input_buffer, "touch") ||
        (string_starts_with(input_buffer, "touch") && input_buffer[5] == ' '))
    { command_touch(); return; }

    /* write */
    if (string_equals(input_buffer, "write") ||
        (string_starts_with(input_buffer, "write") && input_buffer[5] == ' '))
    { command_write(); return; }

    /* open */
    if (string_equals(input_buffer, "open") ||
        (string_starts_with(input_buffer, "open") && input_buffer[4] == ' '))
    { command_open(); return; }

    /* rm */
    if (string_equals(input_buffer, "rm") ||
        (string_starts_with(input_buffer, "rm") && input_buffer[2] == ' '))
    { command_rm(); return; }

    /* gui */
    if (string_equals(input_buffer, "gui"))
    { command_gui(); return; }

    /* Unknown */
    terminal_write("\nUnknown command: ");
    terminal_write(input_buffer);
    terminal_write("\nType 'help' for available commands.\n\n");
}


/* -----------------------------------------------------------------------
 * Shell lifecycle
 * --------------------------------------------------------------------- */

void shell_initialize(void)
{
    clear_input_buffer();
    fs_initialize();
}

void shell_handle_key(int c)
{
    /*
     * ENTER
     */
    if (c == '\n')
    {
        terminal_write("\n");
        execute_command();
        clear_input_buffer();
        shell_prompt();
        return;
    }

    /*
     * BACKSPACE
     */
    if (c == '\b')
    {
        if (input_length > 0)
        {
            input_length--;
            input_buffer[input_length] = '\0';
            terminal_backspace();
        }
        return;
    }

    /*
     * ZOOM IN  —  '+' (Shift+=)
     * ZOOM OUT —  '-'
     *
     * Intercept before the character enters the input buffer.
     * Clear the line, zoom, then reprint the prompt + current buffer.
     */
    if (c == '+')
    {
        terminal_zoom_in();
        shell_prompt();
        for (int i = 0; i < input_length; i++)
            terminal_putchar(input_buffer[i]);
        return;
    }
    if (c == '-')
    {
        terminal_zoom_out();
        shell_prompt();
        for (int i = 0; i < input_length; i++)
            terminal_putchar(input_buffer[i]);
        return;
    }

    /*
     * NORMAL CHARACTERS
     */
    if (c >= 32 && c < 127)
    {
        if (input_length < INPUT_BUFFER_SIZE - 1)
        {
            input_buffer[input_length] = (char)c;
            input_length++;
            input_buffer[input_length] = '\0';
            terminal_putchar((char)c);
        }
    }
}

void shell_run(void)
{
    shell_initialize();

    terminal_write("AOS 0.1 (Ahliyor Operating System)\n");
    terminal_write("Kernel: AOS-Kernel x86-64\n");
    terminal_write("\n");
    terminal_write("Welcome to AOS. Type 'help' to see available commands.\n");
    terminal_write("\n");

    shell_prompt();


    while (1)
    {
        int c = keyboard_getchar();
        shell_handle_key(c);
    }
}