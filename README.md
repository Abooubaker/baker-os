<p align="center"><img src="linux/baker-os.svg" width="128" alt="Baker OS chef’s hat"></p>

# Baker OS

## Standalone installer

Build the [experimental x86-64 installer](iso/README.md) with `make iso`. It bundles the C tools and desktop for offline installation. Use `make iso-test` for the disposable QEMU installation test.

## Desktop

The [Baker OS desktop](desktop/baker/README.md) brings a keyboard-driven dock, a RAM taskbar, wallpaper-based colors and a scientific calculator to Arch Linux with Omarchy. Use **Super + Space** for the app grid and **Super + Alt + Space** for the desktop menu.

The [desktop source](desktop/) is adapted from [Omarchy](https://github.com/omacom/omarchy) at commit `3592a45` under its [original license](desktop/LICENSE). Build the desktop profile from `desktop/baker`. The separate CLI and experimental kernel below build from the repository root.

On an existing x86-64 Omarchy system, run `make desktop-installer` to build the single-file installer. Run `./build/baker-install.run --plan` to check compatibility and see missing packages without applying anything. See the [setup guide](desktop/baker/README.md) for the cache, installation and recovery steps.

## Arch Linux package

Baker 0.2 provides a C command-line tool and a system monitor launcher for x86-64 Arch Linux. The package leaves desktop settings, boot files, services and the running Linux kernel alone.

Build from the repository root as a regular user with Arch base-devel installed.

```sh
make arch-package
sudo pacman -U build/arch/baker-os-0.2.0-2-x86_64.pkg.tar.zst
baker setup --dry-run
baker setup
baker monitor
```

Setup calls pacman with `--needed` for btop, fd, fzf and ripgrep. Review the transaction before accepting. To test the CLI without installing it, run `make linux-check` and `./build/baker --help`.

### Robotics scheduling benchmark

Run `baker bench robotics` or build locally with `make linux` and run `./build/baker bench robotics`. Run from an ordinary desktop session on a development machine. The test intentionally saturates one logical CPU for about four seconds. Keep it off machines controlling live equipment.

Each phase schedules 2,000 synthetic feedback calculations at 1 ms intervals using absolute monotonic release times. The first phase runs alone. The second adds a continuous 2D rotation calculation at inherited priority. The third runs the same worker at nice +15. Both threads use the first allowed logical CPU to force contention. Affinity and priority changes end with the benchmark process.

- **Miss** counts completions more than 1 ms after scheduled release. Late cycles run immediately to catch up.
- **p99 and max** report release-to-completion time in microseconds, including wake-up delay.
- **rotations/s** measures the competing worker's throughput in batches of 1,024 rotations.

Repeat on the same host under comparable conditions. CPU sleep states and other processes can change results. Zero observed misses cannot guarantee real-time behavior. This CPU experiment does not execute ROS 2 or SOLIDWORKS, test GPU sharing or coordinate multiple kernels.

### Native Windows research

Run `baker windows check /mnt/windows /mnt/efi` with the roots of an already mounted Windows system volume and EFI system partition. Read-only mounts are sufficient. The command checks six nonempty files at standard paths (case-sensitive on some mounts). It cannot verify authenticity, registry contents, boot configuration or driver compatibility. A kernel file alone is insufficient. No Windows boot, installation, virtualization or firmware changes are performed.

Remove the CLI with `sudo pacman -R baker-os`. Separately installed tools remain installed.

## Research kernel

The original Baker OS kernel is an experimental x86_64 operating-system and multi-kernel research project. The long-term goal is one hardware-management authority coordinating native operating-system kernels and their application environments.

The kernel is written in freestanding C11, with assembly only for processor setup and other architecture-specific operations.

## Current status

**Milestone 3: execution contexts and accounting.** The kernel boots into x86_64 long mode, manages physical frames with static bitmaps, installs a 256-entry IDT, remaps the legacy PIC, and handles a nominal 100 Hz PIT timer. On top of that it runs two kernel tasks through assembly context switches, alternates between them deterministically, and credits each task with the timer ticks it actually owned. Exception diagnostics, interrupt state restoration, timer delivery, interleaving, tick accounting, and stack reclamation are all tested in QEMU. It does not yet preempt tasks, run user mode, or run foreign kernels, ordinary applications, or an interactive shell.

The multi-kernel objective is a research direction, not a compatibility claim. See [docs/FEASIBILITY.md](docs/FEASIBILITY.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Build and verify

Requirements:

- GCC with x86_64 support
- GNU binutils and Make
- QEMU x86 system emulation (`qemu-system-x86_64`)
- GDB for interactive debugging (optional for the automated check)
- Clang (optional; `make CC=clang check` is run as a second-compiler check because the two compilers lower aggregate initialization differently)

```sh
make                 # Build the ELF64 debug image and ELF32 Multiboot image
make check           # Parser/PMM tests, PIT and scheduler verification, ELF/size checks, and QEMU boots
make analyze         # GCC static analysis with strict warnings
make report          # Section sizes, file size, and resident kernel span
make run             # Boot once in QEMU and exit through isa-debug-exit
make clean
```

Run `make bench` to time ten batches of 8,192 sequential frame allocations on the host. The benchmark checks address order and excludes initialization. It measures allocator CPU time only. The kernel uses two summary levels (520 extra bytes) to find the lowest available frame in three bit scans, even when memory is nearly full.

Host unit tests exercise the real Multiboot parser and PMM with valid, overlapping, adjacent, unaligned, reserved, malformed, and exhausting inputs. QEMU uses the TCG accelerator, so hardware virtualization is not required. The guest verifies every frame touched by mandatory boot reservations, performs an allocate/free/double-free self-test, receives ten PIT interrupts and verifies their return path, then runs two tasks that must alternate with each other while the timer credits both of them, confirms a task running alone is still credited, and finally checks that every task stack was returned to the PMM. A second boot applies the same checks to an actual Multiboot module and verifies that its two frames are excluded.

## Source layout

- `arch/x86_64/boot.S`: Multiboot header, bootstrap, paging, and long-mode entry.
- `arch/x86_64/interrupts.S`, `arch/x86_64/interrupts.c`: interrupt entry/exit, IDT, PIC, PIT, and exception diagnostics.
- `arch/x86_64/context.S`: callee-saved register save/restore for task switches.
- `arch/x86_64/io.h`: architecture port-I/O primitives.
- `kernel/main.c`: freestanding boot integration and self-tests.
- `kernel/serial.c`, `kernel/serial.h`: COM1 diagnostics.
- `kernel/multiboot.c`, `kernel/multiboot.h`: bounded Multiboot memory-map decoding.
- `kernel/pmm.c`, `kernel/pmm.h`: bitmap physical-frame allocator and accounting.
- `kernel/scheduler.c`, `kernel/scheduler.h`: cooperative task dispatch and per-task tick accounting.
- `linker.ld`: physical load layout and kernel boundary symbols.
- `tests/test_multiboot.c`: hosted unit tests for the freestanding parser.
- `tests/test_pmm.c`: hosted unit tests for the real PMM implementation.
- `tests/boot.sh`: build-artifact, QEMU self-test, and module-reservation verification.

## Project documents

- [Architecture](docs/ARCHITECTURE.md)
- [Feasibility and research](docs/FEASIBILITY.md)
- [Roadmap](docs/ROADMAP.md)
- [Architecture decisions](docs/DECISIONS.md)
- [Contributing](CONTRIBUTING.md)
- [Security](SECURITY.md)

Licensed under the [MIT License](LICENSE).
