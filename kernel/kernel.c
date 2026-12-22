#include "../drivers/vga.h"
#include "../drivers/keyboard.h"
#include "../drivers/serial.h"
#include "../errors/rsod.h"
#include "../commands/sys_cmd.h"
#include "../interrupts/idt.h"
#include "../interrupts/irq.h"
#include "../memory/mm.h"
#include "../arch/i386/cpu.h"
#include "../arch/i386/idt.h"
#include "../arch/i386/paging.h"
#include "../fs/inode.h"
#include "../fs/vfs.h"
#include "../process/process.h"
#include "../shell/shell.h"
#include "../drivers/acpi.h"
#include "../drivers/timer.h"
#include "../drivers/sounddriver/sounddriver.h"
#include "../drivers/ata.h"
#include "../arch/i386/smp.h"
#include "../syscalls/syscall.h"
#include "../config/config.h"
#include "../lib/types.h"
#include "../kl/kernelloader.h"

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002
#define MIN_RAM_MB 128
#define MAX_RAM_MB 256
#define RAM_TOLERANCE_KB 2048

typedef struct {
    uint32_t size;
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} multiboot_mmap_entry_t;

static uint64_t boot_tsc = 0;

static uint64_t read_tsc(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static uint32_t divide_u64_by_1000000000(uint64_t value) {
    uint64_t quotient = 0;
    uint64_t remainder = 0;

    for (int bit = 63; bit >= 0; bit--) {
        remainder = (remainder << 1) | ((value >> bit) & 1u);
        if (remainder >= 1000000000ULL) {
            remainder -= 1000000000ULL;
            quotient |= (1ULL << bit);
        }
    }

    return (uint32_t)quotient;
}

uint32_t kernel_uptime_seconds(void) {
    uint64_t now = read_tsc();
    if (boot_tsc == 0) {
        boot_tsc = now;
        return 0;
    }
    return divide_u64_by_1000000000(now - boot_tsc);
}

typedef struct {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
} multiboot_info_t;

static void sleep(uint32_t ms) {
    /* ~1ms per iteration at ~10MHz effective loop on QEMU */
    volatile uint32_t i;
    for (i = 0; i < ms * 5000; i++);
}

static size_t kstrlen(const char *s) {
    size_t n = 0; while (s[n]) n++; return n;
}

static int kstrcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a - *b;
}

static int cpu_supports_cpuid(void) {
    uint32_t original, modified;
    __asm__ volatile (
        "pushfl\n\t"
        "popl %0\n\t"
        "movl %0, %1\n\t"
        "xorl $0x200000, %1\n\t"
        "pushl %1\n\t"
        "popfl\n\t"
        "pushfl\n\t"
        "popl %1\n\t"
        : "=&r"(original), "=&r"(modified)
    );
    return ((original ^ modified) & 0x200000) != 0;
}

static int cpu_vendor_supported(void) {
    char vendor[13] = {0};
    uint32_t ebx, ecx, edx;
    __asm__ volatile (
        "movl $0, %%eax\n\t"
        "cpuid\n\t"
        : "=b"(ebx), "=c"(ecx), "=d"(edx)
        :
        : "eax"
    );
    for (int i = 0; i < 4; i++) vendor[i]     = (ebx >> (i*8)) & 0xFF;
    for (int i = 0; i < 4; i++) vendor[i+4]   = (edx >> (i*8)) & 0xFF;
    for (int i = 0; i < 4; i++) vendor[i+8]   = (ecx >> (i*8)) & 0xFF;
    vendor[12] = '\0';

    return kstrcmp(vendor, "GenuineIntel") == 0 ||
           kstrcmp(vendor, "AuthenticAMD") == 0;
}

static uint32_t parse_mmap_total_kb(multiboot_info_t *info) {
    if (!(info->flags & 0x40)) return 0;

    uint32_t total_kb = 0;
    uint8_t *addr = (uint8_t *)(unsigned long)info->mmap_addr;
    uint8_t *end = addr + info->mmap_length;
    while (addr < end) {
        multiboot_mmap_entry_t *entry = (multiboot_mmap_entry_t *)addr;
        if (entry->type == 1) {
            uint64_t len_kb = entry->len / 1024;
            total_kb += (uint32_t)len_kb;
        }
        addr += entry->size + sizeof(entry->size);
    }
    return total_kb;
}

static uint32_t get_total_memory_kb(void *mboot) {
    multiboot_info_t *info = (multiboot_info_t *)mboot;
    uint32_t lower_upper_kb = 0;
    uint32_t mmap_kb = parse_mmap_total_kb(info);

    if (info->flags & 0x1) {
        lower_upper_kb = info->mem_lower + info->mem_upper;
    }

    if (mmap_kb != 0) return mmap_kb;
    if (lower_upper_kb != 0) return lower_upper_kb;
    rsod_fatal("Multiboot memory info unavailable");
    return 0;
}

