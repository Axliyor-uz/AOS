; boot.asm
; x86-64 kernel entry using GRUB Multiboot2

DEFAULT REL

BITS 32
section .multiboot
align 8

multiboot_header:

    dd 0xE85250D6
    dd 0
    dd multiboot_header_end - multiboot_header
    dd -(0xE85250D6 + 0 + (multiboot_header_end - multiboot_header))

    ; Framebuffer tag
    align 8, db 0
    dw 5
    dw 0
    dd 20

    dd 1024       ; width
    dd 768        ; height
    dd 32         ; depth

    ; End tag
    align 8, db 0
    dw 0
    dw 0
    dd 8

multiboot_header_end:


section .text
global _start
extern kernel_main
./hello > output.txt
diff -u <(printf 'Hello, world!\n') output.txt

_start:
    cmp eax, 0x36D76289
    jne no_multiboot

    mov [multiboot_magic], eax
    mov [multiboot_info_address], ebx

    ; --------------------------------------------------
    ; Set up stack
    ; --------------------------------------------------

    mov esp, stack_top

    ; --------------------------------------------------
    ; Check CPUID
    ; --------------------------------------------------

    call check_cpuid
    cmp eax, 0
    je no_cpuid

    ; --------------------------------------------------
    ; Check long mode support
    ; --------------------------------------------------

    call check_long_mode
    cmp eax, 0
    je no_long_mode

    ; --------------------------------------------------
    ; Create page tables — identity-map first 4 GB
    ; using 2 MB huge pages.
    ;
    ; PML4[0] -> pdpt_table
    ; PDPT[0..3] -> pd_table_0 .. pd_table_3
    ; Each PD has 512 entries x 2 MB = 1 GB per PD
    ; 4 PDs = 4 GB total
    ; --------------------------------------------------

    ; PML4[0] -> PDPT
    mov eax, pdpt_table
    or eax, 0x07            ; present + writable + user
    mov [pml4_table], eax

    ; PDPT[0] -> pd_table_0 (Kernel space 0-1GB)
    mov eax, pd_table_0
    or eax, 0x07            ; present + writable + user (permissions restricted at PD level)
    mov [pdpt_table], eax

    ; PDPT[1] -> pd_table_1 (User space 1-2GB)
    mov eax, pd_table_1
    or eax, 0x07            ; present + writable + user
    mov [pdpt_table + 8], eax

    ; PDPT[2] -> pd_table_2 (User space 2-3GB)
    mov eax, pd_table_2
    or eax, 0x07            ; present + writable + user
    mov [pdpt_table + 16], eax

    ; PDPT[3] -> pd_table_3 (User space 3-4GB)
    mov eax, pd_table_3
    or eax, 0x07            ; present + writable + user
    mov [pdpt_table + 24], eax

    ; Fill each page directory with 512 entries of 2 MB huge pages
    ; pd_table_0: maps 0x00000000 - 0x3FFFFFFF (0 GB - 1 GB)
    mov edi, pd_table_0
    mov eax, 0x00000083      ; present + writable + huge + SUPERVISOR ONLY
    mov ecx, 512
.fill_pd0:
    mov [edi], eax
    add eax, 0x00200000      ; next 2 MB
    add edi, 8
    loop .fill_pd0

    ; pd_table_1: maps 0x40000000 - 0x7FFFFFFF (1 GB - 2 GB)
    mov edi, pd_table_1
    mov eax, 0x40000087      ; present + writable + huge + USER
    mov ecx, 512
.fill_pd1:
    mov [edi], eax
    add eax, 0x00200000
    add edi, 8
    loop .fill_pd1

    ; pd_table_2: maps 0x80000000 - 0xBFFFFFFF (2 GB - 3 GB)
    mov edi, pd_table_2
    mov eax, 0x80000087      ; present + writable + huge + USER
    mov ecx, 512
.fill_pd2:
    mov [edi], eax
    add eax, 0x00200000
    add edi, 8
    loop .fill_pd2

    ; pd_table_3: maps 0xC0000000 - 0xFFFFFFFF (3 GB - 4 GB)
    mov edi, pd_table_3
    mov eax, 0xC0000087      ; present + writable + huge + USER
    mov ecx, 512
