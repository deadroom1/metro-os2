# Kernel Guide

The kernel for this project is implemented in [kernel/kernel.c](../kernel/kernel.c) and serves as the main system entry point.

## Role of the Kernel

In this project, the kernel is responsible for:

- Initial hardware and runtime setup
- Initializing the basic drivers
- Configuring interrupts and paging
- Starting the memory, filesystem, and shell modules
- Passing control to the interactive shell environment

## Startup Flow

The system startup generally follows this sequence:

1. Boot code enters from GRUB/Multiboot
2. Control is passed to the kernel entry point
3. Base drivers are initialized
4. CPU and interrupt structures are prepared
5. Memory and heap initialization occurs
6. Filesystem, process, and shell modules are started
7. The shell becomes active and waits for user commands

## Main Kernel Modules

### 1. VGA and Console Output

The VGA driver is used to display text, clear the screen, and print colored output.

### 2. Keyboard and User Input

The keyboard driver receives user input and forwards it to the shell.

### 3. Interrupts and IDT

The kernel uses IDT and IRQ handling to manage interrupts and system events.

### 4. Memory Manager

The memory module contains the initial kernel heap and allocation management logic.

### 5. Filesystem

The VFS and inode-based filesystem layer is used to create and manage files and directories inside the kernel environment.

### 6. Process Subsystem

The process module tracks the state of simple processes and provides a foundation for future scheduler development.

### 7. Shell

The shell is implemented in [shell/shell.c](../shell/shell.c) and handles built-in commands.

## Current Kernel Status

The kernel is currently buildable and its core modules initialize in a basic form. From an architectural perspective, the project is still in an educational and experimental phase and still requires further improvement to reach full maturity.

## Future Goals for the Kernel

- Complete a real scheduler
- Add more system calls
- Improve filesystem robustness and persistence
- Improve ACPI and SMP support
- Prepare for deeper testing in QEMU and real hardware
