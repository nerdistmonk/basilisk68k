/*
 *  Generic Dynamic compiler generator
 * 
 *  Copyright (c) 2003-2004 Fabrice Bellard
 *
 *  The COFF object format support was extracted from Kazu's QEMU port
 *  to Win32.
 *
 *  Mach-O Support by Matt Reda and Pierre d'Herbemont
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <inttypes.h>
#include <unistd.h>
#include <fcntl.h>

#include "sysdeps.h"
#include "cxxdemangle.h"

/* host cpu defs */
#if defined(__i386__)
#define HOST_I386 1
#elif defined(__powerpc__) || defined(__ppc__)
#define HOST_PPC 1
#elif defined(__x86_64__)
#define HOST_X86_64 1
#elif defined(__m68k__)
#define HOST_M68K 1
#endif

/* Debug generated code */
#if ENABLE_MON && (defined(HOST_I386) || defined(HOST_X86_64)) && 0
#define DYNGEN_PRETTY_PRINT 1

#include "disass/dis-asm.h"

static inline bfd_byte bfd_read_byte(bfd_vma from)
{
  bfd_byte *p = (bfd_byte *)(uintptr_t)from;
  return *p;
}

int buffer_read_memory(bfd_vma from, bfd_byte *to, unsigned int length, struct disassemble_info *info)
{
  while (length--)
    *to++ = bfd_read_byte(from++);
  return 0;
}

void perror_memory(int status, bfd_vma memaddr, struct disassemble_info *info)
{
  info->fprintf_func(info->stream, "Unknown error %d\n", status);
}

static uintptr_t print_address_base;

void generic_print_address(bfd_vma addr, struct disassemble_info *info)
{
  addr -= print_address_base;
  if (addr >= UVAL64(0x100000000))
    info->fprintf_func(info->stream, "$%08x%08x", (uint32)(addr >> 32), (uint32)addr);
  else
    info->fprintf_func(info->stream, "$%08x", (uint32)addr);
}

int generic_symbol_at_address(bfd_vma addr, struct disassemble_info *info)
{
  return 0;
}

struct SFILE {
  char *buffer;
  char *current;
};

static int dyngen_sprintf(struct SFILE *f, const char *format, ...)
{
  int n;
  va_list args;
  va_start(args, format);
  vsprintf(f->current, format, args);
  f->current += n = strlen(f->current);
  va_end(args);
  return n;
}

#if defined(HOST_I386) || defined(HOST_X86_64)
static int pretty_print(char *buf, uintptr_t addr, uintptr_t base)
{
  disassemble_info info;
  struct SFILE sfile = {buf, buf};
  sfile.buffer = buf;
  sfile.current = buf;
  INIT_DISASSEMBLE_INFO(info, (FILE *)&sfile, (fprintf_ftype)dyngen_sprintf);
#if defined(HOST_X86_64)
  info.mach = bfd_mach_x86_64;
#endif
  print_address_base = base;
  return print_insn_i386_att(addr, &info);
}
#endif
#endif

#define CONFIG_FORMAT_ELF

#ifdef CONFIG_FORMAT_ELF

/* elf format definitions. We use these macros to test the CPU to
   allow cross compilation (this tool must be ran on the build
   platform) */
#if defined(HOST_I386)

#define ELF_CLASS	ELFCLASS32
#define ELF_ARCH	EM_386
#define elf_check_arch(x) ( ((x) == EM_386) || ((x) == EM_486) )
#undef ELF_USES_RELOCA

#elif defined(HOST_X86_64)

#define ELF_CLASS	ELFCLASS64
#define ELF_ARCH	EM_X86_64
#define elf_check_arch(x) ((x) == EM_X86_64)
#define ELF_USES_RELOCA

#elif defined(HOST_PPC)

#define ELF_CLASS	ELFCLASS32
#define ELF_ARCH	EM_PPC
#define elf_check_arch(x) ((x) == EM_PPC)
#define ELF_USES_RELOCA

#elif defined(HOST_ARM)

#define ELF_CLASS	ELFCLASS32
#define ELF_ARCH	EM_ARM
#define elf_check_arch(x) ((x) == EM_ARM)
#define ELF_USES_RELOC

#elif defined(HOST_M68K)

#define ELF_CLASS	ELFCLASS32
#define ELF_ARCH	EM_68K
#define elf_check_arch(x) ((x) == EM_68K)
#define ELF_USES_RELOCA

#else
#error unsupported CPU - please update the code
#endif

#include "elf-defs.h"

#ifndef ElfW
# if ELF_CLASS == ELFCLASS32
#  define ElfW(x)  Elf32_ ## x
#  define ELFW(x)  ELF32_ ## x
# else
#  define ElfW(x)  Elf64_ ## x
#  define ELFW(x)  ELF64_ ## x
# endif
#endif

#if ELF_CLASS == ELFCLASS32
typedef uint32_t host_ulong;
#define swabls(x) swab32s(x)
#else
typedef uint64_t host_ulong;
#define swabls(x) swab64s(x)
#endif

typedef ElfW(Ehdr) elfhdr;
typedef ElfW(Shdr) elf_shdr;
typedef ElfW(Phdr) elf_phdr;
typedef ElfW(Rel)  elf_rel;
typedef ElfW(Rela) elf_rela;

#ifdef ELF_USES_RELOCA
#define ELF_RELOC elf_rela
#define SHT_RELOC SHT_RELA
#else
#define ELF_RELOC elf_rel
#define SHT_RELOC SHT_REL
#endif

#define EXE_RELOC ELF_RELOC
#define EXE_SYM ElfW(Sym)

#endif /* CONFIG_FORMAT_ELF */

enum {
    OUT_GEN_OP_ALL,
};

/* all dynamically generated functions begin with this code */
#define OP_PREFIX "op_"

int do_swap;

void __attribute__((noreturn)) __attribute__((format (printf, 1, 2))) error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "dyngen: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}