static void check_memory_limit(void *mboot) {
    uint32_t total_kb = get_total_memory_kb(mboot);
    uint32_t min_kb = MIN_RAM_MB * 1024u - RAM_TOLERANCE_KB;
    uint32_t max_kb = MAX_RAM_MB * 1024u;
    if (total_kb < min_kb) {
        rsod_fatal_code("RAM size too low", total_kb);
    }
    if (total_kb > max_kb) {
        rsod_fatal_code("RAM size too high", total_kb);
    }
}

/* ── boot splash ─────────────────────────────────────── */
/*  ASCII art DEADROOM centered on 80x25 VGA              */
static const char *logo[] = {
    "mmmm   mmmmmm   mm   mmmm   mmmmm   mmmm   mmmm  m    m",
    "#   \"m #        ##   #   \"m #   \"# m\"  \"m m\"  \"m ##  ##",
    "#    # #mmmmm  #  #  #    # #mmmm\" #    # #    # # ## #",
    "#    # #       #mm#  #    # #   \"m #    # #    # # \"\" #",
    "#mmm\"  #mmmmm #    # #mmm\"  #    \"  #mm#   #mm#  #    #",
    NULL
};

static void draw_splash(void) {
    vga_clear();
    vga_set_color(COLOR_LGREEN, COLOR_BLACK);

    int logo_lines = 0;
    while (logo[logo_lines]) logo_lines++;

    int start_y = (VGA_HEIGHT - logo_lines - 2) / 2;

    for (int i = 0; logo[i]; i++) {
        int len = (int)kstrlen(logo[i]);
        int x = (VGA_WIDTH - len) / 2;
        if (x < 0) x = 0;
        vga_puts_at(x, start_y + i, logo[i]);
    }

    vga_set_color(COLOR_DGRAY, COLOR_BLACK);
    const char *sub = METRO_OS_NAME " v" METRO_OS_VERSION " BUILD: " METRO_OS_BUILD_ID;
    int sx = (VGA_WIDTH - (int)kstrlen(sub)) / 2;
    vga_puts_at(sx, start_y + logo_lines + 1, sub);

    vga_set_color(COLOR_LGREEN, COLOR_BLACK);
    sleep(15000);
}

/* ── entry ───────────────────────────────────────────── */
void kernel_main(uint32_t magic, void *mboot) {
    serial_init();
    vga_init();
    keyboard_init();
    ata_init();
    kl_run(magic, mboot);
    cpu_init();
    idt_init();
    paging_init();
    irq_init();
    keyboard_enable_irq();
    mm_init();
    process_init();
    vfs_init();
    acpi_init();
    smp_init();
    timer_init();
    syscall_init();
    sound_init();

    boot_tsc = read_tsc();
    sound_boot_tune();

    serial_puts("DBG: multiboot magic=0x");
    serial_puthex(magic);
    serial_puts(" mboot=0x");
    serial_puthex((uint32_t)(unsigned long)mboot);
    serial_puts("\n");

    extern uint32_t boot_eax_store;
    extern uint32_t boot_ebx_store;
    serial_puts("BOOTREGS: stored_eax=0x"); serial_puthex((uint32_t)boot_eax_store);
    serial_puts(" stored_ebx=0x"); serial_puthex((uint32_t)boot_ebx_store);
    serial_puts("\n");

    if (magic == MULTIBOOT_BOOTLOADER_MAGIC && mboot) {
        multiboot_info_t *info = (multiboot_info_t *)mboot;
        serial_puts("MB: flags=0x"); serial_puthex(info->flags); serial_puts("\n");
        serial_puts("MB: mem_lower=0x"); serial_puthex(info->mem_lower);
        serial_puts(" mem_upper=0x"); serial_puthex(info->mem_upper); serial_puts("\n");
        serial_puts("MB: mmap_length=0x"); serial_puthex(info->mmap_length);
        serial_puts(" mmap_addr=0x"); serial_puthex(info->mmap_addr); serial_puts("\n");
        if (info->mmap_length) {
            serial_puts("MB: mmap dump:");
            uint32_t len = info->mmap_length > 32 ? 32 : info->mmap_length;
            for (uint32_t i = 0; i < len; i++) {
                uint8_t b = *(uint8_t *)(unsigned long)(info->mmap_addr + i);
                serial_puts(" "); serial_puthex((uint32_t)b);
            }
            serial_puts("\n");
        }
    }

    serial_puts("DBG: values printed to serial\n");


    if (magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        rsod_fatal("Invalid boot signature");
    }
    if (mboot == NULL) {
        rsod_fatal("Missing Multiboot information");
    }
    if (!cpu_supports_cpuid()) {
        rsod_fatal("Unsupported CPU: CPUID unavailable");
    }
    if (!cpu_vendor_supported()) {
        rsod_fatal_code("Unsupported CPU vendor", 0xC001);
    }
    check_memory_limit(mboot);

    /* Interrupts are enabled only after core subsystems are ready. */
    __asm__ volatile ("sti");
    serial_puts("BOOT: interrupts enabled\n");

    draw_splash();
    shell_run();
}