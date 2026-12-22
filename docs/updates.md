# Update History

## Latest Status (2026-07-23)

Several important improvements were made to the project during this period:

- The shell structure was moved out of the kernel into the separate module [shell/shell.c](../shell/shell.c).
- The VFS and internal filesystem layer were expanded and made more modular.
- A process module for managing simple process state was added.
- Basic ACPI and SMP support was introduced.
- A logging module was added, and the WSL build issue was resolved by updating the Makefile.
- The project build was successfully verified in WSL.

## Major Achievements

### 1. Build and Link Improvements

A linker issue caused by the missing logging source in the Makefile was resolved, and the build completed successfully again.

### 2. Operating System Subsystem Completion

The following subsystems became more usable:

- shell
- filesystem
- process
- ACPI/SMP scaffolding

### 3. Preparation for More Testing

The project is now better prepared for further execution and runtime validation in QEMU.

## Next Plans

In future versions, the goal is to:

- make the shell more complete and user-friendly
- make the filesystem more stable and practical
- implement a real scheduler
- expand system call support
- continue functional testing in QEMU

## Summary

The project has progressed from an initial educational state toward a stronger foundation for operating system development, and the current documentation can serve as a main guide for continued work.