void *load_data(int fd, long offset, unsigned int size)
{
    char *data;

    data = malloc(size);
    if (!data)
        return NULL;
    lseek(fd, offset, SEEK_SET);
    if (read(fd, data, size) != size) {
        free(data);
        return NULL;
    }
    return data;
}

int strstart(const char *str, const char *val, const char **ptr)
{
    const char *p, *q;
    p = str;
    q = val;
    while (*q != '\0') {
        if (*p != *q)
            return 0;
        p++;
        q++;
    }
    if (ptr)
        *ptr = p;
    return 1;
}

void pstrcpy(char *buf, int buf_size, const char *str)
{
    int c;
    char *q = buf;

    if (buf_size <= 0)
        return;

    for(;;) {
        c = *str++;
        if (c == 0 || q >= buf + buf_size - 1)
            break;
        *q++ = c;
    }
    *q = '\0';
}

void swab16s(uint16_t *p)
{
    *p = bswap_16(*p);
}

void swab32s(uint32_t *p)
{
    *p = bswap_32(*p);
}

void swab64s(uint64_t *p)
{
    *p = bswap_64(*p);
}

uint16_t get16(uint16_t *p)
{
    uint16_t val;
    val = *p;
    if (do_swap)
        val = bswap_16(val);
    return val;
}

uint32_t get32(uint32_t *p)
{
    uint32_t val;
    val = *p;
    if (do_swap)
        val = bswap_32(val);
    return val;
}

void put16(uint16_t *p, uint16_t val)
{
    if (do_swap)
        val = bswap_16(val);
    *p = val;
}

void put32(uint32_t *p, uint32_t val)
{
    if (do_swap)
        val = bswap_32(val);
    *p = val;
}

static int is_op_param(const char *sym_name, const char **ptr)
{
	return
		strstart(sym_name, "__op_param", ptr) || strstart(sym_name, "_op_param", ptr) ||
		strstart(sym_name, "__op_PARAM", ptr) || strstart(sym_name, "_op_PARAM", ptr);
}

static int is_op_jmp(const char *sym_name, const char **ptr)
{
	return strstart(sym_name, "__op_jmp", ptr) || strstart(sym_name, "_op_jmp", ptr);
}

static int is_op_gen_label(const char *sym_name, const char **ptr)
{
	return strstart(sym_name, "__op_gen_label", ptr) || strstart(sym_name, "_op_gen_label", ptr);
}

/* generate op code */
void gen_code(const char *name, const char *demangled_name,
              host_ulong offset, host_ulong size, 
              FILE *outfile, int gen_switch, const char *prefix);
void patch_relocations(FILE *outfile, const char *name, host_ulong size, host_ulong start_offset, int copy_size);

static void do_print_code(FILE *outfile, const char *name, const uint8_t *code_p, int code_size, int is_code)
{
  int i, b;
  fprintf(outfile, "    static const uint8 %s[] = {", name);
#ifdef DYNGEN_PRETTY_PRINT
  if (is_code) {
    const int BYTES_PER_LINE = 5;
    uint8_t out[1024];
    int outindex = 0;
    char buf[1024];
    uintptr_t addr = (uintptr_t)code_p;
    uintptr_t end_addr = addr + code_size;
    int ip = 0;
    fprintf(outfile, "\n");
    while (addr < end_addr) {
      int num = pretty_print(buf, (uintptr_t)addr, (uintptr_t)code_p);
      int max_num = num > BYTES_PER_LINE ? num : BYTES_PER_LINE;
      for (i = 0; i < max_num; i++) {
        if ((i % BYTES_PER_LINE) == 0)
          fprintf(outfile, "/* %04x */  ", ip);
        if (i < num) {
          fprintf(outfile, "0x%02x", (out[outindex++] = code_p[ip++]));
          if (ip != code_size)
            fprintf(outfile, ", ");
          else
            fprintf(outfile, "  ");
        }
        else
          fprintf(outfile, "      ");
        if (i == BYTES_PER_LINE - 1)
          fprintf(outfile, "/* %s */", buf);
        if ((i + 1) % BYTES_PER_LINE == 0 || i == max_num - 1)
          fprintf(outfile, "\n");
      }
      addr += num;
    }
    fprintf(outfile, "    };\n");

    /* sanity check we have not forgotten any byte */
    assert(outindex == code_size);
    assert(memcmp(code_p, out, code_size) == 0);
    return;
  }
#endif
  for (i = 0; i < code_size; i++) {
    if ((i % 12) == 0) {
      if (i != 0)
        fprintf(outfile, ",");
      fprintf(outfile, "\n       ");
    }
    else
      fprintf(outfile, ", ");
    fprintf(outfile, "0x%02x", code_p[i]);
  }
  fprintf(outfile, "\n    };\n");
}

static void print_code(FILE *outfile, const char *name, const uint8_t *code_p, int code_size)
{
  char *code_name;
  code_name = alloca(strlen(name) + 5);
  strcpy(code_name, name);
  strcat(code_name, "_code");
  do_print_code(outfile, code_name, code_p, code_size, 1);
}

static void print_data(FILE *outfile, const char *name, const uint8_t *data, int data_size)
{
  do_print_code(outfile, name, data, data_size, 0);
}

static char *gen_dot_prefix(const char *sym_name)
{
  static char name[256];
  assert(sym_name[0] == '.');
  snprintf(name, sizeof(name), "dot_%s", sym_name + 1);
  return name;
}


/* executable information */
EXE_SYM *symtab;
int nb_syms;
int text_shndx;
int data_shndx;
uint8_t *text;
uint8_t *data;
uint8_t *literal16;
EXE_RELOC *relocs;
int nb_relocs;

#ifdef CONFIG_FORMAT_ELF

/* ELF file info */
elf_shdr *shdr;
uint8_t **sdata;
elfhdr ehdr;
char *strtab;

int elf_must_swap(elfhdr *h)
{
  union {
      uint32_t i;
      uint8_t b[4];
  } swaptest;

  swaptest.i = 1;
  return (h->e_ident[EI_DATA] == ELFDATA2MSB) != 
      (swaptest.b[0] == 0);
}
  
