#include "elf.h"
#include "../utils/string.h"

typedef struct {
    uint8_t *base;
    uint32_t max_size;
} elf_load_ctx_t;

static int elf_copy_segment(uint32_t vaddr, uint32_t file_size, uint32_t mem_size,
                            const void *data, void *ctx) {
    elf_load_ctx_t *lctx = (elf_load_ctx_t *)ctx;
    uint8_t *dst;
    uint32_t zero_size;
    uint32_t end;

    if (!data || !lctx || !lctx->base) return 0;

    /* bounds check */
    if (vaddr > lctx->max_size) return 0;
    if (file_size > lctx->max_size - vaddr) return 0;
    end = vaddr + mem_size;
    if (end < vaddr || end > lctx->max_size) return 0;

    dst = lctx->base + vaddr;
    memcpy(dst, data, file_size);

    zero_size = mem_size - file_size;
    if (zero_size > 0) {
        memset(dst + file_size, 0, zero_size);
    }

    return 1;
}

int elf32_load_to_memory(const void *image, size_t image_size, void *base, uint32_t *entry_point) {
    elf_load_ctx_t ctx;
    ctx.base = (uint8_t *)base;
    ctx.max_size = 0xFFFFFFFFu; /* unknown; caller must trust image */
    return elf32_load(image, image_size, elf_copy_segment, &ctx, entry_point);
}

int elf32_load_to_buffer(const void *image, size_t image_size, void *buffer, uint32_t buffer_size, uint32_t *entry_point) {
    elf_load_ctx_t ctx;
    ctx.base = (uint8_t *)buffer;
    ctx.max_size = buffer_size;
    if (!buffer || buffer_size == 0) return 0;
    memset(buffer, 0, buffer_size);
    return elf32_load(image, image_size, elf_copy_segment, &ctx, entry_point);
}