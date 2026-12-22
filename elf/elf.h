#ifndef ELF_H
#define ELF_H

#include "../lib/types.h"

#define ELF_MAGIC 0x464C457F

#define ET_NONE 0
#define ET_REL 1
#define ET_EXEC 2
#define ET_DYN 3

#define EM_386 3
#define EM_X86_64 62
#define EM_ARM 40

#define SHN_UNDEF 0
#define SHN_ABS 0xFFF1

#define ELFCLASS32 1
#define ELFDATA2LSB 1
#define ELFOSABI_NONE 0

#define PT_NULL 0
#define PT_LOAD 1
#define PT_DYNAMIC 2
#define PT_INTERP 3
#define PT_NOTE 4
#define PT_SHLIB 5
#define PT_PHDR 6

typedef struct {
    uint8_t e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf32_Ehdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
} Elf32_Phdr;

typedef struct {
    uint32_t sh_name;
    uint32_t sh_type;
    uint32_t sh_flags;
    uint32_t sh_addr;
    uint32_t sh_offset;
    uint32_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint32_t sh_addralign;
    uint32_t sh_entsize;
} Elf32_Shdr;

typedef struct {
    uint32_t entry;
    uint16_t type;
    uint16_t machine;
    uint16_t phnum;
    uint16_t shnum;
    uint32_t load_segments;
} elf_info_t;

typedef int (*elf_segment_handler_t)(uint32_t vaddr, uint32_t file_size, uint32_t mem_size,
                                      const void *data, void *ctx);

int elf32_is_valid(const void *image, size_t image_size);
int elf32_get_info(const void *image, size_t image_size, elf_info_t *info);
int elf32_load(const void *image, size_t image_size, elf_segment_handler_t handler, void *ctx,
               uint32_t *entry_point);
int elf32_load_to_memory(const void *image, size_t image_size, void *base, uint32_t *entry_point);
int elf32_load_to_buffer(const void *image, size_t image_size, void *buffer, uint32_t buffer_size, uint32_t *entry_point);

#endif