void elf_swap_ehdr(elfhdr *h)
{
    swab16s(&h->e_type);			/* Object file type */
    swab16s(&h->	e_machine);		/* Architecture */
    swab32s(&h->	e_version);		/* Object file version */
    swabls(&h->	e_entry);		/* Entry point virtual address */
    swabls(&h->	e_phoff);		/* Program header table file offset */
    swabls(&h->	e_shoff);		/* Section header table file offset */
    swab32s(&h->	e_flags);		/* Processor-specific flags */
    swab16s(&h->	e_ehsize);		/* ELF header size in bytes */
    swab16s(&h->	e_phentsize);		/* Program header table entry size */
    swab16s(&h->	e_phnum);		/* Program header table entry count */
    swab16s(&h->	e_shentsize);		/* Section header table entry size */
    swab16s(&h->	e_shnum);		/* Section header table entry count */
    swab16s(&h->	e_shstrndx);		/* Section header string table index */
}

void elf_swap_shdr(elf_shdr *h)
{
  swab32s(&h->	sh_name);		/* Section name (string tbl index) */
  swab32s(&h->	sh_type);		/* Section type */
  swabls(&h->	sh_flags);		/* Section flags */
  swabls(&h->	sh_addr);		/* Section virtual addr at execution */
  swabls(&h->	sh_offset);		/* Section file offset */
  swabls(&h->	sh_size);		/* Section size in bytes */
  swab32s(&h->	sh_link);		/* Link to another section */
  swab32s(&h->	sh_info);		/* Additional section information */
  swabls(&h->	sh_addralign);		/* Section alignment */
  swabls(&h->	sh_entsize);		/* Entry size if section holds table */
}

void elf_swap_phdr(elf_phdr *h)
{
    swab32s(&h->p_type);			/* Segment type */
    swabls(&h->p_offset);		/* Segment file offset */
    swabls(&h->p_vaddr);		/* Segment virtual address */
    swabls(&h->p_paddr);		/* Segment physical address */
    swabls(&h->p_filesz);		/* Segment size in file */
    swabls(&h->p_memsz);		/* Segment size in memory */
    swab32s(&h->p_flags);		/* Segment flags */
    swabls(&h->p_align);		/* Segment alignment */
}

void elf_swap_rel(ELF_RELOC *rel)
{
    swabls(&rel->r_offset);
    swabls(&rel->r_info);
#ifdef ELF_USES_RELOCA
    swabls(&rel->r_addend);
#endif
}

elf_shdr *find_elf_section(elf_shdr *shdr, int shnum, const char *shstr, 
                                  const char *name)
{
    int i;
    const char *shname;
    elf_shdr *sec;

    for(i = 0; i < shnum; i++) {
        sec = &shdr[i];
        if (!sec->sh_name)
            continue;
        shname = shstr + sec->sh_name;
        if (!strcmp(shname, name))
            return sec;
    }
    return NULL;
}

static int do_find_reloc(int sh_index, ElfW(Word) type)
{
    elf_shdr *sec;
    int i;

    for(i = 0; i < ehdr.e_shnum; i++) {
        sec = &shdr[i];
        if (sec->sh_type == type && sec->sh_info == sh_index) 
            return i;
    }
    return 0;
}

static int find_reloc(int sh_index)
{
    return do_find_reloc(sh_index, SHT_RELOC);
}

static host_ulong get_rel_offset(EXE_RELOC *rel)
{
    return rel->r_offset;
}

static char *get_rel_sym_name(EXE_RELOC *rel)
{
    return strtab + symtab[ELFW(R_SYM)(rel->r_info)].st_name;
}

static char *get_sym_name(EXE_SYM *sym)
{
    return strtab + sym->st_name;
}

