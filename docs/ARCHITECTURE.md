# Architecture

## Implemented: early boot and memory-map discovery

Baker currently consists of a single early-boot kernel linked as ELF64 for GDB, then converted without changing loaded addresses or bytes to an ELF32 Multiboot container for QEMU. QEMU's Multiboot loader requires that 32-bit container and enters `_start` in 32-bit protected mode. The bootstrap:

1. Saves the Multiboot magic and information pointer.
2. Checks the CPU's long-mode capability.
3. Builds a PML4, PDPT, and page directory in kernel BSS.
4. Identity-maps the first 1 GiB using 2 MiB pages.
5. Enables PAE and IA32_EFER.LME, activates paging, loads a 64-bit GDT, and far-jumps to long mode.
6. Establishes a 16 KiB stack and calls `kernel_main(magic, info)` using the System V x86_64 ABI.

The freestanding C entry validates the Multiboot handoff and writes diagnostics through the 16550-compatible COM1 UART at I/O port `0x3f8`. Before dereferencing boot data, it checks that the information structure and memory-map byte range lie inside the initial 1 GiB identity map. The parser then bounds every variable-sized entry against the supplied map length, decodes little-endian fields without alignment assumptions, and rejects empty regions and `base + length` overflow. Each reported region is classified as usable only when its Multiboot type is 1; all other types remain reserved. Hosted unit tests cover malformed inputs without adding a hosted dependency to the kernel.

This is discovery only. The parser does not sort regions, reconcile overlaps, or allocate frames. A future allocator must handle those questions and exclude the kernel, boot data, and other reserved extents. The QEMU test adds an `isa-debug-exit` device at port `0xf4`; this is test instrumentation, not a Baker hardware service.

The linker places the kernel at physical address `0x100000`. The Multiboot header is the first loaded section so it remains within the required first 8192 file bytes. Kernel code has no hosted libc, dynamic loader, heap, threads, interrupts, or runtime services. Every kernel object is compiled with explicit `-march=x86-64`; relying on a distribution compiler's default ISA level can emit instructions unsupported by QEMU's `qemu64` CPU.

### Current trust and memory boundaries

All current code runs at privilege level 0. Identity-mapped pages are writable and executable; no NX, SMEP, SMAP, KASLR, or page-level privilege separation has been established yet. The first 1 GiB is mapped regardless of installed RAM, but only known RAM and the low Multiboot information address are accessed. These are explicit early-boot limitations, not security features.

## Intended logical boundaries (not implemented)

The proposed long-term decomposition is:

- **Baker core:** processor entry, physical memory ownership, interrupt routing, execution-environment lifecycle, and privileged hardware policy.
- **Execution environments:** complete operating-system instances with the kernel, drivers, system libraries, services, and user space each application requires.
- **Resource manager:** accounting and enforcement for virtual/physical CPUs, memory extents, devices, interrupt routes, and explicitly shared regions.
- **THE DECIDER:** a policy component that consumes measured demand and health data. It must not bypass enforcement or directly inspect private guest memory.
- **Baker CLI and launcher:** request application environments and expose lifecycle, policy, and diagnostic operations.
- **Device services:** virtual devices, mediated sharing, or explicitly authorized direct assignment. Device support is hardware- and driver-dependent.

No public stable ABI exists yet. Interfaces will be introduced only with an implementation and tests. Shared memory, when eventually implemented, must be represented by explicit bounded grants rather than unrestricted mappings between kernels.

## Incremental order

Correct physical-memory discovery, ownership tracking, interrupt handling, and accounting must precede scheduling policy. A basic deterministic scheduler and measurements must precede THE DECIDER. Foreign-kernel execution requires a separate feasibility gate and an owner-approved hardware-isolation architecture; the implemented boot milestones contain none of it.

## Size budget

The Baker kernel file budget is **1,048,576 bytes**, enforced by `make check`. `make report` prints text, read-only data, initialized data, BSS, total file size, and the linked resident span through BSS. Debug sections remain in the ELF for GDB and therefore count toward the file budget. Guest operating systems, firmware, device models, user-space programs, and installed files are outside this kernel-only budget.
