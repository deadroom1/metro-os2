CC      = gcc
AS      = nasm
LD      = ld
GRUB    = grub-mkrescue

CFLAGS  = -m32 -ffreestanding -O2 -Wall -Wextra -fno-stack-protector \
           -nostdlib -nostdinc -fno-builtin -I. -Ilib
LDFLAGS = -m elf_i386 -T linker.ld --nostdlib

SRCS_C  = kernel/kernel.c \
          kl/kernelloader.c \
          drivers/vga.c \
          drivers/keyboard.c \
          drivers/serial.c \
          drivers/sounddriver/sounddriver.c \
          drivers/acpi.c \
          drivers/timer.c \
          drivers/ata.c \
          errors/rsod.c \
          commands/cmd_mem.c \
          commands/cmd_time.c \
          commands/cmd_copy.c \
          commands/sys_cmd.c \
          interrupts/irq.c \
          memory/mm.c \
          utils/string.c \
          utils/stdlib.c \
          utils/printf.c \
          utils/log.c \
          arch/i386/ports.c \
          arch/i386/gdt.c \
          arch/i386/cpu.c \
          arch/i386/smp.c \
          arch/i386/idt.c \
          arch/i386/tss.c \
          arch/i386/paging.c \
          fs/disk.c \
          fs/inode.c \
          fs/vfs.c \
          fs/initrd/initrd.c \
          fs/fat32/fat32.c \
          fs/metrofs.c \
          process/process.c \
          process/scheduler.c \
          shell/shell.c \
          syscalls/syscall.c \
          syscalls/syscall_table.c \
          elf/elf.c \
          elf/elf_loader.c

SRCS_ASM = boot/boot.S \
            arch/i386/gdt_flush.S \
            arch/i386/isr.S

OBJ_C   = $(SRCS_C:.c=.o)
OBJ_ASM = $(SRCS_ASM:.S=.o)
OBJS    = $(OBJ_ASM) $(OBJ_C)

ISO     = metro-os.iso
DISK    = disk.img
KERNEL  = metro.bin
CONFIG_FILE = .config
VERSION_FILE = .version
CONFIG_HEADER = config/config.h

.PHONY: all iso image disk run run-windows clean

all: $(KERNEL)

$(KERNEL): $(CONFIG_HEADER) $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

kernel/kernel.o: $(CONFIG_HEADER)
errors/rsod.o: $(CONFIG_HEADER)
memory/mm.o: $(CONFIG_HEADER)

$(CONFIG_HEADER): $(CONFIG_FILE) $(VERSION_FILE)
	@echo "Generating $@ from $(CONFIG_FILE) and $(VERSION_FILE)"
	@printf "#ifndef CONFIG_H\n#define CONFIG_H\n\n" > $@
	@grep -E '^#define METRO_' $(CONFIG_FILE) >> $@
	@echo "" >> $@
	@VERSION_RAW="$(shell cat $(VERSION_FILE))"; \
	VERSION=$${VERSION_RAW%% *}; \
	BUILD_ID=$${VERSION_RAW#* }; \
	BUILD_ID=$${BUILD_ID#(}; \
	BUILD_ID=$${BUILD_ID%)}; \
	echo "#define METRO_OS_VERSION \"$$VERSION\"" >> $@; \
	echo "#define METRO_OS_BUILD_ID \"$$BUILD_ID\"" >> $@; \
	echo "" >> $@; \
	echo "#endif" >> $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.asm
	$(AS) -f elf32 $< -o $@

%.o: %.S
	$(AS) -f elf32 $< -o $@

iso: $(KERNEL)
	mkdir -p isodir/boot/grub
	cp $(KERNEL) isodir/boot/metro.bin
	cp grub.cfg isodir/boot/grub/grub.cfg
	$(GRUB) -o $(ISO) isodir


image:
	@if [ ! -f $(DISK) ]; then dd if=/dev/zero of=$(DISK) bs=1M count=1024; fi

disk: image

run: iso disk
	qemu-system-i386 -cdrom $(ISO) -m 128M -hda $(DISK) -boot d

run-windows: iso disk
	"/mnt/c/Program Files/qemu/qemu-system-i386.exe" -cdrom $(ISO) -m 128M -serial stdio -hda $(DISK) -boot d -audiodev dsound,id=snd0 -machine pcspk-audiodev=snd0

clean:
	rm -f $(OBJS) $(KERNEL) $(ISO)
	rm -rf isodir