/* load an elf object file */
int load_object(const char *filename, FILE *outfile)
{
    int fd;
    elf_shdr *sec, *symtab_sec, *strtab_sec, *text_sec;
    int i, j;
    ElfW(Sym) *sym;
    char *shstr;
    ELF_RELOC *rel;
    elf_shdr *data_sec;
    elf_shdr *rodata_cst4_sec;
    uint8_t *rodata_cst4 = NULL;
    int rodata_cst4_shndx;
    elf_shdr *rodata_cst8_sec;
    uint8_t *rodata_cst8 = NULL;
    int rodata_cst8_shndx;
    elf_shdr *rodata_cst16_sec;
    uint8_t *rodata_cst16 = NULL;
    int rodata_cst16_shndx;
    
    fd = open(filename, O_RDONLY);
    if (fd < 0) 
        error("can't open file '%s'", filename);
    
    /* Read ELF header.  */
    if (read(fd, &ehdr, sizeof (ehdr)) != sizeof (ehdr))
        error("unable to read file header");

    /* Check ELF identification.  */
    if (ehdr.e_ident[EI_MAG0] != ELFMAG0
     || ehdr.e_ident[EI_MAG1] != ELFMAG1
     || ehdr.e_ident[EI_MAG2] != ELFMAG2
     || ehdr.e_ident[EI_MAG3] != ELFMAG3
     || ehdr.e_ident[EI_VERSION] != EV_CURRENT) {
        error("bad ELF header");
    }

    do_swap = elf_must_swap(&ehdr);
    if (do_swap)
        elf_swap_ehdr(&ehdr);
    if (ehdr.e_ident[EI_CLASS] != ELF_CLASS)
        error("Unsupported ELF class");
    if (ehdr.e_type != ET_REL)
        error("ELF object file expected");
    if (ehdr.e_version != EV_CURRENT)
        error("Invalid ELF version");
    if (!elf_check_arch(ehdr.e_machine))
        error("Unsupported CPU (e_machine=%d)", ehdr.e_machine);

    /* read section headers */
    shdr = load_data(fd, ehdr.e_shoff, ehdr.e_shnum * sizeof(elf_shdr));
    if (do_swap) {
        for(i = 0; i < ehdr.e_shnum; i++) {
            elf_swap_shdr(&shdr[i]);
        }
    }

    /* read all section data */
    sdata = malloc(sizeof(void *) * ehdr.e_shnum);
    memset(sdata, 0, sizeof(void *) * ehdr.e_shnum);
    
    for(i = 0;i < ehdr.e_shnum; i++) {
        sec = &shdr[i];
        if (sec->sh_type != SHT_NOBITS)
            sdata[i] = load_data(fd, sec->sh_offset, sec->sh_size);
    }

    sec = &shdr[ehdr.e_shstrndx];
    shstr = sdata[ehdr.e_shstrndx];

    /* swap relocations */
    for(i = 0; i < ehdr.e_shnum; i++) {
        sec = &shdr[i];
        if (sec->sh_type == SHT_REL || sec->sh_type == SHT_RELA) {
            nb_relocs = sec->sh_size / sec->sh_entsize;
            if (do_swap) {
                for(j = 0, rel = (ELF_RELOC *)sdata[i]; j < nb_relocs; j++, rel++)
                    elf_swap_rel(rel);
            }
        }
    }

    /* data section */
    data_sec = find_elf_section(shdr, ehdr.e_shnum, shstr, ".data");
    if (data_sec) {
        data_shndx = data_sec - shdr;
        data = sdata[data_shndx];
    }
    else {
        data_shndx = -1;
        data = NULL;
    }

    /* rodata sections */
    rodata_cst4_sec = find_elf_section(shdr, ehdr.e_shnum, shstr, ".rodata.cst4");
    if (rodata_cst4_sec) {
      rodata_cst4_shndx = rodata_cst4_sec - shdr;
      rodata_cst4 = sdata[rodata_cst4_shndx];
    }
    rodata_cst8_sec = find_elf_section(shdr, ehdr.e_shnum, shstr, ".rodata.cst8");
    if (rodata_cst8_sec) {
      rodata_cst8_shndx = rodata_cst8_sec - shdr;
      rodata_cst8 = sdata[rodata_cst8_shndx];
    }
    rodata_cst16_sec = find_elf_section(shdr, ehdr.e_shnum, shstr, ".rodata.cst16");
    if (rodata_cst16_sec) {
      rodata_cst16_shndx = rodata_cst16_sec - shdr;
      rodata_cst16 = sdata[rodata_cst16_shndx];
    }

    /* text section */
    text_sec = find_elf_section(shdr, ehdr.e_shnum, shstr, ".text");
    if (!text_sec)
        error("could not find .text section");
    text_shndx = text_sec - shdr;
    text = sdata[text_shndx];

    /* find text relocations, if any */
    relocs = NULL;
    nb_relocs = 0;
    i = find_reloc(text_shndx);
    if (i != 0) {
        relocs = (ELF_RELOC *)sdata[i];
        nb_relocs = shdr[i].sh_size / shdr[i].sh_entsize;
    }

    symtab_sec = find_elf_section(shdr, ehdr.e_shnum, shstr, ".symtab");
    if (!symtab_sec)
        error("could not find .symtab section");
    strtab_sec = &shdr[symtab_sec->sh_link];

    symtab = (ElfW(Sym) *)sdata[symtab_sec - shdr];
    strtab = sdata[symtab_sec->sh_link];
    
    nb_syms = symtab_sec->sh_size / sizeof(ElfW(Sym));
    if (do_swap) {
        for(i = 0, sym = symtab; i < nb_syms; i++, sym++) {
            swab32s(&sym->st_name);
            swabls(&sym->st_value);
            swabls(&sym->st_size);
            swab16s(&sym->st_shndx);
        }
    }
    close(fd);

    {
        int status;
        size_t nf, nd = 256;
        char *demangled_name, *func_name;
        if ((demangled_name = malloc(nd)) == NULL)
            return -1;
        if ((func_name = malloc(nf = nd)) == NULL) {
            free(demangled_name);
            return -1;
        }

        for(i = 0, sym = symtab; i < nb_syms; i++, sym++) {
            const char *name;
            name = get_sym_name(sym);
            /* emit local symbols */
            if (strstart(name, ".LC", NULL)) {
                const char *dot_name = gen_dot_prefix(name);
                fprintf(outfile, "DEFINE_GEN(gen_const_%s,uint8 *,(void))\n", dot_name);
                fprintf(outfile, "#ifdef DYNGEN_IMPL\n");
                fprintf(outfile, "{\n");
                int dot_size = 0;
                if (sym->st_shndx == (rodata_cst16_sec - shdr))
                    print_data(outfile, dot_name, rodata_cst16 + sym->st_value, (dot_size = 16));
                else if (sym->st_shndx == (rodata_cst8_sec - shdr))
                    print_data(outfile, dot_name, rodata_cst8 + sym->st_value,  (dot_size = 8));
                else if (sym->st_shndx == (rodata_cst4_sec - shdr))
                    print_data(outfile, dot_name, rodata_cst4 + sym->st_value,  (dot_size = 4));
                else
                    error("invalid section for local data %s (%x)\n", name, sym->st_shndx);
                fprintf(outfile, "    static uint8 *data_p = NULL;\n");
                fprintf(outfile, "    if (data_p == NULL)\n");
                fprintf(outfile, "        data_p = copy_data(%s, %d);\n", dot_name, dot_size);
                fprintf(outfile, "    return data_p;\n");
                fprintf(outfile, "}\n");
                fprintf(outfile, "#endif\n");
            }
        }

        free(func_name);
        free(demangled_name);
    }
    return 0;
}

#endif /* CONFIG_FORMAT_ELF */


    

