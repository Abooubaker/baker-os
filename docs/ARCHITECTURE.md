# Architecture

## Implemented: early boot, PMM, interrupt/timer, and task scheduling

Baker currently consists of a single early-boot kernel linked as ELF64 for GDB, then converted without changing loaded addresses or bytes to an ELF32 Multiboot container for QEMU. QEMU's Multiboot loader requires that 32-bit container and enters `_start` in 32-bit protected mode. The bootstrap:

1. Saves the Multiboot magic and information pointer.
2. Checks the CPU's long-mode capability.
3. Builds a PML4, PDPT, and page directory in kernel BSS.
4. Identity-maps the first 1 GiB using 2 MiB pages.
5. Enables PAE and IA32_EFER.LME, activates paging, loads a 64-bit GDT, and far-jumps to long mode.
6. Establishes a 16 KiB stack and calls `kernel_main(magic, info)` using the System V x86_64 ABI.

The freestanding C entry validates the Multiboot handoff and writes diagnostics through the 16550-compatible COM1 UART at I/O port `0x3f8`. Before dereferencing boot data, it checks that the information structure and memory-map byte range lie inside the initial 1 GiB identity map. The parser then bounds every variable-sized entry against the supplied map length, decodes little-endian fields without alignment assumptions, and rejects empty regions and `base + length` overflow. Each reported region is classified as usable only when its Multiboot type is 1; all other types remain reserved. Hosted unit tests cover malformed inputs without adding a hosted dependency to the kernel.

The physical memory manager makes two passes over the validated map: it marks complete frames inside usable regions, then revokes every frame touched by a reserved or unknown region. Reserved claims therefore win regardless of entry order, while overlapping and adjacent usable entries cannot inflate accounting. Usable ranges round inward and reserved ranges round outward. All ranges are clipped below the current 1 GiB physical limit before frame conversion.

Two caller-owned bitmaps track allocatable and owned frames. The kernel instance resides in BSS, so the existing `__kernel_start`/`__kernel_end` reservation also protects allocator metadata. Allocation sets ownership and reduces free-frame accounting; freeing requires an aligned, in-range, allocatable, currently owned frame. A second free is rejected, as is freeing reserved or unknown memory. The API requires external serialization; there is no SMP or interrupt-safe locking yet.

Boot integration reserves frame zero, the complete kernel/BSS span, Multiboot information and memory-map buffers, command-line strings, module descriptors and contents, module strings, and bounded optional boot structures. ROM configuration-table and framebuffer handoffs are rejected until their related layouts are validated. A guest check derives mandatory ranges directly from linker symbols and the handoff, confirms every touched frame is unallocatable, and then performs an allocate/free/double-free self-test. A second QEMU boot with a real two-frame module applies the same checks to module descriptors, contents, and strings.

After PMM initialization, the kernel installs a 256-entry interrupt gate table, remaps the legacy PIC to vectors 32–47, and masks device IRQs other than the timer. The PIT uses divisor 11931 for a nominal 100 Hz tick. Assembly saves general registers and the CPU interrupt frame before calling the C dispatcher; exceptions report their vector, error code, and RIP before halting. The dispatcher handles end-of-interrupt and legacy spurious-IRQ cases. The boot test requires ten real timer interrupts, a successful return to kernel execution, and a cleared interrupt flag afterward.

The current interrupt path is single-processor and uses the legacy PIC rather than APIC/SMP routing. It does not save floating-point/SIMD state because the kernel is compiled without using those extensions. These limitations must be revisited before user workloads or foreign guests. The QEMU test adds an `isa-debug-exit` device at port `0xf4`; this is test instrumentation, not a Baker hardware service.

Task dispatch is cooperative and single-processor. A fixed-size table holds a small number of kernel tasks plus a record for the boot context; there is no dynamic task creation after the scheduler starts. Creating a task takes one PMM frame as its stack and writes the register image that `context_switch` will pop: six callee-saved registers followed by the address of an assembly trampoline. That trampoline passes the task record to the C entry function, and the frame top is placed so the trampoline's call reaches it with System V stack alignment. Switching saves the outgoing stack pointer and callee-saved registers, loads the incoming ones, and returns into the resumed task; nothing about the switch is preemptible, so a task keeps the processor until it yields. Interrupts remain enabled during a switch, and the interrupt entry path saves and restores every general register, so a timer interrupt landing mid-switch cannot corrupt either context.

Yielding demotes the executing task to `TASK_READY` before it is known whether a switch will happen. When no other task is ready the call returns without switching, so that demotion has to be undone: a task that is still executing must be left in `TASK_RUNNING`, or the timer stops crediting it, its recorded CPU time freezes, and a task running alone could never finish. `scheduler_initialize` refuses to reset a scheduler that is already live, because clearing the task count would strand outstanding stack frames that only `scheduler_shutdown` can free.

CPU-time accounting runs from the timer interrupt: when IRQ 0 fires and the timer is enabled, the dispatcher increments the tick counter and credits the task that is currently marked running. Ticks are not credited while the boot context is running. The counters written from that path are `volatile`, so their visibility does not depend on the absence of link-time optimization. Because accounting is driven by real interrupts rather than by a requested count, the guest test does not assume any particular split between tasks; instead each task refuses to finish until the timer has credited at least one tick to it specifically, which makes the attribution check independent of where ticks happened to fall. The recorded dispatch order is captured separately, and the test requires that the two tasks alternate and that every stack frame is returned to the PMM afterwards.

A second scheduler run isolates the solo-task case: the first task returns on its first slice, so the second begins running alone with no credited time and must then be credited before it can finish. That run fails with an explicit message if a solo task receives no timer credit, rather than hanging, and it is what pins down the `TASK_RUNNING` invariant above.

Scheduler state is reset field by field rather than by a whole-struct assignment. A freestanding build has no libc, so an aggregate assignment that the compiler lowers to a `memset` call fails to link; Clang does this where GCC inlines the stores. Keeping initialization explicit also makes clear which fields are live and forces each task record to be fully initialised when it is reused.

The linker places the kernel at physical address `0x100000`. The Multiboot header is the first loaded section so it remains within the required first 8192 file bytes. Kernel code has no hosted libc, dynamic loader, heap, user mode, virtual memory manager, or foreign-kernel runtime. Every kernel object is compiled with explicit `-march=x86-64`; relying on a distribution compiler's default ISA level can emit instructions unsupported by QEMU's `qemu64` CPU.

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

Correct physical-memory discovery, ownership tracking, interrupt handling, and accounting must precede scheduling policy. A basic deterministic scheduler and measurements must precede THE DECIDER. The owner has approved hardware virtualization for foreign-kernel isolation, but the implemented milestones do not yet include a monitor or guest execution.

## Size budget

The Baker kernel file budget is **1,048,576 bytes**, enforced by `make check`. `make report` prints text, read-only data, initialized data, BSS, total file size, and the linked resident span through BSS. Debug sections remain in the ELF for GDB and therefore count toward the file budget. Guest operating systems, firmware, device models, user-space programs, and installed files are outside this kernel-only budget.
