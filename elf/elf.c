#include "elf.h"
#include "../utils/string.h"

static int elf_check_magic(const uint8_t *ident) {
    return ident != NULL && ident[0] == 0x7F && ident[1] == 'E' && ident[2] == 'L' && ident[3] == 'F';
}

int elf32_is_valid(const void *image, size_t image_size) {
    const Elf32_Ehdr *header;

    if (!image || image_size < sizeof(Elf32_Ehdr)) {
        return 0;
    }

    header = (const Elf32_Ehdr *)image;
    if (!elf_check_magic(header->e_ident)) return 0;
    if (header->e_ident[4] != ELFCLASS32) return 0;
    if (header->e_ident[5] != ELFDATA2LSB) return 0;
    if (header->e_version != 1) return 0;
    if (header->e_machine != EM_386) return 0;
    if (header->e_ehsize != 0 && header->e_ehsize < sizeof(Elf32_Ehdr)) return 0;
    if (header->e_phentsize != 0 && header->e_phentsize < sizeof(Elf32_Phdr)) return 0;
    if (header->e_shentsize != 0 && header->e_shentsize < sizeof(Elf32_Shdr)) return 0;

    if (header->e_phoff != 0) {
        uint32_t ph_end = header->e_phoff + ((uint32_t)header->e_phentsize * (uint32_t)header->e_phnum);
        if (ph_end < header->e_phoff) return 0;
        if (ph_end > image_size) return 0;
    }

    if (header->e_shoff != 0) {
        uint32_t sh_end = header->e_shoff + ((uint32_t)header->e_shentsize * (uint32_t)header->e_shnum);
        if (sh_end < header->e_shoff) return 0;
        if (sh_end > image_size) return 0;
    }

    return 1;
}

int elf32_get_info(const void *image, size_t image_size, elf_info_t *info) {
    const uint8_t *bytes;
    const Elf32_Ehdr *header;
    if (!info) return 0;
    memset(info, 0, sizeof(*info));
    if (!elf32_is_valid(image, image_size)) return 0;

    bytes = (const uint8_t *)image;
    header = (const Elf32_Ehdr *)image;
    info->entry = header->e_entry;
    info->type = header->e_type;
    info->machine = header->e_machine;
    info->phnum = header->e_phnum;
    info->shnum = header->e_shnum;

    for (uint32_t i = 0; i < header->e_phnum; i++) {
        const Elf32_Phdr *ph = (const Elf32_Phdr *)(bytes + header->e_phoff + (i * header->e_phentsize));
        if (ph->p_type == PT_LOAD) info->load_segments++;
    }

    return 1;
}

int elf32_load(const void *image, size_t image_size, elf_segment_handler_t handler, void *ctx,
               uint32_t *entry_point) {
    const uint8_t *bytes;
    const Elf32_Ehdr *header;

    if (!image || !handler || !entry_point || image_size == 0) {
        return 0;
    }

    bytes = (const uint8_t *)image;
    header = (const Elf32_Ehdr *)image;

    if (!elf32_is_valid(image, image_size)) {
        return 0;
    }

    if (header->e_phoff == 0 || header->e_phnum == 0 || header->e_phentsize < sizeof(Elf32_Phdr)) {
        return 0;
    }

    *entry_point = header->e_entry;

    for (uint32_t i = 0; i < header->e_phnum; i++) {
        const Elf32_Phdr *ph = (const Elf32_Phdr *)(bytes + header->e_phoff + (i * header->e_phentsize));

        if (ph->p_type != PT_LOAD) {
            continue;
        }

        if (ph->p_memsz < ph->p_filesz) return 0;
        if (ph->p_offset + ph->p_filesz < ph->p_offset) return 0;
        if (ph->p_offset + ph->p_filesz > image_size) return 0;

        if (!handler(ph->p_vaddr,
                     ph->p_filesz,
                     ph->p_memsz,
                     bytes + ph->p_offset,
                     ctx)) {
            return 0;
        }
    }

    return 1;
}