void get_reloc_expr(char *name, int name_size, const char *sym_name)
{
    const char *p;
    char *demangled;
    char demangled_buf[256];
    size_t nd = sizeof(demangled_buf);
    int status;
    
    demangled = cxx_demangle(sym_name, demangled_buf, &nd, &status);
    if (!status && demangled)
        sym_name = demangled;
    if (is_op_param(sym_name, &p)) {
        snprintf(name, name_size, "param%s", p);
    } else if (is_op_gen_label(sym_name, &p)) {
        snprintf(name, name_size, "gen_labels[param%s]", p);
    } else if (strstart(sym_name, ".LC", NULL)) {
        snprintf(name, name_size, "(long)(gen_const_%s())", gen_dot_prefix(sym_name));	
    } else {
        snprintf(name, name_size, "(long)(&%s)", sym_name);
    }
}

#ifdef HOST_ARM

int arm_emit_ldr_info(const char *name, unsigned long start_offset,
                      FILE *outfile, uint8_t *p_start, uint8_t *p_end,
                      ELF_RELOC *relocs, int nb_relocs)
{
    uint8_t *p;
    uint32_t insn;
    int offset, min_offset, pc_offset, data_size;
    uint8_t data_allocated[1024];
    unsigned int data_index;
    
    memset(data_allocated, 0, sizeof(data_allocated));
    
    p = p_start;
    min_offset = p_end - p_start;
    while (p < p_start + min_offset) {
        insn = get32((uint32_t *)p);
        if ((insn & 0x0d5f0000) == 0x051f0000) {
            /* ldr reg, [pc, #im] */
            offset = insn & 0xfff;
            if (!(insn & 0x00800000))
                        offset = -offset;
            if ((offset & 3) !=0)
                error("%s:%04x: ldr pc offset must be 32 bit aligned", 
                      name, start_offset + p - p_start);
            pc_offset = p - p_start + offset + 8;
            if (pc_offset <= (p - p_start) || 
                pc_offset >= (p_end - p_start))
                error("%s:%04x: ldr pc offset must point inside the function code", 
                      name, start_offset + p - p_start);
            if (pc_offset < min_offset)
                min_offset = pc_offset;
            if (outfile) {
                /* ldr position */
                fprintf(outfile, "    arm_ldr_ptr->ptr = ptr() + %d;\n", 
                        p - p_start);
                /* ldr data index */
                data_index = ((p_end - p_start) - pc_offset - 4) >> 2;
                fprintf(outfile, "    arm_ldr_ptr->data_ptr = arm_data_ptr + %d;\n", 
                        data_index);
                fprintf(outfile, "    arm_ldr_ptr++;\n");
                if (data_index >= sizeof(data_allocated))
                    error("%s: too many data", name);
                if (!data_allocated[data_index]) {
                    ELF_RELOC *rel;
                    int i, addend, type;
                    const char *sym_name, *p;
                    char relname[1024];

                    data_allocated[data_index] = 1;

                    /* data value */
                    addend = get32((uint32_t *)(p_start + pc_offset));
                    relname[0] = '\0';
                    for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
                        if (rel->r_offset == (pc_offset + start_offset)) {
                            sym_name = get_rel_sym_name(rel);
                            /* the compiler leave some unnecessary references to the code */
                            get_reloc_expr(relname, sizeof(relname), sym_name);
                            type = ELF32_R_TYPE(rel->r_info);
                            if (type != R_ARM_ABS32)
                                error("%s: unsupported data relocation", name);
                            break;
                        }
                    }
                    fprintf(outfile, "    arm_data_ptr[%d] = 0x%x",
                            data_index, addend);
                    if (relname[0] != '\0')
                        fprintf(outfile, " + %s", relname);
                    fprintf(outfile, ";\n");
                }
            }
        }
        p += 4;
    }
    data_size = (p_end - p_start) - min_offset;
    if (data_size > 0 && outfile) {
        fprintf(outfile, "    arm_data_ptr += %d;\n", data_size >> 2);
    }

    /* the last instruction must be a mov pc, lr */
    if (p == p_start)
        goto arm_ret_error;
    p -= 4;
    insn = get32((uint32_t *)p);
    if ((insn & 0xffff0000) != 0xe91b0000) {
    arm_ret_error:
        if (!outfile)
            printf("%s: invalid epilog\n", name);
    }
    return p - p_start;	    
}
#endif


#define MAX_ARGS 3

