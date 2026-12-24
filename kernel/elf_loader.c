#include <stdint.h>
#include <stddef.h>
#include "../include/elf_loader.h"

#define USER_STACK_TOP_VA 0x00007FFFFFFFE000ULL
#define MAX_ELF_ARGV      16

static void *elf_memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

static void *elf_memset(void *s, int c, size_t n) {
    uint8_t *p = (uint8_t *)s;
    for (size_t i = 0; i < n; i++) p[i] = (uint8_t)c;
    return s;
}

static size_t elf_strlen(const char *s) {
    size_t n = 0;
    if (!s) return 0;
    while (s[n] != '\0') n++;
    return n;
}

static uint32_t pf_to_vma_flags(uint32_t p_flags) {
    uint32_t flags = VMA_USER;
    if (p_flags & PF_R_FLAG) flags |= VMA_READ;
    if (p_flags & PF_W_FLAG) flags |= VMA_WRITE;
    if (p_flags & PF_X_FLAG) flags |= VMA_EXEC;
    if ((flags & VMA_WRITE) && (flags & VMA_EXEC)) flags &= ~VMA_EXEC;
    return flags;
}

int elf_load_image(const uint8_t *image, size_t size,
                   const char *const argv[], loaded_elf_t *out) {
    if (!image || !out || size < sizeof(elf64_ehdr_t)) return -1;

    const elf64_ehdr_t *eh = (const elf64_ehdr_t *)image;
    if (eh->e_ident[0] != ELF_MAGIC_0 || eh->e_ident[1] != ELF_MAGIC_1 ||
        eh->e_ident[2] != ELF_MAGIC_2 || eh->e_ident[3] != ELF_MAGIC_3 ||
        eh->e_ident[4] != ELF_CLASS_64 || eh->e_ident[5] != ELF_DATA_2LSB ||
        eh->e_machine != EM_X86_64) {
        return -2;
    }

    if (eh->e_phentsize < sizeof(elf64_phdr_t) || eh->e_phnum == 0) return -3;

    size_t ph_table_bytes = (size_t)eh->e_phnum * (size_t)eh->e_phentsize;
    if ((size_t)eh->e_phoff > size || ph_table_bytes > size - (size_t)eh->e_phoff) return -4;

    address_space_t *as = aspace_create_user();
    if (!as) return -5;

    uintptr_t max_end = 0;

    for (uint16_t i = 0; i < eh->e_phnum; i++) {
        const elf64_phdr_t *ph = (const elf64_phdr_t *)(
            image + (size_t)eh->e_phoff + (size_t)i * (size_t)eh->e_phentsize
        );
        if (ph->p_type != PT_LOAD_TYPE) continue;
        if (ph->p_memsz < ph->p_filesz) { aspace_destroy(as); return -6; }
        if ((size_t)ph->p_offset > size || (size_t)ph->p_filesz > size - (size_t)ph->p_offset) {
            aspace_destroy(as);
            return -7;
        }
        if (ph->p_memsz == 0) continue;

        uint64_t seg_start = ph->p_vaddr & ~(uint64_t)(PAGE_SIZE - 1U);
        uint64_t seg_end   = (ph->p_vaddr + ph->p_memsz + PAGE_SIZE - 1U) & ~(uint64_t)(PAGE_SIZE - 1U);
        uint32_t vma_flags = pf_to_vma_flags(ph->p_flags);
        uint64_t seg_file_end = ph->p_vaddr + ph->p_filesz;
        uint64_t seg_mem_end  = ph->p_vaddr + ph->p_memsz;

        for (uint64_t va = seg_start; va < seg_end; va += PAGE_SIZE) {
            phys_addr_t pa = pmm_alloc_page();
            if (!pa) { aspace_destroy(as); return -8; }

            uint8_t *frame_ptr = (uint8_t *)(uintptr_t)pa;
            elf_memset(frame_ptr, 0, PAGE_SIZE);

            uint64_t page_end = va + PAGE_SIZE;
            uint64_t copy_lo  = va > ph->p_vaddr ? va : ph->p_vaddr;
            uint64_t copy_hi  = page_end < seg_file_end ? page_end : seg_file_end;
            if (copy_hi > copy_lo) {
                elf_memcpy(frame_ptr + (size_t)(copy_lo - va),
                           image + (size_t)(ph->p_offset + (copy_lo - ph->p_vaddr)),
                           (size_t)(copy_hi - copy_lo));
            }

            uint64_t zero_lo = copy_hi > va ? copy_hi : va;
            uint64_t zero_hi = page_end < seg_mem_end ? page_end : seg_mem_end;
            if (zero_hi > zero_lo) {
                elf_memset(frame_ptr + (size_t)(zero_lo - va), 0, (size_t)(zero_hi - zero_lo));
            }

            if (aspace_map(as, (virt_addr_t)va, pa, vma_flags) != 0) {
                pmm_free_page(pa);
                aspace_destroy(as);
                return -9;
            }
        }

        if ((uintptr_t)seg_mem_end > max_end) max_end = (uintptr_t)seg_mem_end;
    }

    phys_addr_t stack_lo_pa = pmm_alloc_page();
    phys_addr_t stack_hi_pa = pmm_alloc_page();
    if (!stack_lo_pa || !stack_hi_pa) {
        if (stack_lo_pa) pmm_free_page(stack_lo_pa);
        if (stack_hi_pa) pmm_free_page(stack_hi_pa);
        aspace_destroy(as);
        return -10;
    }

    uintptr_t stack_lo_va = USER_STACK_TOP_VA - PAGE_SIZE;
    uintptr_t stack_hi_va = USER_STACK_TOP_VA;
    uint32_t stack_flags = VMA_READ | VMA_WRITE | VMA_USER;
    if (aspace_map(as, stack_lo_va, stack_lo_pa, stack_flags) != 0 ||
        aspace_map(as, stack_hi_va, stack_hi_pa, stack_flags) != 0) {
        pmm_free_page(stack_lo_pa);
        pmm_free_page(stack_hi_pa);
        aspace_destroy(as);
        return -11;
    }

    uint8_t *sp_buf = (uint8_t *)(uintptr_t)stack_hi_pa;
    elf_memset(sp_buf, 0, PAGE_SIZE);
    size_t cursor = PAGE_SIZE - 16U;
    uint64_t argv_va[MAX_ELF_ARGV + 1];
    int argc = 0;

    if (argv) {
        while (argv[argc] && argc < MAX_ELF_ARGV) {
            size_t slen = elf_strlen(argv[argc]) + 1U;
            if (slen > cursor) break;
            cursor -= slen;
            elf_memcpy(sp_buf + cursor, argv[argc], slen);
            argv_va[argc] = stack_hi_va + cursor;
            argc++;
        }
    }
    argv_va[argc] = 0ULL;

    cursor &= ~(size_t)0xFULL;
    size_t ptr_array_bytes = (size_t)(argc + 1) * sizeof(uint64_t);
    if (ptr_array_bytes + sizeof(uint64_t) > cursor) { aspace_destroy(as); return -12; }
    cursor -= ptr_array_bytes;
    elf_memcpy(sp_buf + cursor, argv_va, ptr_array_bytes);

    cursor -= sizeof(uint64_t);
    uint64_t argc_val = (uint64_t)argc;
    elf_memcpy(sp_buf + cursor, &argc_val, sizeof(uint64_t));

    out->aspace         = as;
    out->entry          = (uintptr_t)eh->e_entry;
    out->user_stack_top = stack_hi_va + cursor;
    out->brk_start      = (max_end + PAGE_SIZE - 1U) & PAGE_MASK;
    out->argc           = argc;
    return 0;
}

void elf_unload_image(loaded_elf_t *loaded) {
    if (!loaded) return;
    if (loaded->aspace) { aspace_destroy(loaded->aspace); loaded->aspace = NULL; }
    loaded->entry = 0;
    loaded->user_stack_top = 0;
    loaded->brk_start = 0;
    loaded->argc = 0;
}
