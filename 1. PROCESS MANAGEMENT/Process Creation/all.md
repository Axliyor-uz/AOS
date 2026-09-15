| Syscall    | Main purpose                      | Memory                                      | Parent behavior      | Typical use                        |
| ---------- | --------------------------------- | ------------------------------------------- | -------------------- | ---------------------------------- |
| `fork()`   | Create child process              | Separate address space, using copy-on-write | Parent continues     | Normal process creation            |
| `vfork()`  | Fast child creation before `exec` | Temporarily shares parent's memory          | **Parent suspended** | Child immediately calls `execve()` |
| `clone()`  | Flexible process/thread creation  | Controlled by flags                         | Depends on flags     | Threads, containers, namespaces    |
| `clone3()` | Modern version of `clone()`       | Controlled by flags                         | Depends on flags     | Advanced process/thread creation   |
