#ifndef FS_H
#define FS_H

/*
 * fs.h - In-memory Virtual Filesystem for AOS
 *
 * Provides a simple tree-based filesystem backed by a static node pool.
 * No dynamic memory allocation is used.
 *
 * Layout after fs_initialize():
 *
 *   /
 *   ├── boot/
 *   │    └── kernel.bin
 *   ├── bin/
 *   │    ├── echo
 *   │    └── clear
 *   ├── home/
 *   │    └── user/
 *   │         └── hello.txt
 *   └── config/
 *        └── settings
 */

#define FS_MAX_NAME      32
#define FS_MAX_NODES     64
#define FS_MAX_CHILDREN  16
#define FS_MAX_CONTENT   1024
#define FS_PATH_BUF      128

typedef enum { FS_FILE = 0, FS_DIR = 1 } fs_type_t;


/* -----------------------------------------------------------------------
 * Lifecycle
 * --------------------------------------------------------------------- */

/* Initialise the VFS and populate the default tree. */
void fs_initialize(void);


/* -----------------------------------------------------------------------
 * Navigation
 * --------------------------------------------------------------------- */

/* Fill buf with the absolute path of the current working directory. */
void fs_get_path(char* buf, int bufsize);

/* Change into a child directory, "..", or "/" (root).
 * Returns 0 on success, -1 on error. */
int fs_cd(const char* name);


/* -----------------------------------------------------------------------
 * Directory operations
 * --------------------------------------------------------------------- */

/* Print contents of the current directory to the terminal. */
void fs_ls(void);

/* Create a new directory inside the cwd.
 * Returns 0 on success, -1 on error. */
int fs_mkdir(const char* name);


/* -----------------------------------------------------------------------
 * File operations
 * --------------------------------------------------------------------- */

/* Create an empty file in the cwd.
 * Returns 0 on success, -1 on error. */
int fs_touch(const char* name);

/* Print the contents of a file in the cwd to the terminal.
 * Returns 0 on success, -1 if not found, -2 if it is a directory. */
int fs_cat(const char* name);

/* Write (overwrite) content into a file in the cwd.
 * Creates the file if it does not exist.
 * Returns 0 on success, -1 on error. */
int fs_write_file(const char* name, const char* content);

/* Read contents of a file into buffer. Returns number of bytes read, or -1 on error. */
int fs_read_file(const char* name, char* buffer, int max_len);

/* Remove a file (or an empty directory) in the cwd.
 * Returns 0 on success, -1 if not found, -2 if dir is not empty. */
int fs_remove(const char* name);

#endif /* FS_H */
