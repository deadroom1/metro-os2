#include "../drivers/vga.h"
#include "../drivers/serial.h"
#include "../drivers/sounddriver/sounddriver.h"
#include "../errors/rsod.h"
#include "../config/config.h"
#include "../lib/types.h"

#define RSOD_BOX_LEFT 6
#define RSOD_BOX_TOP 2
#define RSOD_BOX_WIDTH 68
#define RSOD_BOX_HEIGHT 16

static int rsod_strlen(const char *s) {
    int len = 0;
    while (s[len]) {
        len++;
    }
    return len;
}

static void rsod_append_hex(char *dst, uint32_t value) {
    const char hex[] = "0123456789ABCDEF";
    dst[0] = '0';
    dst[1] = 'x';
    for (int i = 9; i >= 2; i--) {
        dst[i] = hex[value & 0xF];
        value >>= 4;
    }
    dst[10] = '\0';
}

static void rsod_build_line(char *dst, const char *message, uint32_t code, int has_code) {
    const char *prefix = "FATAL: ";
    int pos = 0;
    while (prefix[pos] && pos < 79) {
        dst[pos] = prefix[pos];
        pos++;
    }

    int i = 0;
    while (message[i] && pos < 79) {
        dst[pos++] = message[i++];
    }

    if (has_code && pos < 76) {
        dst[pos++] = ' ';
        dst[pos++] = '(';
        rsod_append_hex(dst + pos, code);
        pos += 10;
        dst[pos++] = ')';
    }
    dst[pos] = '\0';
}

static void rsod_draw_box(int left, int top, int width, int height) {
    char line[82];
    int i;

    for (i = 0; i < width; i++) {
        line[i] = '-';
    }
    line[width] = '\0';

    vga_set_color(COLOR_WHITE, COLOR_RED);
    vga_puts_at(left, top, "+");
    vga_puts_at(left + width - 1, top, "+");
    vga_puts_at(left, top + height - 1, "+");
    vga_puts_at(left + width - 1, top + height - 1, "+");

    vga_puts_at(left + 1, top, line + 1);
    vga_puts_at(left + 1, top + height - 1, line + 1);

    for (i = 1; i < height - 1; i++) {
        vga_puts_at(left, top + i, "|");
        vga_puts_at(left + width - 1, top + i, "|");
        vga_puts_at(left + 1, top + i, " ");
        vga_puts_at(left + width - 2, top + i, " ");
    }
}

static void rsod_draw_centered_text(int y, const char *text, vga_color_t color) {
    vga_set_color(color, COLOR_RED);
    int x = (VGA_WIDTH - rsod_strlen(text)) / 2;
    if (x < 0) {
        x = 0;
    }
    vga_puts_at(x, y, text);
}

static void rsod_show_screen(const char *message, uint32_t code, int has_code) {
    char log_line[96];
    char code_line[48];
    rsod_build_line(log_line, message, code, has_code);

    serial_init();
    vga_clear();
    rsod_draw_box(RSOD_BOX_LEFT, RSOD_BOX_TOP, RSOD_BOX_WIDTH, RSOD_BOX_HEIGHT);

    vga_set_color(COLOR_YELLOW, COLOR_RED);
    vga_puts_at(RSOD_BOX_LEFT + 2, RSOD_BOX_TOP + 1, "METRO-OS RSOD");
    vga_set_color(COLOR_LGRAY, COLOR_RED);
    vga_puts_at(RSOD_BOX_LEFT + 2, RSOD_BOX_TOP + 3, "Kernel panic detected");

    rsod_draw_centered_text(RSOD_BOX_TOP + 5, METRO_OS_NAME " v" METRO_OS_VERSION, COLOR_LCYAN);
    rsod_draw_centered_text(RSOD_BOX_TOP + 6, "BUILD: " METRO_OS_BUILD_ID, COLOR_WHITE);
    rsod_draw_centered_text(RSOD_BOX_TOP + 8, log_line, COLOR_LRED);

    if (has_code) {
        rsod_append_hex(code_line, code);
        rsod_draw_centered_text(RSOD_BOX_TOP + 10, "Code: ", COLOR_WHITE);
        vga_set_color(COLOR_LGREEN, COLOR_RED);
        vga_puts_at((VGA_WIDTH - rsod_strlen(code_line) - 6) / 2 + 6, RSOD_BOX_TOP + 10, code_line);
    }

    rsod_draw_centered_text(RSOD_BOX_TOP + 12, "Please reboot or check the hardware.", COLOR_YELLOW);
    rsod_draw_centered_text(RSOD_BOX_TOP + 13, "System halted.", COLOR_LGRAY);

    serial_puts("RSOD: ");
    serial_puts(log_line);
    serial_puts("\n");
}

void rsod_fatal(const char *message) {
    vga_init();
    sound_beep_long();
    rsod_show_screen(message, 0, 0);
    while (1) __asm__ volatile ("hlt");
}

void rsod_fatal_code(const char *message, uint32_t code) {
    vga_init();
    sound_beep_long();
    rsod_show_screen(message, code, 1);
    while (1) __asm__ volatile ("hlt");
}
