# Roadmap

The order is evidence-driven. Later entries are research goals, not scheduled compatibility promises.

## Milestone 0 — early boot (completed)

- Freestanding C11 build with strict warnings and no hosted runtime.
- ELF64 debugging image and ELF32 Multiboot container loaded by QEMU.
- 32-bit bootstrap to x86_64 long mode with initial page tables and stack.
- COM1 diagnostics and an automated QEMU exit/marker check.
- 1 MiB file budget and section-size reporting.

## Milestone 1 — physical memory foundation (in progress)

- [x] Parse and validate the Multiboot memory map with bounded, overflow-safe code.
- [x] Print a testable inventory of usable and reserved physical regions.
- [ ] Add a small physical frame allocator with ownership tracking and host-side/unit or guest self-tests.
- [ ] Replace unrestricted early mappings deliberately; document memory protections still missing.

## Milestone 2 — processor and interrupt foundation

- Install an IDT and assembly interrupt entry/exit paths.
- Add exception diagnostics, PIC/APIC selection, and a programmable timer.
- Measure timer behavior in QEMU and verify interrupt state restoration.

## Milestone 3 — deterministic execution and accounting

- Introduce execution contexts and a basic scheduler only after memory and interrupts are correct.
- Account CPU time, affinity, memory ownership, and health state.
- Add THE DECIDER initially as a small, auditable policy over real measurements—not as an autonomous or predictive subsystem.

## Milestone 4 — Baker CLI

- Add a keyboard driver and a bounded command interface.
- Expose diagnostics, allocations, and explicit policy controls.
- Keep CLI functionality limited to implemented services.

## Foreign-kernel research gate

- Review the isolation alternatives with the owner and record the selected architecture before implementing a VM-based system.
- Prototype one specific open-source guest, documenting binary provenance, modification status, boot protocol, virtual hardware, and resource measurements.
- Evaluate virtual devices, IOMMU-backed assignment, sharing policy, suspend/resume, and failure recovery independently.
- Attempt a named Windows release only with legal installation media, a defined firmware/device profile, and version-specific tests.

## Later integration

- On-demand guest/user-space lifecycle and application launch requests.
- Native Linux and Windows update coordination with verifiable, recoverable state transitions.
- Explicit shared-memory grants and cross-environment IPC.
- Baker's graphical environment and compositor after input, display, and application integration are dependable.
