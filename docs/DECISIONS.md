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

**Status:** Proposed; implementation not authorized by this record

**Context:** Unmodified Windows NT and Linux kernels cannot concurrently own the same ring-0 processor and device state. Hardware virtualization is the most credible mechanism for preserving original binaries, but it introduces conventional VM concepts internally and adds substantial device, firmware, and management work.

**Decision:** No final decision yet. Before foreign-kernel implementation, the owner must explicitly select the isolation route. The feasibility document currently favors evaluating hardware virtualization while keeping compatibility layers and multikernel ideas conceptually distinct.

**Alternatives:** Hardware-isolated complete guests; paravirtualized/modified kernels; kernel-interface personalities; application compatibility layers; rejecting concurrent original-kernel support.

**Consequences:** Milestones before the research gate implement only Baker's own kernel. No Windows, Linux, FreeBSD, or arbitrary-kernel compatibility is claimed. If hardware virtualization is selected, its VM boundaries and limitations must be documented rather than hidden by the one-desktop user experience.

**Evidence:** Xen HVM documentation demonstrates unmodified guests using VT-x/AMD-V; Microsoft TLFS and the Linux boot protocol document only parts of the required interfaces. Baker has not yet run a foreign kernel.