/* generate op code */
void gen_code(const char *name, const char *demangled_name,
              host_ulong offset, host_ulong size, 
              FILE *outfile, int gen_switch, const char *prefix)
{
    int copy_size = 0;
    uint8_t *p_start, *p_end;
    host_ulong start_offset;
    int nb_args, i, n;
    uint8_t args_present[MAX_ARGS];
    const char *sym_name, *p;
    EXE_RELOC *rel;
    int op_execute = 0;
    char demangled_buf[256];
    size_t nd;
    char *demangled;
    int status;

    if (strncmp(name, "op_execute", 10) == 0)
      op_execute = 1;

    /* Compute exact size excluding prologue and epilogue instructions.
     * Increment start_offset to skip epilogue instructions, then compute
     * copy_size the indicate the size of the remaining instructions (in
     * bytes).
     */
    p_start = text + offset;
    p_end = p_start + size;
    start_offset = offset;
    if (op_execute) {
        copy_size = p_end - p_start;
    }
    else
#if defined(HOST_I386) || defined(HOST_X86_64)
    {
        uint8_t *p;
        p = p_end - 1;
        if (p == p_start)
            error("empty code for %s", name);
        while (*p != 0xc3) {
            p--;
            if (p <= p_start)
                error("ret or jmp expected at the end of %s", name);
        }
        copy_size = p - p_start;
    }
#elif defined(HOST_PPC)
    {
        uint8_t *p;
        p = (void *)(p_end - 4);
        if (p == p_start)
            error("empty code for %s", name);
        if (get32((uint32_t *)p) != 0x4e800020)
            error("blr expected at the end of %s", name);
        copy_size = p - p_start;
    }
#elif defined(HOST_ARM)
    {
        if ((p_end - p_start) <= 16)
            error("%s: function too small", name);
        if (get32((uint32_t *)p_start) != 0xe1a0c00d ||
            (get32((uint32_t *)(p_start + 4)) & 0xffff0000) != 0xe92d0000 ||
            get32((uint32_t *)(p_start + 8)) != 0xe24cb004)
            error("%s: invalid prolog", name);
        p_start += 12;
        start_offset += 12;
        copy_size = arm_emit_ldr_info(name, start_offset, NULL, p_start, p_end, 
                                      relocs, nb_relocs);
    }
#elif defined(HOST_M68K)
    {
        uint8_t *p;
        p = (void *)(p_end - 2);
        if (p == p_start)
            error("empty code for %s", name);
        // remove NOP's, probably added for alignment
        while ((get16((uint16_t *)p) == 0x4e71) &&
               (p>p_start)) 
            p -= 2;
        if (get16((uint16_t *)p) != 0x4e75)
            error("rts expected at the end of %s", name);
        copy_size = p - p_start;
    }
#else
#error unsupported CPU
#endif

    

    /* compute the number of arguments by looking at the relocations */
    for(i = 0;i < MAX_ARGS; i++)
        args_present[i] = 0;

    for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
        host_ulong offset = get_rel_offset(rel);
        if (offset >= start_offset &&
	    offset < start_offset + (p_end - p_start)) {
            sym_name = get_rel_sym_name(rel);
            if(!sym_name)
                continue;
            nd = sizeof(demangled_buf);
            demangled = cxx_demangle(sym_name, demangled_buf, &nd, &status);
            if (!status && demangled)
                sym_name = demangled;
            if (is_op_param(sym_name, &p)) {
                n = strtoul(p, NULL, 10);
                if (n > MAX_ARGS)
                    error("too many arguments in %s", name);
                args_present[n - 1] = 1;
            }
        }
    }
    
    nb_args = 0;
    while (nb_args < MAX_ARGS && args_present[nb_args])
        nb_args++;
    for(i = nb_args; i < MAX_ARGS; i++) {
        if (args_present[i])
            error("inconsistent argument numbering in %s", name);
    }

    assert(gen_switch == 3);
    if (gen_switch == 3) {
        const char *func_name = name;
        if (prefix && strstr(func_name, prefix) == func_name)
          func_name += strlen(prefix);

        fprintf(outfile, "DEFINE_GEN(gen_%s,void,(", func_name);
        if (nb_args == 0) {
            fprintf(outfile, "void");
        } else {
            for(i = 0; i < nb_args; i++) {
                if (i != 0)
                    fprintf(outfile, ", ");
                fprintf(outfile, "long param%d", i + 1);
            }
        }
        fprintf(outfile, "))\n");
        fprintf(outfile, "#ifdef DYNGEN_IMPL\n");
        fprintf(outfile, "#define HAVE_gen_%s\n", func_name);
        fprintf(outfile, "{\n");
        print_code(outfile, name, p_start + start_offset - offset, copy_size);

        for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
            host_ulong offset = get_rel_offset(rel);
            if (offset >= start_offset &&
                offset < start_offset + (p_end - p_start)) {
                sym_name = get_rel_sym_name(rel);
                if(!sym_name)
                    continue;
                nd = sizeof(demangled_buf);
                demangled = cxx_demangle(sym_name, demangled_buf, &nd, &status);
                if (!status && demangled)
                    sym_name = demangled;
                if (*sym_name && 
                    !is_op_param(sym_name, NULL) &&
                    !is_op_jmp(sym_name, NULL) &&
                    !strstart(sym_name, ".LC", NULL))
                  error("unexpected external symbol %s", sym_name);
            }
        }

        fprintf(outfile, "    copy_block(%s_code, %d);\n", name, copy_size);

        /* emit code offset information */
        {
            EXE_SYM *sym;
            const char *sym_name, *p;
            unsigned long val;
            int n;

            for(i = 0, sym = symtab; i < nb_syms; i++, sym++) {
                sym_name = get_sym_name(sym);
                if (strstart(sym_name, "__op_label", &p)) {
                    uint8_t *ptr;
                    unsigned long offset;
                    
                    /* test if the variable refers to a label inside
                       the code we are generating */
                    ptr = sdata[sym->st_shndx];
                    if (!ptr)
                        error("__op_labelN in invalid section");
                    offset = sym->st_value;
                    val = *(unsigned long *)(ptr + offset);
#ifdef ELF_USES_RELOCA
                    {
                        int reloc_shndx, nb_relocs1, j;

                        /* try to find a matching relocation */
                        reloc_shndx = find_reloc(sym->st_shndx);
                        if (reloc_shndx) {
                            nb_relocs1 = shdr[reloc_shndx].sh_size / 
                                shdr[reloc_shndx].sh_entsize;
                            rel = (ELF_RELOC *)sdata[reloc_shndx];
                            for(j = 0; j < nb_relocs1; j++) {
                                if (rel->r_offset == offset) {
                                    val = rel->r_addend;
                                    break;
                                }
                                rel++;
                            }
                        }
                    }
#endif                    

                    if (val >= start_offset && val < start_offset + copy_size) {
                        n = strtol(p, NULL, 10);
                        fprintf(outfile, "    label_offsets[%d] = %d + (code_ptr() - gen_code_buf);\n", n, val - start_offset);
                    }
                }
            }
        }

        /* patch relocations */
        patch_relocations(outfile, name, size, start_offset, copy_size);
        fprintf(outfile, "    inc_code_ptr(%d);\n", copy_size);
        fprintf(outfile, "}\n");
        fprintf(outfile, "#endif\n");
        fprintf(outfile, "\n");
    }
}

