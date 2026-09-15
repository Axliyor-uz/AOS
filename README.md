# 1.OS

A from-scratch x86_64 operating system, paired with a full topic-by-topic
reference/scaffold for learning OS internals.

## What's here

The repository has two layers:

1. **A real, buildable kernel** (root directory) — a minimal multiboot2
   kernel with a VGA terminal, keyboard driver, in-memory file system, a
   shell, a text editor, and a mouse-driven GUI.
2. **A curriculum scaffold** (the `0.` – `19.` numbered directories) — one
   directory per OS subsystem, each broken into its constituent sub-topics,
   used to organize notes, alternate-language implementations, and
   security attack/defense exercises for that subsystem.

## Building and running the kernel

Requires `nasm`, `gcc`, `ld`, `grub-mkrescue`, and `qemu-system-x86_64`.

```sh
make            # build myos.iso
make run        # boot it in QEMU
make run-kvm    # boot it in QEMU with KVM acceleration
make check      # verify the kernel is a valid multiboot2 image
make usb DEV=/dev/sdX   # write the ISO to a USB drive (destructive)
make clean      # remove build artifacts
```

The kernel boots straight into a shell. Supported commands include `help`,
`clear`, `echo`, `about`, `version`, `hello`, `uname`, `whoami`, `date`,
`uptime`, `video`, `man`, `ls`, `pwd`, `cd`, `cat`, `mkdir`, `touch`,
`write`, `open`, `rm`, `gui`, `reboot`, and `shutdown`.

Core source files (root directory):

| File(s) | Purpose |
|---|---|
| `boot.asm`, `linker.ld`, `grub.cfg` | Multiboot2 entry point and link/boot config |
| `kernel.c` | Kernel entry (`kernel_main`) |
| `boot_info.c/.h` | Parses the multiboot2 info structure |
| `terminal.c/.h` | VGA text-mode terminal driver |
| `keyboard.c/.h` | PS/2 keyboard driver |
| `fs.c/.h` | In-memory file system |
| `shell.c/.h` | Command-line shell |
| `editor.c/.h` | Text editor |
| `graphics.c/.h`, `mouse.c/.h`, `gui.c/.h` | Framebuffer graphics, mouse driver, GUI |
| `interrupts.asm`, `idt.h`, `tss.h`, `switch.asm` | Interrupt handling and context switching |
| `syscall.c/.h/.asm` | System call interface |
| `fork()`, `clone()`, `vfork()`, `wait()`, `waitpid()` (`.c`/`.asm`) | Process-creation primitives |

## The topic scaffold (`0.` – `19.`)

Each numbered top-level directory covers one OS subsystem:

```
0.  BOOT & INITIALIZATION
1.  PROCESS MANAGEMENT
2.  CPU MANAGEMENT
3.  MEMORY MANAGEMENT
4.  FILE SYSTEM
5.  DEVICE MANAGEMENT
6.  I/O MANAGEMENT
7.  IPC
8.  NETWORKING
9.  USER & ACCOUNT MANAGEMENT
10. SECURITY
11. SECURITY ATTACKS
12. SECURITY DEFENSE
13. SYSTEM CALL INTERFACE
14. SHELL
15. YOUR OWN COMMANDS
16. GUI
17. STORAGE
18. VIRTUALIZATION
19. KERNEL ARCHITECTURE
```

Within each subsystem directory, sub-topics (e.g. `Bootloader`, `GDT`,
`Real Mode` under `0. BOOT & INITIALIZATION`) share a common layout:

- `AI/Agents/` and `AI/Models/` — stub agents and models (process,
  scheduler, security / anomaly, process, scheduling) for experimenting
  with AI-assisted OS behavior for that sub-topic.
- `Commands/` — a reference implementation of a related shell command,
  in Python and Rust.
- `Kernel/` — C reference implementation for that sub-topic.
- `Security/Attacks/` and `Security/Defense/` — a paired attack
  demonstration (with test/README) and its corresponding mitigation.
- `System Calls/` — the related syscall(s), in Python and Rust.

Most of these files are currently empty placeholders — the scaffold marks
where each piece belongs rather than fully implementing it.

## Repository status

The working tree is mid-restructure: many nested files under this scaffold
were recently deleted from git while equivalently-named files were added
at the repository root. Run `git status` before assuming either layout is
final.
