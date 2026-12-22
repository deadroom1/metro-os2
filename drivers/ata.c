#include "ata.h"
#include "../arch/i386/ports.h"
#include "../utils/log.h"

#define ATA_DATA 0x1F0
#define ATA_SECCOUNT 0x1F2
#define ATA_LBA_LO 0x1F3
#define ATA_LBA_MID 0x1F4
#define ATA_LBA_HI 0x1F5
#define ATA_DRIVE 0x1F6
#define ATA_COMMAND 0x1F7
#define ATA_STATUS 0x1F7

static int ata_present = 0;

static int ata_wait_bsy(void) {
    for (int i = 0; i < 100000; i++) {
        uint8_t s = inb(ATA_STATUS);
        if (!(s & 0x80)) return 1;
    }
    return 0;
}

static int ata_wait_drq(void) {
    for (int i = 0; i < 100000; i++) {
        uint8_t s = inb(ATA_STATUS);
        if (s & 0x01) return 0; /* ERR */
        if (s & 0x08) return 1; /* DRQ */
    }
    return 0;
}

int ata_init(void) {
    outb(ATA_DRIVE, 0xA0);
    outb(ATA_SECCOUNT, 0);
    outb(ATA_LBA_LO, 0);
    outb(ATA_LBA_MID, 0);
    outb(ATA_LBA_HI, 0);
    outb(ATA_COMMAND, 0xEC); /* IDENTIFY */

    uint8_t status = inb(ATA_STATUS);
    if (status == 0) { ata_present = 0; return 0; }
    if (!ata_wait_bsy()) { ata_present = 0; return 0; }

    /* check for non-ATA devices */
    if (inb(ATA_LBA_MID) != 0 || inb(ATA_LBA_HI) != 0) { ata_present = 0; return 0; }
    if (!ata_wait_drq()) { ata_present = 0; return 0; }

    /* read identify data */
    for (int i = 0; i < 256; i++) { (void)inw(ATA_DATA); }
    ata_present = 1;
    log_info("ATA primary master detected");
    return 1;
}

int ata_is_present(void) { return ata_present; }

int ata_read28(uint32_t lba, uint8_t count, void *buffer) {
    uint16_t *buf = (uint16_t *)buffer;
    if (!ata_present || count == 0) return 0;

    if (!ata_wait_bsy()) return 0;
    outb(ATA_DRIVE, 0xE0 | ((lba >> 24) & 0x0F));
    outb(ATA_SECCOUNT, count);
    outb(ATA_LBA_LO, (uint8_t)lba);
    outb(ATA_LBA_MID, (uint8_t)(lba >> 8));
    outb(ATA_LBA_HI, (uint8_t)(lba >> 16));
    outb(ATA_COMMAND, 0x20); /* READ SECTORS */

    for (int s = 0; s < count; s++) {
        if (!ata_wait_bsy()) return 0;
        if (!ata_wait_drq()) return 0;
        for (int i = 0; i < 256; i++) {
            buf[s * 256 + i] = inw(ATA_DATA);
        }
    }
    return 1;
}
int ata_write28(uint32_t lba, uint8_t count, const void *buffer) {
    const uint16_t *buf = (const uint16_t *)buffer;
    if (!ata_present || count == 0) return 0;

    if (!ata_wait_bsy()) return 0;
    outb(ATA_DRIVE, 0xE0 | ((lba >> 24) & 0x0F));
    outb(ATA_SECCOUNT, count);
    outb(ATA_LBA_LO, (uint8_t)lba);
    outb(ATA_LBA_MID, (uint8_t)(lba >> 8));
    outb(ATA_LBA_HI, (uint8_t)(lba >> 16));
    outb(ATA_COMMAND, 0x30); /* WRITE SECTORS */

    for (int s = 0; s < count; s++) {
        if (!ata_wait_bsy()) return 0;
        if (!ata_wait_drq()) return 0;
        for (int i = 0; i < 256; i++) {
            outw(ATA_DATA, buf[s * 256 + i]);
        }
        outb(ATA_COMMAND, 0xE7); /* CACHE FLUSH */
        if (!ata_wait_bsy()) return 0;
    }
    return 1;
}