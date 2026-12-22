#include "irq.h"
#include "idt.h"
#include "../arch/i386/ports.h"

extern void irq0(void);
extern void irq1(void);
extern void irq2(void);
extern void irq3(void);
extern void irq4(void);
extern void irq5(void);
extern void irq6(void);
extern void irq7(void);
extern void irq8(void);
extern void irq9(void);
extern void irq10(void);
extern void irq11(void);
extern void irq12(void);
extern void irq13(void);
extern void irq14(void);
extern void irq15(void);

static void (*irq_handlers[16])(void) = {0};

static void irq_remap(void) {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);

    /* Mask all IRQs initially; selectively unmask later. */
    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);
}

static inline uint16_t irq_pic_data_port(uint8_t irq) { return (irq < 8) ? 0x21 : 0xA1; }

void irq_mask(uint8_t irq) {
    uint16_t port = irq_pic_data_port(irq);
    uint8_t line = irq % 8;
    uint8_t value = inb(port) | (uint8_t)(1u << line);
    outb(port, value);
}

void irq_unmask(uint8_t irq) {
    uint16_t port = irq_pic_data_port(irq);
    uint8_t line = irq % 8;
    uint8_t value = inb(port) & (uint8_t)~(1u << line);
    outb(port, value);
}

static uint8_t pic_read_isr(void) {
    outb(0x20, 0x0B);
    outb(0xA0, 0x0B);
    return inb(0x20);
}

void irq_ack(uint8_t irq) {
    if (irq >= 8) {
        outb(0xA0, 0x20);
    }
    outb(0x20, 0x20);
}

void irq_install_handler(uint8_t irq, void (*handler)(void)) {
    if (irq < 16) {
        irq_handlers[irq] = handler;
    }
}

void irq_handle_interrupt(uint8_t irq) {
    /* Handle spurious IRQ7 / IRQ15 */
    if (irq == 7) {
        uint8_t isr = pic_read_isr();
        if (!(isr & (1u << 7))) return; /* spurious, no EOI */
    }
    if (irq == 15) {
        outb(0xA0, 0x0B);
        uint8_t isr_slave = inb(0xA0);
        if (!(isr_slave & (1u << 7))) {
            /* spurious from slave: ACK master only */
            outb(0x20, 0x20);
            return;
        }
    }

    if (irq < 16 && irq_handlers[irq]) {
        irq_handlers[irq]();
    }
    irq_ack(irq);
}

void irq_init(void) {
    irq_remap();

    idt_set_gate(32, (uint32_t)irq0, 0x08, 0x8E);
    idt_set_gate(33, (uint32_t)irq1, 0x08, 0x8E);
    idt_set_gate(34, (uint32_t)irq2, 0x08, 0x8E);
    idt_set_gate(35, (uint32_t)irq3, 0x08, 0x8E);
    idt_set_gate(36, (uint32_t)irq4, 0x08, 0x8E);
    idt_set_gate(37, (uint32_t)irq5, 0x08, 0x8E);
    idt_set_gate(38, (uint32_t)irq6, 0x08, 0x8E);
    idt_set_gate(39, (uint32_t)irq7, 0x08, 0x8E);
    idt_set_gate(40, (uint32_t)irq8, 0x08, 0x8E);
    idt_set_gate(41, (uint32_t)irq9, 0x08, 0x8E);
    idt_set_gate(42, (uint32_t)irq10, 0x08, 0x8E);
    idt_set_gate(43, (uint32_t)irq11, 0x08, 0x8E);
    idt_set_gate(44, (uint32_t)irq12, 0x08, 0x8E);
    idt_set_gate(45, (uint32_t)irq13, 0x08, 0x8E);
    idt_set_gate(46, (uint32_t)irq14, 0x08, 0x8E);
    idt_set_gate(47, (uint32_t)irq15, 0x08, 0x8E);

    /* Unmask timer IRQ0 by default. Others enabled by drivers. */
    irq_unmask(0);
}