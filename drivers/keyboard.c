#include "keyboard.h"
#include "../interrupts/irq.h"

#define KB_DATA    0x60
#define KB_STATUS  0x64
#define KB_BUF_SIZE 128

static int shift_pressed = 0;
static int caps_locked = 0;
static int ctrl_pressed = 0;
static int extended = 0;

static volatile uint16_t kb_buf[KB_BUF_SIZE];
static volatile uint32_t kb_head = 0;
static volatile uint32_t kb_tail = 0;

static const char scancode_map[] = {
    0,   0,  '1','2','3','4','5','6','7','8','9','0','-','=', '\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0,  '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' '
};

static inline uint8_t inb_port(uint16_t port) {
    uint8_t val;
    __asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

static void kb_push(int key) {
    uint32_t next = (kb_head + 1) % KB_BUF_SIZE;
    if (next == kb_tail) return; /* full */
    kb_buf[kb_head] = (uint16_t)key;
    kb_head = next;
}

static int kb_pop(void) {
    if (kb_head == kb_tail) return -1;
    int key = kb_buf[kb_tail];
    kb_tail = (kb_tail + 1) % KB_BUF_SIZE;
    return key;
}

void keyboard_init(void) {
    shift_pressed = 0;
    caps_locked = 0;
    ctrl_pressed = 0;
    extended = 0;
    kb_head = kb_tail = 0;
}

static char translate_char(uint8_t sc) {
    if (sc >= sizeof(scancode_map)) return 0;
    char c = scancode_map[sc];
    if (!c) return 0;

    if (ctrl_pressed) {
        if (c >= 'a' && c <= 'z') return (char)(c - 'a' + 1);
        if (c >= 'A' && c <= 'Z') return (char)(c - 'A' + 1);
    }

    if (shift_pressed ^ caps_locked) {
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    } else if (shift_pressed && !caps_locked) {
        /* handled above for letters; handle symbols */
    }

    if (shift_pressed) {
        switch (scancode_map[sc]) {
            case '1': c = '!'; break;
            case '2': c = '@'; break;
            case '3': c = '#'; break;
            case '4': c = '$'; break;
            case '5': c = '%'; break;
            case '6': c = '^'; break;
            case '7': c = '&'; break;
            case '8': c = '*'; break;
            case '9': c = '('; break;
            case '0': c = ')'; break;
            case '-': c = '_'; break;
            case '=': c = '+'; break;
            case '[': c = '{'; break;
            case ']': c = '}'; break;
            case ';': c = ':'; break;
            case '\'': c = '"'; break;
            case ',': c = '<'; break;
            case '.': c = '>'; break;
            case '/': c = '?'; break;
            case '`': c = '~'; break;
            case '\\': c = '|'; break;
            default: break;
        }
        if (scancode_map[sc] >= 'a' && scancode_map[sc] <= 'z') c = (char)(scancode_map[sc] - 'a' + 'A');
        if (caps_locked && scancode_map[sc] >= 'a' && scancode_map[sc] <= 'z') c = scancode_map[sc];
    }
    return c;
}

static void keyboard_handle_scancode(uint8_t sc) {
    if (sc == 0xE0) { extended = 1; return; }

    if (sc == 0x2A || sc == 0x36) { shift_pressed = 1; extended = 0; return; }
    if (sc == 0xAA || sc == 0xB6) { shift_pressed = 0; extended = 0; return; }
    if (sc == 0x1D) { ctrl_pressed = 1; extended = 0; return; }
    if (sc == 0x9D) { ctrl_pressed = 0; extended = 0; return; }
    if (sc == 0x3A) { caps_locked = !caps_locked; extended = 0; return; }

    if (sc & 0x80) { extended = 0; return; }

    if (extended) {
        extended = 0;
        switch (sc) {
            case 0x48: kb_push(KEY_UP); return;
            case 0x50: kb_push(KEY_DOWN); return;
            case 0x4B: kb_push(KEY_LEFT); return;
            case 0x4D: kb_push(KEY_RIGHT); return;
            case 0x47: kb_push(KEY_HOME); return;
            case 0x4F: kb_push(KEY_END); return;
            default: return;
        }
    }

    if (sc >= 0x3B && sc <= 0x3E) { kb_push(KEY_F1 + (sc - 0x3B)); return; }

    char c = translate_char(sc);
    if (c) kb_push((int)(unsigned char)c);
}

static void keyboard_irq(void) {
    uint8_t sc = inb_port(KB_DATA);
    keyboard_handle_scancode(sc);
}

void keyboard_enable_irq(void) {
    irq_install_handler(1, keyboard_irq);
    /* unmask IRQ1 */
    uint8_t mask = inb_port(0x21);
    mask &= ~(1u << 1);
    __asm__ volatile ("outb %0, %1" : : "a"(mask), "Nd"((uint16_t)0x21));
}

int keyboard_poll_key(void) {
    if (inb_port(KB_STATUS) & 1) {
        uint8_t sc = inb_port(KB_DATA);
        keyboard_handle_scancode(sc);
    }
    return kb_pop();
}

int keyboard_getkey(void) {
    while (1) {
        int k = kb_pop();
        if (k != -1) return k;
        if (inb_port(KB_STATUS) & 1) {
            uint8_t sc = inb_port(KB_DATA);
            keyboard_handle_scancode(sc);
            continue;
        }
        uint32_t eflags = 0;
        __asm__ volatile ("pushfl; popl %0" : "=r"(eflags));
        if (eflags & 0x200) {
            __asm__ volatile ("hlt");
        } else {
            __asm__ volatile ("pause");
        }
    }
}

char keyboard_getchar(void) {
    int k = keyboard_getkey();
    if (k >= 0 && k < 256) return (char)k;
    return 0;
}