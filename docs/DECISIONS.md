# Architecture decisions

## ADR-0001: Use freestanding C11 for the kernel

**Status:** Accepted (2026-12-21)

**Context:** The project initially considered Rust, then the owner explicitly established C as the primary kernel language, with assembly for boot and processor-specific operations. Predictable output, small binaries, C interoperability, and a minimal toolchain are priorities.

**Decision:** Use freestanding C11 and strict compiler warnings. Use x86_64 assembly only where C cannot express the required processor transition or instruction sequence. Introduce Rust only for a separately justified component.

**Alternatives:** Rust `no_std`; a mixed Rust/C bootstrap from the start; C++.

**Consequences:** The initial build needs no Rust toolchain. Memory safety depends on bounded interfaces, review, static analysis, and tests. Existing Linux and Windows code is not translated or modified as an integration requirement.

**Evidence:** The build uses `-ffreestanding`, `-nostdlib`, strict warnings, and `-fanalyzer`; the boot check rejects unresolved symbols and dynamic dependencies.

## ADR-0002: Use Multiboot v1 and QEMU's direct ELF loader for milestone 0

**Status:** Accepted (2026-12-21)

**Context:** The first milestone must demonstrate a real boot without spending its scope on a custom bootloader or generating a GRUB ISO. QEMU can load a Multiboot ELF kernel directly. The kernel's final target is x86_64, although Multiboot enters in 32-bit protected mode.

**Decision:** Keep a 12-byte Multiboot v1 header, link an ELF64 image for GDB, and use `objcopy -O elf32-i386` to produce the ELF32 Multiboot container required by QEMU. The conversion preserves the low physical addresses and loaded bytes. Use assembly to enter long mode and invoke QEMU with `-kernel`. Link at 1 MiB and preserve debug symbols within the 1 MiB file budget.

**Alternatives:** A custom BIOS boot sector; a GRUB-generated ISO; Multiboot2; a UEFI application.

**Consequences:** Development needs QEMU but not GRUB or ISO tools. The bootstrap must perform the 32-to-64-bit transition. This is a QEMU development path, not evidence of booting on physical machines; a future UEFI/physical-boot decision remains necessary.

**Evidence:** `tests/boot.sh` checks ELF class, dependencies, file size, COM1 output, and the guest-controlled QEMU exit status. The Multiboot header layout follows the GNU specification.

## ADR-0003: Foreign-kernel isolation architecture

**Status:** Accepted (2026-12-21)

**Context:** Unmodified Windows NT and Linux kernels cannot concurrently own the same ring-0 processor and device state. Hardware virtualization is the most credible mechanism for preserving original binaries, but it introduces conventional VM concepts internally and adds substantial device, firmware, and management work. The project owner explicitly approved this route on 2026-12-21.

**Decision:** Use conventional hardware-enforced virtual machines internally for original-kernel execution. Baker remains the hardware-resource authority and presents one launcher, desktop, and CLI; the internal VM boundaries must remain explicit rather than being hidden by the unified experience.

**Alternatives:** Paravirtualized/modified kernels; kernel-interface personalities; application compatibility layers; rejecting concurrent original-kernel support. These may be useful in limited cases but are not equivalent to running original kernels.

**Consequences:** Baker will need VT-x/AMD-V, second-level address translation, interrupt and device virtualization, and explicit CPU/memory/device policy. IOMMU-backed assignment and mediated sharing require separate validation. No arbitrary-kernel, application, GPU, or Windows compatibility is promised. Implementing a monitor remains a later milestone after Baker’s own memory, interrupt, and scheduling foundations.

**Evidence:** Xen HVM documentation demonstrates unmodified guests using VT-x/AMD-V; Microsoft TLFS and the Linux boot protocol document parts of the required interfaces. Owner approval authorizes the architecture, not a compatibility claim. Baker has not yet run a foreign kernel.
