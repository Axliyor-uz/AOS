ASM=nasm
CC=gcc
LD=ld
GRUB=grub-mkrescue

QEMU=env -u GTK_PATH /usr/bin/qemu-system-x86_64

INCLUDES = -I"0. BOOT & INITIALIZATION/Bootloader" \
           -I"4. FILE SYSTEM" \
           -I"5. DEVICE MANAGEMENT/Display" \
           -I"5. DEVICE MANAGEMENT/Keyboard" \
           -I"5. DEVICE MANAGEMENT/Mouse" \
           -I"14. SHELL" \
           -I"16. GUI/Applications" \
           -I"16. GUI/Graphics Driver" \
           -I"16. GUI/Window Manager"

CFLAGS=-m64 \
       -ffreestanding \
       -fno-pie \
       -fno-stack-protector \
       -mno-red-zone \
       -mno-mmx \
       -mno-sse \
       -mno-sse2 \
       -Wall \
       -Wextra \
       $(INCLUDES)

LDFLAGS=-T "0. BOOT & INITIALIZATION/linker.ld" \
        -nostdlib \
        -z max-page-size=0x1000


all: myos.iso


boot.o: 0.\ BOOT\ &\ INITIALIZATION/Bootloader/boot.asm
	$(ASM) -f elf64 "0. BOOT & INITIALIZATION/Bootloader/boot.asm" -o boot.o


kernel.o: 19.\ KERNEL\ ARCHITECTURE/kernel.c
	$(CC) $(CFLAGS) -c "19. KERNEL ARCHITECTURE/kernel.c" -o kernel.o


boot_info.o: 0.\ BOOT\ &\ INITIALIZATION/Bootloader/boot_info.c
	$(CC) $(CFLAGS) -c "0. BOOT & INITIALIZATION/Bootloader/boot_info.c" -o boot_info.o


terminal.o: 5.\ DEVICE\ MANAGEMENT/Display/terminal.c
	$(CC) $(CFLAGS) -c "5. DEVICE MANAGEMENT/Display/terminal.c" -o terminal.o


keyboard.o: 5.\ DEVICE\ MANAGEMENT/Keyboard/keyboard.c
	$(CC) $(CFLAGS) -c "5. DEVICE MANAGEMENT/Keyboard/keyboard.c" -o keyboard.o


fs.o: 4.\ FILE\ SYSTEM/fs.c
	$(CC) $(CFLAGS) -c "4. FILE SYSTEM/fs.c" -o fs.o


shell.o: 14.\ SHELL/shell.c
	$(CC) $(CFLAGS) -c "14. SHELL/shell.c" -o shell.o


editor.o: 16.\ GUI/Applications/editor.c
	$(CC) $(CFLAGS) -c "16. GUI/Applications/editor.c" -o editor.o


graphics.o: 16.\ GUI/Graphics\ Driver/graphics.c
	$(CC) $(CFLAGS) -c "16. GUI/Graphics Driver/graphics.c" -o graphics.o

mouse.o: 5.\ DEVICE\ MANAGEMENT/Mouse/mouse.c
	$(CC) $(CFLAGS) -c "5. DEVICE MANAGEMENT/Mouse/mouse.c" -o mouse.o

gui.o: 16.\ GUI/Window\ Manager/gui.c
	$(CC) $(CFLAGS) -c "16. GUI/Window Manager/gui.c" -o gui.o

myos.bin: boot.o kernel.o boot_info.o graphics.o terminal.o keyboard.o mouse.o fs.o editor.o gui.o shell.o 0.\ BOOT\ &\ INITIALIZATION/linker.ld
	$(LD) $(LDFLAGS) -o myos.bin \
		boot.o \
		kernel.o \
		boot_info.o \
		graphics.o \
		terminal.o \
		keyboard.o \
		mouse.o \
		fs.o \
		editor.o \
		gui.o \
		shell.o


iso/boot/myos.bin: myos.bin
	mkdir -p iso/boot
	cp myos.bin iso/boot/myos.bin


iso/boot/grub/grub.cfg: 0.\ BOOT\ &\ INITIALIZATION/Bootloader/grub.cfg
	mkdir -p iso/boot/grub
	cp "0. BOOT & INITIALIZATION/Bootloader/grub.cfg" iso/boot/grub/grub.cfg


iso/EFI/BOOT/BOOTX64.EFI:
	@echo "Checking for system grub EFI binary to add UEFI boot support..."
	mkdir -p iso/EFI/BOOT
	if [ -f /usr/lib/grub/x86_64-efi/monolithic/grubx64.efi ]; then \
		cp /usr/lib/grub/x86_64-efi/monolithic/grubx64.efi iso/EFI/BOOT/BOOTX64.EFI; \
		echo "Installed monolithic grubx64.efi -> iso/EFI/BOOT/BOOTX64.EFI"; \
	elif [ -f /usr/lib/grub/x86_64-efi/core.efi ]; then \
		cp /usr/lib/grub/x86_64-efi/core.efi iso/EFI/BOOT/BOOTX64.EFI; \
		echo "Installed core.efi -> iso/EFI/BOOT/BOOTX64.EFI"; \
	elif [ -f /usr/lib/grub/x86_64-efi/grubx64.efi ]; then \
		cp /usr/lib/grub/x86_64-efi/grubx64.efi iso/EFI/BOOT/BOOTX64.EFI; \
		echo "Installed grubx64.efi -> iso/EFI/BOOT/BOOTX64.EFI"; \
	else \
		echo "WARNING: No grub EFI binary found. ISO will only boot on BIOS systems."; \
		echo "Install grub-efi-amd64-bin for UEFI support:"; \
		echo "  sudo apt install grub-efi-amd64-bin"; \
	fi


myos.iso: iso/boot/myos.bin iso/boot/grub/grub.cfg
	$(MAKE) -s iso/EFI/BOOT/BOOTX64.EFI || true
	$(GRUB) -o myos.iso iso


check: myos.bin
	grub-file --is-x86-multiboot2 myos.bin
	@echo "Multiboot2 kernel is valid."


run: myos.iso
	$(QEMU) -cdrom myos.iso -m 128M


run-kvm: myos.iso
	$(QEMU) -cdrom myos.iso -m 128M -enable-kvm


# Write ISO to a USB drive for real hardware testing.
# Usage: make usb DEV=/dev/sdX
usb: myos.iso
	@if [ -z "$(DEV)" ]; then \
		echo "Usage: make usb DEV=/dev/sdX"; \
		echo "WARNING: This will ERASE the target device!"; \
		exit 1; \
	fi
	@echo "Writing myos.iso to $(DEV)..."
	@echo "WARNING: ALL data on $(DEV) will be destroyed!"
	@read -p "Continue? [y/N] " confirm; \
	if [ "$$confirm" = "y" ] || [ "$$confirm" = "Y" ]; then \
		sudo dd if=myos.iso of=$(DEV) bs=4M status=progress conv=fdatasync; \
		echo "Done. You can now boot from $(DEV)."; \
	else \
		echo "Aborted."; \
	fi


clean:
	rm -rf *.o *.bin *.iso iso


.PHONY: all check run run-kvm usb clean