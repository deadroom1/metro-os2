# METRO-OS
### VERSION v1.0 BETA — BUILD ID: D34DR00M-2(BETA)

METRO-OS is an experimental 32-bit x86 operating system written in C and x86 assembly. It boots from GRUB (Multiboot), runs a kernel loader (KL), initializes core subsystems, and provides a VGA text shell with basic commands, RAM FS, and FAT32 disk support (PIO/ATA).

---

## Poster

![Poster](img/poster.png)

---

## Developer

![Developer](img/deadroom.jpg)

---

## Screenshots

> Put your screenshots in `docs/screenshots/` with these names (or update the links below).

![Kernel Loader](docs/screenshots/kernel_loader.png)
![Shell](docs/screenshots/shell.png)

---

## Current Features

- **Boot**
  - GRUB Multiboot boot (ISO)
  - Kernel Loader (KL) screen with staged checks
  - RAM test display in KL
  - HDD check + FAT32 format prompt (if disk is unformatted)
- **Kernel / CPU**
  - 32-bit x86 protected mode setup (GDT/TSS/IDT)
  - ISR/IRQ handling (PIC remap, IRQ handlers, spurious IRQ handling)
  - Basic paging setup
- **Drivers**
  - VGA text driver
  - Keyboard driver (polling + IRQ buffer)
  - Serial (COM1) logging
  - PIT timer (100Hz tick, sleep)
  - RTC date/time
  - PC speaker sound driver
  - ATA PIO (identify/read/write, basic)
- **Filesystem**
  - RAMFS (in-memory)
  - VFS mount routing
  - FAT32 (real, on-disk image via ATA PIO, 8.3 names)
  - initrd mount point (stub/ready when image provided)
- **Shell / UX**
  - Interactive VGA shell
  - Command history (Up/Down)
  - Common commands (`ls/cd/cat/write/mount/fcheck/...`)

---

## Boot Flow (Current)

1. GRUB menu loads `metro.bin` (Multiboot)
2. Kernel Loader (`KL`) runs:
   - Checks drivers
   - Checks kernel status
   - Checks Multiboot
   - Checks HDD / FAT32 (asks to format if needed)
   - Runs RAM test (hex progress)
3. Kernel initializes subsystems
4. Shell starts

---

## Built-in Shell Commands

- `help`                  - show help menu
- `cls` / `clear`         - clear screen
- `ls` / `dir` / `ll`     - list directory
- `cd <dir>`              - change directory (`..`, `/` supported)
- `pwd`                   - show current directory
- `cat <file>`            - show file contents
- `touch <file>`          - create file
- `write <text> <file>`   - write text to file
- `mkdir <dir>`           - create directory
- `rmdir <dir>`           - remove empty directory
- `rm <file>`             - remove file
- `hexdump <file>`        - hex dump file
- `mount`                 - show mounted filesystems
- `fcheck`                - show filesystem types/status
- `diskinfo`              - show disk/ATA info
- `elfinfo <file>`        - show ELF32 info
- `elfload <file>`        - load ELF32 into buffer (safe mode)
- `mem`                   - memory info
- `cpuinfo`               - CPU vendor info
- `time` / `date`         - RTC date/time
- `uptime`                - uptime (PIT ticks)
- `ps`                    - process status
- `beep [freq] [ms]`      - PC speaker beep
- `echo <text>`           - print text
- `banner <text>`         - print banner
- `countdown <n>`         - countdown
- `history`               - command history
- `ver`                   - version info
- `restart`               - reboot
- `shutdown`              - halt/power off

---

## Build Requirements

- `nasm`
- `gcc` with 32-bit support (`-m32`)
- `ld` (GNU linker)
- `grub-mkrescue`
- `qemu-system-i386` (for testing)

> On Windows, use WSL for building. The project can be launched with Windows QEMU via `make run-windows`.

---

## Build & Run

```bash
make clean
make
make image      # creates disk.img (1024MB) if missing
make iso
make run        # QEMU (Linux/WSL)
```

### Run with Windows QEMU (from WSL)

```bash
make run-windows
```

`run-windows` uses the Windows QEMU path configured in the `Makefile` and boots from CD (`-boot d`) with:
- `disk.img` attached as HDD (`-hda`)
- serial stdio
- PC speaker audio backend (`dsound`)

---

## Project Structure (simplified)

```text
METRO-OS/
├── arch/i386/         # GDT/IDT/ISR/Paging/CPU/Ports
├── boot/              # Multiboot entry (boot.S)
├── commands/          # Shell command handlers
├── drivers/           # VGA, keyboard, serial, timer, ATA, sound, ACPI
├── elf/               # ELF32 loader
├── fs/                # VFS, RAMFS, FAT32, initrd, disk layers
├── kernel/            # Kernel main
├── kl/                # Kernel Loader (boot checks)
├── shell/             # Interactive shell
├── docs/              # Docs and screenshots
├── grub.cfg           # GRUB menu config
├── linker.ld          # Linker script
└── Makefile           # Build/run targets
```

---

## Notes

- FAT32 support is real but minimal (8.3 filenames, basic operations).
- RAMFS is in-memory and resets on reboot.
- ATA driver is basic PIO (read/write/identify).
- For FAT32 disk testing, recreate the disk image if needed:
  ```bash
  rm -f disk.img
  make image
  ```

---

## License

This project is released under the MIT License. See [LICENCE](LICENCE).