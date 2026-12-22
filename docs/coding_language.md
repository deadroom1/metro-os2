# Programming Languages and Style

## Primary Languages

This project is mainly developed in two languages:

- C: used for implementing the kernel, drivers, shell, filesystem, and management modules
- Assembly: used for low-level parts such as boot code, interrupt entry points, and CPU setup

## Why C and Assembly?

- C is suitable for readability, modular structure, and rapid development.
- Assembly is necessary for direct hardware access, interrupt entry handling, and very low-level execution paths.

## Coding Style

The project tries to follow these principles:

- Code is written in a modular and separated way
- Each module has a clear responsibility
- Related headers and logic are kept in the same directory
- Shared definitions are reused from config and lib

## Source File Structure

- .c files contain the main logic
- .h files define interfaces and structures
- .S files contain low-level assembly

## Build Tools

The project uses the following tools:

- gcc for compiling C code
- nasm for assembling assembly code
- ld for linking the kernel
- grub-mkrescue for creating the ISO image
- qemu-system-i386 for emulator-based testing

## Important Technical Notes

- The compiler is run with freestanding and no-builtin flags.
- The target architecture is 32-bit x86.
- The kernel does not use the standard CRT library, so all basic runtime needs must be implemented internally.

## Recommendation for Future Development

For continued development, new features should preferably be added as independent modules so that:

- maintenance becomes easier
- bugs are easier to trace
- future testing and expansion are more manageable
