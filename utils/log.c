#include "log.h"
#include "../drivers/serial.h"

static void log_write(const char *prefix, const char *message) {
    serial_init();
    serial_puts(prefix);
    serial_puts(message);
    serial_puts("\n");
}

void log_info(const char *message) {
    log_write("[INFO] ", message);
}

void log_warn(const char *message) {
    log_write("[WARN] ", message);
}

void log_error(const char *message) {
    log_write("[ERROR] ", message);
}
