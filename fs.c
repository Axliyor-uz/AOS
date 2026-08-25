/*
 * fs.c - In-memory Virtual Filesystem for UOS
 *
 * All state lives in a fixed-size node pool (no heap allocation).
 * Root is always node index 0; its parent pointer points to itself.
 */

#include "fs.h"
#include "terminal.h"

/* -----------------------------------------------------------------------
 * Internal types
 * --------------------------------------------------------------------- */

typedef struct
{
    char      name[FS_MAX_NAME];
    fs_type_t type;
    char      content[FS_MAX_CONTENT]; /* files only */
    int       content_len;
    int       children[FS_MAX_CHILDREN]; /* dirs only — indices into pool */
    int       num_children;
    int       parent;  /* index of parent node; root -> root */
    int       used;
} fs_node_t;

#define ROOT 0

static fs_node_t pool[FS_MAX_NODES];
static int       cwd; /* index of current working directory */


/* -----------------------------------------------------------------------
 * Private string helpers  (no libc available)
 * --------------------------------------------------------------------- */

static int fs_strlen(const char* s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

static int fs_streq(const char* a, const char* b)
{
    int i = 0;
    while (a[i] && b[i])
    {
        if (a[i] != b[i]) return 0;
        i++;
    }
    return a[i] == b[i];
}

static void fs_strcpy(char* dst, const char* src, int max)
{
    int i = 0;
    while (src[i] && i < max - 1)
    {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}


/* -----------------------------------------------------------------------
 * Private node helpers
 * --------------------------------------------------------------------- */

/* Allocate an unused slot from the pool; returns index or -1. */
static int alloc_node(void)
{
    for (int i = 0; i < FS_MAX_NODES; i++)
    {
        if (!pool[i].used)
        {
            pool[i].used        = 1;
            pool[i].num_children = 0;
            pool[i].content_len  = 0;
            pool[i].content[0]   = '\0';
            pool[i].name[0]      = '\0';
            return i;
        }
    }
    return -1; /* pool full */
}

/* Create a directory node under parent. */
static int make_dir(int parent, const char* name)
{
    int idx = alloc_node();
    if (idx < 0) return -1;

    fs_strcpy(pool[idx].name, name, FS_MAX_NAME);
    pool[idx].type   = FS_DIR;
    pool[idx].parent = parent;

    if (parent >= 0 && pool[parent].num_children < FS_MAX_CHILDREN)
        pool[parent].children[pool[parent].num_children++] = idx;

    return idx;
}

/* Create a file node under parent with optional initial content. */
static int make_file(int parent, const char* name, const char* content)
{
    int idx = alloc_node();
    if (idx < 0) return -1;

    fs_strcpy(pool[idx].name, name, FS_MAX_NAME);
    pool[idx].type   = FS_FILE;
    pool[idx].parent = parent;

    if (content)
    {
        fs_strcpy(pool[idx].content, content, FS_MAX_CONTENT);
        pool[idx].content_len = fs_strlen(content);
    }

    if (parent >= 0 && pool[parent].num_children < FS_MAX_CHILDREN)
        pool[parent].children[pool[parent].num_children++] = idx;

    return idx;
}

/* Find a direct child of dir by name; returns index or -1. */
static int find_child(int dir, const char* name)
{
    for (int i = 0; i < pool[dir].num_children; i++)
    {
        int child = pool[dir].children[i];
        if (pool[child].used && fs_streq(pool[child].name, name))
            return child;
    }
    return -1;
}

/* Remove child index from dir's children array. */
static void remove_child_ref(int dir, int child)
{
    for (int i = 0; i < pool[dir].num_children; i++)
    {
        if (pool[dir].children[i] == child)
        {
            /* Shift remaining entries left. */
            for (int j = i; j < pool[dir].num_children - 1; j++)
                pool[dir].children[j] = pool[dir].children[j + 1];
            pool[dir].num_children--;
            return;
        }
    }
}


/* -----------------------------------------------------------------------
 * Public API — Lifecycle
 * --------------------------------------------------------------------- */

void fs_initialize(void)
{
    /* Clear pool. */
    for (int i = 0; i < FS_MAX_NODES; i++)
    {
        pool[i].used         = 0;
        pool[i].num_children = 0;
        pool[i].content_len  = 0;
        pool[i].name[0]      = '\0';
        pool[i].content[0]   = '\0';
    }

    /* Root directory (index 0, parent = itself). */
    int root = alloc_node();      /* will be 0 == ROOT */
    pool[root].name[0] = '/';
    pool[root].name[1] = '\0';
    pool[root].type    = FS_DIR;
    pool[root].parent  = root;

    /* boot/ */
    int boot = make_dir(root, "boot");
    make_file(boot, "kernel.bin", "UOS kernel binary v0.1\n");

    /* bin/ */
    int bin = make_dir(root, "bin");
    make_file(bin, "echo",  "[executable: echo]\n");
    make_file(bin, "clear", "[executable: clear]\n");

    /* home/ */
    int home = make_dir(root, "home");
    int user = make_dir(home, "user");
    make_file(user, "hello.txt",
              "Hello, World!\nWelcome to UOS.\n");

    /* config/ */
    int config = make_dir(root, "config");
    make_file(config, "settings",
              "color=white\nresolution=1024x768\nuser=root\n");

    cwd = root;
}


/* -----------------------------------------------------------------------
 * Public API — Navigation
 * --------------------------------------------------------------------- */

void fs_get_path(char* buf, int bufsize)
{
    if (cwd == ROOT)
    {
        buf[0] = '/';
        buf[1] = '\0';
        return;
    }

    /* Walk up from cwd to root, collecting node indices. */
    int stack[16];
    int depth = 0;
    int cur   = cwd;

    while (cur != ROOT && depth < 16)
    {
        stack[depth++] = cur;
        cur = pool[cur].parent;
    }

    /* Build path string root-first. */
    int pos = 0;
    for (int i = depth - 1; i >= 0; i--)
    {
        if (pos < bufsize - 1) buf[pos++] = '/';
        const char* seg = pool[stack[i]].name;
        for (int j = 0; seg[j] && pos < bufsize - 1; j++)
            buf[pos++] = seg[j];
    }
    buf[pos] = '\0';
}

int fs_cd(const char* name)
{
    /* cd / */
    if (name[0] == '/' && name[1] == '\0')
    {
        cwd = ROOT;
        return 0;
    }

    /* cd .. */
    if (name[0] == '.' && name[1] == '.' && name[2] == '\0')
    {
        cwd = pool[cwd].parent; /* root's parent is root */
        return 0;
    }

    /* cd <name> */
    int child = find_child(cwd, name);
    if (child < 0)
    {
        terminal_write("cd: ");
        terminal_write(name);
        terminal_write(": No such directory\n\n");
        return -1;
    }
    if (pool[child].type != FS_DIR)
    {
        terminal_write("cd: ");
        terminal_write(name);
        terminal_write(": Not a directory\n\n");
        return -1;
    }

    cwd = child;
    return 0;
}


/* -----------------------------------------------------------------------
 * Public API — Directory operations
 * --------------------------------------------------------------------- */

void fs_ls(void)
{
    terminal_write("\n");

    if (pool[cwd].num_children == 0)
    {
        terminal_write("(empty)\n\n");
        return;
    }

    for (int i = 0; i < pool[cwd].num_children; i++)
    {
        int child = pool[cwd].children[i];
        if (!pool[child].used) continue;

        terminal_write(pool[child].name);

        if (pool[child].type == FS_DIR)
            terminal_write("/");

        terminal_write("\n");
    }

    terminal_write("\n");
}

int fs_mkdir(const char* name)
{
    if (find_child(cwd, name) >= 0)
    {
        terminal_write("mkdir: ");
        terminal_write(name);
        terminal_write(": Already exists\n\n");
        return -1;
    }

    if (pool[cwd].num_children >= FS_MAX_CHILDREN)
    {
        terminal_write("mkdir: directory is full\n\n");
        return -1;
    }

    if (make_dir(cwd, name) < 0)
    {
        terminal_write("mkdir: filesystem is full\n\n");
        return -1;
    }

    return 0;
}


/* -----------------------------------------------------------------------
 * Public API — File operations
 * --------------------------------------------------------------------- */

int fs_touch(const char* name)
{
    if (find_child(cwd, name) >= 0)
    {
        /* File already exists — that's fine for touch. */
        return 0;
    }

    if (pool[cwd].num_children >= FS_MAX_CHILDREN)
    {
        terminal_write("touch: directory is full\n\n");
        return -1;
    }

    if (make_file(cwd, name, "") < 0)
    {
        terminal_write("touch: filesystem is full\n\n");
        return -1;
    }

    return 0;
}

int fs_cat(const char* name)
{
    int child = find_child(cwd, name);

    if (child < 0)
    {
        terminal_write("cat: ");
        terminal_write(name);
        terminal_write(": No such file\n\n");
        return -1;
    }

    if (pool[child].type == FS_DIR)
    {
        terminal_write("cat: ");
        terminal_write(name);
        terminal_write(": Is a directory\n\n");
        return -2;
    }

    terminal_write("\n");
    terminal_write(pool[child].content);
    terminal_write("\n");

    return 0;
}

int fs_write_file(const char* name, const char* content)
{
    int child = find_child(cwd, name);

    if (child < 0)
    {
        /* Create on write if missing. */
        if (pool[cwd].num_children >= FS_MAX_CHILDREN)
        {
            terminal_write("write: directory is full\n\n");
            return -1;
        }
        child = make_file(cwd, name, "");
        if (child < 0)
        {
            terminal_write("write: filesystem is full\n\n");
            return -1;
        }
    }

    if (pool[child].type == FS_DIR)
    {
        terminal_write("write: ");
        terminal_write(name);
        terminal_write(": Is a directory\n\n");
        return -1;
    }

    fs_strcpy(pool[child].content, content, FS_MAX_CONTENT);
    pool[child].content_len = fs_strlen(content);

    return 0;
}

int fs_remove(const char* name)
{
    int child = find_child(cwd, name);

    if (child < 0)
    {
        terminal_write("rm: ");
        terminal_write(name);
        terminal_write(": No such file or directory\n\n");
        return -1;
    }

    if (pool[child].type == FS_DIR && pool[child].num_children > 0)
    {
        terminal_write("rm: ");
        terminal_write(name);
        terminal_write(": Directory is not empty\n\n");
        return -2;
    }

    remove_child_ref(cwd, child);
    pool[child].used = 0;

    return 0;
}

int fs_read_file(const char* name, char* buffer, int max_len)
{
    int child = find_child(cwd, name);
    if (child < 0) return -1;
    if (pool[child].type != FS_FILE) return -1;

    int len = pool[child].content_len;
    if (len > max_len - 1) len = max_len - 1;

    for (int i = 0; i < len; i++)
        buffer[i] = pool[child].content[i];
    buffer[len] = '\0';
    
    return len;
}