void patch_relocations(FILE *outfile, const char *name, host_ulong size, host_ulong start_offset, int copy_size)
{
	EXE_RELOC *rel;
	int i;
#if defined(HOST_I386)
	char final_sym_name[256];
	const char *sym_name;
	const char *p;
	int type;
	int addend;
	for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
		if (rel->r_offset >= start_offset &&
			rel->r_offset < start_offset + copy_size) {
			sym_name = get_rel_sym_name(rel);
			if (is_op_jmp(sym_name, &p)) {
				int n;
				n = strtol(p, NULL, 10);
				/* __op_jmp relocations are done at
					runtime to do translated block
					chaining: the offset of the instruction
					needs to be stored */
				fprintf(outfile, "    jmp_addr[%d] = code_ptr() + %d;\n",
					n, rel->r_offset - start_offset);
				continue;
			}

			get_reloc_expr(final_sym_name, sizeof(final_sym_name), sym_name);
			addend = get32((uint32_t *)(text + rel->r_offset));
			type = ELF32_R_TYPE(rel->r_info);
			switch(type) {
			case R_386_32:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s + %d;\n", 
					rel->r_offset - start_offset, final_sym_name, addend);
				break;
			case R_386_PC32:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s - (long)(code_ptr() + %d) + %d;\n", 
					rel->r_offset - start_offset, final_sym_name, rel->r_offset - start_offset, addend);
				break;
			default:
				error("unsupported i386 relocation (%d)", type);
			}
		}
	}
#elif defined(HOST_X86_64)
	char final_sym_name[256];
	const char *sym_name;
	const char *p;
	int type;
	int addend;
	for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
		if (rel->r_offset >= start_offset &&
			rel->r_offset < start_offset + copy_size) {
			int slide;
			sym_name = strtab + symtab[ELFW(R_SYM)(rel->r_info)].st_name;
			if (is_op_jmp(sym_name, &p)) {
				int n;
				n = strtol(p, NULL, 10);
				/* __op_jmp relocations are done at
					runtime to do translated block
					chaining: the offset of the instruction
					needs to be stored */
				fprintf(outfile, "    jmp_addr[%d] = code_ptr() + %d;\n",
					n, rel->r_offset - start_offset);
				continue;
			}

			slide = rel->r_offset - start_offset;
			get_reloc_expr(final_sym_name, sizeof(final_sym_name), sym_name);
			type = ELF32_R_TYPE(rel->r_info);
			addend = rel->r_addend;
			switch(type) {
			case R_X86_64_64:
				fprintf(outfile, "    *(uintptr *)(code_ptr() + %d) = (uintptr)%s + %d;\n", slide, final_sym_name, addend);
				break;
			case R_X86_64_32:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = (uint32_t)%s + %d;\n", slide, final_sym_name, addend);
				break;
			case R_X86_64_32S:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = (int32_t)%s + %d;\n", slide, final_sym_name, addend);
				break;
			case R_X86_64_PC32:
			case R_X86_64_PLT32:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s - (long)(code_ptr() + %d) + %d;\n", 
					slide, final_sym_name, slide, addend);
				break;
			default:
				error("unsupported AMD64 relocation (%d)", type);
			}
		}
	}
#elif defined(HOST_PPC)
	char final_sym_name[256];
	const char *sym_name;
	const char *p;
	int type;
	int addend;
	for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
		if (rel->r_offset >= start_offset &&
			rel->r_offset < start_offset + copy_size) {
			int slide;
			sym_name = strtab + symtab[ELFW(R_SYM)(rel->r_info)].st_name;
			if (is_op_jmp(sym_name, &p)) {
				int n;
				n = strtol(p, NULL, 10);
				/* __op_jmp relocations are done at
					runtime to do translated block
					chaining: the offset of the instruction
					needs to be stored */
				fprintf(outfile, "    jmp_addr[%d] = code_ptr() + %d;\n",
					n, rel->r_offset - start_offset);
				continue;
			}

			slide = rel->r_offset - start_offset;
			get_reloc_expr(final_sym_name, sizeof(final_sym_name), sym_name);
			type = ELF32_R_TYPE(rel->r_info);
			addend = rel->r_addend;
			switch(type) {
			case R_PPC_ADDR32:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s + %d;\n", 
					slide, final_sym_name, addend);
				break;
			case R_PPC_ADDR16_LO:
				fprintf(outfile, "    *(uint16_t *)(code_ptr() + %d) = (%s + %d);\n", 
					slide, final_sym_name, addend);
				break;
			case R_PPC_ADDR16_HI:
				fprintf(outfile, "    *(uint16_t *)(code_ptr() + %d) = (%s + %d) >> 16;\n", 
					slide, final_sym_name, addend);
				break;
			case R_PPC_ADDR16_HA:
				fprintf(outfile, "    *(uint16_t *)(code_ptr() + %d) = (%s + %d + 0x8000) >> 16;\n", 
					slide, final_sym_name, addend);
				break;
			case R_PPC_REL24:
				/* warning: must be at 32 MB distancy */
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = (*(uint32_t *)(code_ptr() + %d) & ~0x03fffffc) | ((%s - (long)(code_ptr() + %d) + %d) & 0x03fffffc);\n", 
					slide, slide, final_sym_name, slide, addend);
				break;
			default:
				error("unsupported powerpc relocation (%d)", type);
			}
		}
	}
#elif defined(HOST_ARM)
	char final_sym_name[256];
	const char *sym_name;
	int type;
	int addend;

	arm_emit_ldr_info(final_sym_name, start_offset, outfile, p_start, p_end,
		relocs, nb_relocs);

	for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
		if (rel->r_offset >= start_offset &&
			rel->r_offset < start_offset + copy_size) {
			sym_name = strtab + symtab[ELFW(R_SYM)(rel->r_info)].st_name;
			/* the compiler leave some unnecessary references to the code */
			if (sym_name[0] == '\0')
				continue;
			get_reloc_expr(final_sym_name, sizeof(final_sym_name), sym_name);
			type = ELF32_R_TYPE(rel->r_info);
			addend = get32((uint32_t *)(text + rel->r_offset));
			switch(type) {
			case R_ARM_ABS32:
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s + %d;\n", 
					rel->r_offset - start_offset, final_sym_name, addend);
				break;
			case R_ARM_PC24:
				fprintf(outfile, "    arm_reloc_pc24((uint32_t *)(code_ptr() + %d), 0x%x, %s);\n", 
					rel->r_offset - start_offset, addend, final_sym_name);
				break;
			default:
				error("unsupported arm relocation (%d)", type);
			}
		}
	}
#elif defined(HOST_M68K)
	char final_sym_name[256];
	const char *sym_name;
	int type;
	int addend;
	Elf32_Sym *sym;
	for(i = 0, rel = relocs;i < nb_relocs; i++, rel++) {
		if (rel->r_offset >= start_offset &&
			rel->r_offset < start_offset + copy_size) {
			sym = &(symtab[ELFW(R_SYM)(rel->r_info)]);
			sym_name = strtab + symtab[ELFW(R_SYM)(rel->r_info)].st_name;
			get_reloc_expr(final_sym_name, sizeof(final_sym_name), sym_name);
			type = ELF32_R_TYPE(rel->r_info);
			addend = get32((uint32_t *)(text + rel->r_offset)) + rel->r_addend;
			switch(type) {
			case R_68K_32:
				fprintf(outfile, "    /* R_68K_32 RELOC, offset %x */\n", rel->r_offset) ;
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s + %#x;\n", 
					rel->r_offset - start_offset, final_sym_name, addend );
				break;
			case R_68K_PC32:
				fprintf(outfile, "    /* R_68K_PC32 RELOC, offset %x */\n", rel->r_offset);
				fprintf(outfile, "    *(uint32_t *)(code_ptr() + %d) = %s - (long)(code_ptr() + %#x) + %#x;\n", 
					rel->r_offset - start_offset, final_sym_name, rel->r_offset - start_offset, /*sym->st_value+*/ addend);
				break;
			default:
				error("unsupported m68k relocation (%d)", type);
			}
		}
	}
#else
#error unsupported CPU
#endif
}

int gen_file(FILE *outfile, int out_type)
{
	int i;
	EXE_SYM *sym;

	assert(out_type == OUT_GEN_OP_ALL);
	if (out_type == OUT_GEN_OP_ALL) {
		int status;
		size_t nf, nd = 256;
		char *demangled_name, *func_name;
		if ((demangled_name = malloc(nd)) == NULL)
			return -1;
		if ((func_name = malloc(nf = nd)) == NULL) {
			free(demangled_name);
			return -1;
		}

		fprintf(outfile, "#ifndef DEFINE_CST\n");
		fprintf(outfile, "#define DEFINE_CST(NAME, VALUE)\n");
		fprintf(outfile, "#endif\n");
		for(i = 0, sym = symtab; i < nb_syms; i++, sym++) {
			const char *name;
			name = get_sym_name(sym);
			if (strstart(name, OP_PREFIX "execute", NULL)) {
				/* skip Exception handlers */
				if (strchr(name, '.'))
					continue;
				strcpy(func_name, name);
				if (sym->st_shndx != text_shndx)
					error("invalid section for opcode (0x%x)", sym->st_shndx);
				gen_code(func_name, NULL, sym->st_value, sym->st_size, outfile, 3, NULL);
			}
			else if (strstart(name, OP_PREFIX "exec_return_offset", NULL)) {
				host_ulong *long_p;
				if (sym->st_shndx != data_shndx)
					error("invalid section for data (0x%x)", sym->st_shndx);
				if (data == NULL)
					error("no .data section found");
				fprintf(outfile, "DEFINE_CST(%s,0x%xL)\n\n", name, *((host_ulong *)(data + sym->st_value)));
			}
			else if (strstart(name, OP_PREFIX "invoke", NULL)) {
				const char *prefix = "helper_";
				strcpy(func_name, prefix);
				strcat(func_name, name);
				if (sym->st_shndx != text_shndx)
					error("invalid section for opcode (0x%x)", sym->st_shndx);
				gen_code(func_name, NULL, sym->st_value, sym->st_size, outfile, 3, prefix);
			}
			else {
				/* demangle C++ symbols */
				nd = 256;
				demangled_name = cxx_demangle(name, demangled_name, &nd, &status);
				if (status == 0 && strstart(demangled_name, OP_PREFIX, NULL)) {
					/* get real function name */
					char *p = strchr(demangled_name, '(');
					if (p && !strstart(p, "()::label", NULL)) {
						int func_name_length = p - demangled_name;
						if (nd > nf) {
							char *new_func_name;
							nf = nd;
							if ((new_func_name = realloc(func_name, nf)) == NULL) {
								free(func_name);
								return -1;
							}
							func_name = new_func_name;
						}
						strncpy(func_name, demangled_name, func_name_length);
						func_name[func_name_length] = '\0';
						/* emit code generator */
						if (sym->st_shndx != text_shndx)
							error("invalid section for opcode (%s:0x%x)", name, sym->st_shndx);
						gen_code(func_name, demangled_name, sym->st_value, sym->st_size, outfile, 3, NULL);
					}
				}
			}
		}
		fprintf(outfile, "#undef DEFINE_CST\n");
		fprintf(outfile, "#undef DEFINE_GEN\n");

		free(func_name);
		free(demangled_name);
	}

	return 0;
}

void usage(void)
{
    printf("dyngen (c) 2003-2004 Fabrice Bellard\n"
           "usage: dyngen [-o outfile] objfile\n"
           "Generate a dynamic code generator from an object file\n"
           );
    exit(1);
}

int main(int argc, char **argv)
{
    int c, out_type;
    const char *filename, *outfilename;
    FILE *outfile;

    outfilename = "out.c";
    out_type = OUT_GEN_OP_ALL;
    for(;;) {
        c = getopt(argc, argv, "ho:");
        if (c == -1)
            break;
        switch(c) {
        case 'h':
            usage();
            break;
        case 'o':
            outfilename = optarg;
            break;
        }
    }
    if (optind >= argc)
        usage();
    filename = argv[optind];
    outfile = fopen(outfilename, "w");
    if (!outfile)
        error("could not open '%s'", outfilename);

    load_object(filename, outfile);
    gen_file(outfile, out_type);
    fclose(outfile);
    return 0;
}

/*
  Local variables:
  tab-width: 4
  indent-tabs-mode: nil
  End:
 */
