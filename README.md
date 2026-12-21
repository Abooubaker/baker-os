# Baker OS

Baker OS is an experimental x86_64 operating-system and multi-kernel research project. The long-term goal is one hardware-management authority coordinating native operating-system kernels and their application environments.

The kernel is written in freestanding C11, with assembly only for processor setup and other architecture-specific operations.

## Current status

**Milestone 1a: early boot and memory discovery.** The kernel contains a Multiboot entry point, a 32-bit to 64-bit long-mode transition, initial identity-mapped page tables, a stack, and freestanding C diagnostics on COM1. It validates and prints the Multiboot physical-memory map using bounded, overflow-safe parsing. It does not yet contain a shell, memory allocator, interrupt driver, scheduler, virtual machine support, or foreign-kernel integration.

The multi-kernel objective is a research direction, not a compatibility claim. See [docs/FEASIBILITY.md](docs/FEASIBILITY.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Build and verify

Requirements:

- GCC with x86_64 support
- GNU binutils and Make
- QEMU x86 system emulation (`qemu-system-x86_64`)
- GDB for interactive debugging (optional for the automated check)

```sh
make                 # Build the ELF64 debug image and ELF32 Multiboot image
make check           # Parser unit tests, ELF/size checks, and a QEMU boot test
make analyze         # GCC static analysis with strict warnings
make report          # Section sizes, file size, and resident kernel span
make run             # Boot once in QEMU and exit through isa-debug-exit
make clean
```

Host unit tests exercise valid, extended, truncated, malformed, and overflowing Multiboot entries. QEMU uses the TCG accelerator, so hardware virtualization is not required. The guest reports success through the `isa-debug-exit` test device; the host-side script validates the serial memory-map report, success marker, and QEMU exit status.

## Source layout

- `arch/x86_64/boot.S`: Multiboot header, bootstrap, paging, and long-mode entry.
- `kernel/main.c`: freestanding C entry and minimal COM1 diagnostics.
- `kernel/multiboot.c`, `kernel/multiboot.h`: bounded Multiboot memory-map decoding.
- `linker.ld`: physical load layout and kernel boundary symbols.
- `tests/test_multiboot.c`: hosted unit tests for the freestanding parser.
- `tests/boot.sh`: build-artifact and QEMU boot verification.

## Project documents

- [Architecture](docs/ARCHITECTURE.md)
- [Feasibility and research](docs/FEASIBILITY.md)
- [Roadmap](docs/ROADMAP.md)
- [Architecture decisions](docs/DECISIONS.md)
- [Contributing](CONTRIBUTING.md)
- [Security](SECURITY.md)

Licensed under the [MIT License](LICENSE).
