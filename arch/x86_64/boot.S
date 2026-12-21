/* Multiboot v1 enters in 32-bit protected mode with paging disabled. */
.set MULTIBOOT_MAGIC, 0x1BADB002
.set MULTIBOOT_FLAGS, 0x00000003 /* Align modules; request memory information. */
.set MULTIBOOT_CHECKSUM, -(MULTIBOOT_MAGIC + MULTIBOOT_FLAGS)

.section .multiboot, "a"
.align 4
.long MULTIBOOT_MAGIC
.long MULTIBOOT_FLAGS
.long MULTIBOOT_CHECKSUM

.section .text
.extern kernel_main
.global _start
.code32
_start:
    cli
    cld
    movl %eax, boot_magic
    movl %ebx, boot_info
    movl $stack_top, %esp

    /* CPUID extended function 80000001h reports long-mode support in EDX. */
    movl $0x80000000, %eax
    cpuid
    cmpl $0x80000001, %eax
    jb halt_32
    movl $0x80000001, %eax
    cpuid
    testl $(1 << 29), %edx
    jz halt_32

    /* Clear three contiguous pages: PML4, PDPT, and page directory. */
    movl $pml4, %edi
    xorl %eax, %eax
    movl $3072, %ecx
    rep stosl

    /* Identity-map the first 1 GiB with 512 writable 2 MiB pages. */
    movl $pdpt, %eax
    orl $0x3, %eax
    movl %eax, pml4
    movl $0, pml4 + 4

    movl $pd, %eax
    orl $0x3, %eax
    movl %eax, pdpt
    movl $0, pdpt + 4

    movl $pd, %edi
    movl $0x83, %eax /* Present, writable, 2 MiB page. */
    xorl %edx, %edx
    movl $512, %ecx
1:
    movl %eax, (%edi)
    movl %edx, 4(%edi)
    addl $0x200000, %eax
    adcl $0, %edx
    addl $8, %edi
    loop 1b

    /* Enable PAE, load the top-level table, and request long mode. */
    movl %cr4, %eax
    orl $(1 << 5), %eax
    movl %eax, %cr4
    movl $pml4, %eax
    movl %eax, %cr3

    movl $0xC0000080, %ecx /* IA32_EFER */
    rdmsr
    orl $(1 << 8), %eax /* LME */
    wrmsr

    /* Setting CR0.PG activates the long mode requested through EFER.LME. */
    movl %cr0, %eax
    orl $0x80000000, %eax
    movl %eax, %cr0

    lgdt gdt64_pointer
    ljmp $0x08, $long_mode_start

halt_32:
    cli
    hlt
    jmp halt_32

.code64
long_mode_start:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs

    movl $stack_top, %esp
    xorl %ebp, %ebp
    movl boot_magic, %edi
    movl boot_info, %esi
    call kernel_main

halt_64:
    cli
    hlt
    jmp halt_64

.section .rodata
.align 8
gdt64:
    .quad 0x0000000000000000
    .quad 0x00209A0000000000 /* 64-bit code: present, executable, L=1. */
    .quad 0x0000920000000000 /* Flat writable data. */
gdt64_end:
gdt64_pointer:
    .word gdt64_end - gdt64 - 1
    .long gdt64

.section .bss, "aw", @nobits
.align 16
boot_magic:
    .skip 4
boot_info:
    .skip 4

.align 16
stack_bottom:
    .skip 16384
stack_top:

.align 4096
pml4:
    .skip 4096
pdpt:
    .skip 4096
pd:
    .skip 4096

.section .note.GNU-stack, "", @progbits