.fill_pd3:
    mov [edi], eax
    add eax, 0x00200000
    add edi, 8
    loop .fill_pd3

    ; --------------------------------------------------
    ; Load PML4
    ; --------------------------------------------------

    mov eax, pml4_table
    mov cr3, eax

    ; --------------------------------------------------
    ; Enable PAE
    ; --------------------------------------------------

    mov eax, cr4
    or eax, 1 << 5
    mov cr4, eax

    ; --------------------------------------------------
    ; Enable Long Mode using EFER MSR
    ; --------------------------------------------------

    mov ecx, 0xC0000080        ; IA32_EFER
    rdmsr

    or eax, 1 << 8             ; LME

    wrmsr

    ; --------------------------------------------------
    ; Enable paging
    ; --------------------------------------------------

    mov eax, cr0
    or eax, 1 << 31            ; PG
    mov cr0, eax

    ; --------------------------------------------------
    ; Load 64-bit GDT
    ; --------------------------------------------------

    lgdt [gdt64.pointer]

    ; --------------------------------------------------
    ; Jump to 64-bit code
    ; --------------------------------------------------

    jmp gdt64.code:long_mode_start


; ======================================================
; 64-bit code
; ======================================================

BITS 64

long_mode_start:

    ; Set data segments

    mov ax, gdt64.data

    mov ds, ax
    mov es, ax
    mov ss, ax

    ; Reset stack

    mov rsp, stack_top

    ; Clear direction flag

    cld

    ; Call C kernel

    mov edi, [rel multiboot_magic]
    mov esi, [rel multiboot_info_address]
    call kernel_main

.hang:
    cli
    hlt
    jmp .hang


; ======================================================
; Check CPUID
; ======================================================

BITS 32

check_cpuid:

    pushfd

    pop eax
    mov ecx, eax

    xor eax, 1 << 21

    push eax
    popfd

    pushfd
    pop eax

    xor eax, ecx
    jz .no

    mov eax, 1
    ret

.no:
    xor eax, eax
    ret


; ======================================================
; Check Long Mode
; ======================================================

check_long_mode:

    ; Check extended CPUID functions

    mov eax, 0x80000000
    cpuid

    cmp eax, 0x80000001
    jb .no

    ; Check long mode bit

    mov eax, 0x80000001
    cpuid

    test edx, 1 << 29
    jz .no

    mov eax, 1
    ret

.no:
    xor eax, eax
    ret


; ======================================================
; Error messages
; ======================================================

no_multiboot:

    mov esi, msg_no_multiboot
    call print_error

.hang:
    cli
    hlt
    jmp .hang

no_cpuid:

    mov esi, msg_no_cpuid
    call print_error

.hang:
    cli
    hlt
    jmp .hang


no_long_mode:

    mov esi, msg_no_long_mode
    call print_error

.hang:
    cli
    hlt
    jmp .hang


print_error:

    mov edi, 0xB8000

.loop:

    lodsb

    test al, al
    jz .done

    mov ah, 0x4F

    stosw

    jmp .loop

.done:

    ret


; ======================================================
; GDT
; ======================================================

section .data

align 8

global gdt64
gdt64:

    dq 0

.code equ $ - gdt64

    ; Kernel Code segment
    dw 0
    dw 0
    db 0
    db 10011010b
    db 10101111b
    db 0

.data equ $ - gdt64

    ; Kernel Data segment
    dw 0
    dw 0
    db 0
    db 10010010b
    db 00000000b
    db 0

.user_data equ $ - gdt64

    ; User Data segment
    dw 0
    dw 0
    db 0
    db 11110010b  ; DPL=3
    db 00000000b
    db 0

.user_code equ $ - gdt64

    ; User Code segment
    dw 0
    dw 0
    db 0
    db 11111010b  ; DPL=3
    db 10101111b
    db 0

.tss equ $ - gdt64

    ; TSS descriptor (16 bytes in 64-bit mode)
    dw 103        ; Limit (sizeof(tss) - 1)
    dw 0          ; Base (low 16 bits)
    db 0          ; Base (mid 8 bits)
    db 10001001b  ; Access: Present=1, DPL=0, Type=9 (64-bit TSS available)
    db 0          ; Flags + Limit (high 4 bits)
    db 0          ; Base (high 8 bits)
    dd 0          ; Base (upper 32 bits)
    dd 0          ; Reserved

.pointer:

    dw $ - gdt64 - 1
    dd gdt64


section .data

msg_no_multiboot:
    db "ERROR: Multiboot2 boot required", 0

msg_no_cpuid:
    db "ERROR: CPUID not supported", 0

msg_no_long_mode:
    db "ERROR: x86-64 long mode not supported", 0


; ======================================================
; Page tables
; ======================================================

section .bss

align 8

multiboot_info:
    resq 1

multiboot_magic:
    resd 1

multiboot_info_address:
    resd 1

alignb 4096

pml4_table:
    resb 4096

pdpt_table:
    resb 4096

pd_table_0:
    resb 4096

pd_table_1:
    resb 4096

pd_table_2:
    resb 4096

pd_table_3:
    resb 4096


; ======================================================
; Kernel stack
; ======================================================

alignb 16

stack_bottom:
    resb 16384

global stack_top
stack_top:

