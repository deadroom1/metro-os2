# About METRO-OS

METRO-OS is an educational and experimental 32-bit x86 operating system project written in C and assembly. It supports booting via GRUB using the Multiboot protocol.

## Project Goal

This project is designed to teach fundamental operating system concepts, including:

- Bootloader setup and kernel entry
- VGA-based video output handling
- Keyboard input handling
- Interrupt and exception setup
- Internal memory and heap management
- Building a simple shell inside the kernel
- Implementing a basic filesystem layer

## Current Status

In the current version, the kernel includes the following capabilities:

- Booting from GRUB with Multiboot
- Initial CPU, GDT, IDT, paging, and interrupt setup
- VGA output and serial support
- An interactive shell with built-in commands
- An initial VFS and inode-based filesystem structure
- Basic ACPI and SMP support
- Process and logging modules for further development

## Overall Architecture

The project is organized in a modular way:

- boot/: system startup code and kernel entry
- kernel/: kernel entry point and initialization flow
- drivers/: VGA, keyboard, serial, and timer drivers
- arch/i386/: x86-specific code such as GDT, IDT, paging, and ports
- fs/: filesystem layer and disk/inode management
- commands/: built-in shell commands
- memory/: memory and heap management
- process/: simple process management
- syscalls/: system call interface

## Development Status

This project is still in an educational and experimental stage and is well suited for learning and extending kernel architecture. The current focus is on stabilizing the build, improving the shell, strengthening the filesystem, and preparing for more testing in QEMU.

## Important Note

For building and running this project, a WSL or Linux-like environment is recommended, since GNU build tools and GRUB are better supported in that environment.
