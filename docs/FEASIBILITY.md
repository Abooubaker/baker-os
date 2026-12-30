# Feasibility assessment

## Conclusion

A **scoped form** of Baker's goal is technically credible: unmodified Windows NT and Linux kernels can execute on the same x86_64 machine as guests of a hardware-enforced virtual-machine monitor, while a separate Baker interface coordinates lifecycle and resource policy. Xen's documentation explicitly describes HVM guests running unmodified operating systems, including Windows, using Intel VT-x or AMD-V.

This is not evidence that arbitrary kernels can run without modification, that all applications will work, or that a unified desktop already exists. It identifies a viable integration mechanism and its costs. The owner approved conventional hardware virtualization inside Baker on 2026-12-21; that decision authorizes the architecture, not a compatibility claim. No VM or hypervisor has been implemented yet.

## Why independent ring-0 kernels are insufficient

An x86_64 kernel expects privileged control over processor state, page tables, interrupts, and devices. Two unmodified kernels cannot simultaneously own the same privilege level and physical resources on one processor. Assigning disjoint cores alone does not solve memory ownership, interrupt routing, firmware interfaces, DMA, or device conflicts.

Hardware virtualization provides distinct guest privilege contexts and second-level memory translation (for example, Intel EPT). A monitor can retain authority while guest kernels execute their native machine instructions. That supports original kernel binaries and complete guest operating systems; it is different from emulating their system-call interfaces or translating source code.

## Execution models kept distinct

| Model | What runs | Relationship to Baker's goal |
| --- | --- | --- |
| Original kernel binary in a hardware-isolated guest | Unmodified kernel plus required guest user space | Strongest match; likely necessary for Windows |
| Modified kernel binary | Kernel with paravirtualization or Baker-specific changes | Can reduce overhead but violates preservation where modification is required |
| Kernel-interface emulation | Baker or a service implements foreign kernel interfaces | Not an original kernel; enormous behavioral compatibility burden |
| Compatibility layer | A user-space ABI/API implementation such as a Win32 layer | Useful for selected applications but not equivalent to a Windows kernel |
| Complete guest OS | Kernel, drivers, libraries, services, and user space | Required for realistic Windows/Linux application support |
| Separate user-space environment | Distribution libraries and tools using another kernel | Useful for Linux application packaging; not a second Linux kernel |

An executable does not only need its kernel's system calls. SOLIDWORKS also depends on Windows loader behavior, Win32 services, registry, DirectX/WDDM graphics, installers, licensing components, and many libraries. ROS 2 depends on a Linux distribution's libraries, middleware, device access, and service configuration. Baker must eventually manage those dependencies rather than claim that launching a kernel is sufficient.

## Architecture alternatives

### Hardware virtualization (most credible for unmodified Windows)

**Advantages:** native instructions, strong CPU/memory boundaries, established Windows and Linux guest behavior, controlled virtual devices, and existing implementation evidence in production hypervisors.

**Limits:** virtual CPU scheduling is required; VM exits and device emulation add overhead; graphics acceleration is difficult; firmware, Secure Boot, TPM, licensing, and guest drivers remain real requirements. This uses conventional VMs internally even if the user sees one Baker desktop. Whether to implement a minimal monitor, reuse a justified component, or reject this route needs an ADR and prototype evidence.

### Multikernel/shared-nothing design

Barrelfish demonstrates explicit message passing and replicated/per-core OS state for multicore and heterogeneous machines. This is valuable for Baker's resource-accounting and message-oriented design. It does not by itself make unmodified Windows and Linux kernels coexist: those kernels still require compatible machine abstractions and isolation.

### Microkernel with personality servers

A microkernel can host separate system personalities, but faithful Windows and Linux personalities are substantial operating-system implementations. Calling such a layer an original kernel would be incorrect. A microkernel may still be useful for drivers and services independently of the foreign-kernel choice.

### Paravirtualization or compatibility layers

Paravirtualized guests can cooperate on memory and devices but may require kernel modifications or guest drivers. Compatibility layers can reduce startup overhead for selected applications but have incomplete behavioral coverage and do not satisfy the original-kernel requirement on their own.

## Major risks

1. **Windows fidelity and support surface.** Windows versions have specific firmware, boot, driver, security-processor, and device requirements. Hyper-V's TLFS documents a guest-visible interface, not a complete Windows compatibility guarantee. Target versions and hardware profiles must be selected and tested individually.
2. **Graphics and latency-sensitive devices.** A unified desktop with simultaneous accelerated Windows and Linux applications is substantially harder than headless guests. Virtual GPUs, mediated pass-through, SR-IOV, or multiple assigned GPUs have different hardware, driver, and isolation constraints. Universal GPU sharing is not promised.
3. **DMA isolation.** Direct assignment without a correctly configured IOMMU can let a device access memory outside its owner's allocation. Interrupt remapping and firmware-provided topology also matter.
4. **Resource rebalancing.** Changing virtual CPU counts or memory assignments can require hotplug, balloon drivers, quiescence, or workload migration. Baker cannot assume instantaneous changes or revoke memory arbitrarily.
5. **Heterogeneous CPUs.** P/E-core topology, instruction capabilities, cache behavior, and guest scheduler assumptions must be represented accurately. Safe policies need measurements on each supported processor.
6. **On-demand startup.** Avoiding idle user-space services is possible, but starting an application environment involves boot/resume time, kernel threads, timers, interrupts, drivers, and service dependencies. A suspended or idle kernel is not an unloaded kernel.
7. **Trusted computing base.** A small privileged core helps reviewability, but device models, firmware, guest tools, and management services add security-sensitive code. The 1 MiB target must not be used to conceal those components or weaken isolation.
8. **Updates and recovery.** Baker cannot replace Windows Update or Linux package managers. Coordination must call native mechanisms, handle guest snapshots and rollback separately, and verify versions rather than assume one transaction spans all systems.

## Recommended scope for the first foreign-kernel experiments

After Baker's memory, interrupt, and accounting foundations are verified, evaluate one open-source guest first in a narrowly defined hardware-isolation prototype. Define whether the binary is modified, what devices are emulated, and how resources are measured. With the isolation architecture approved, Windows should still be attempted only with a specific supported release, firmware profile, license, and test suite.

The 1 MiB budget is plausible for a deliberately small early kernel but is **not yet validated for a complete hypervisor, resource manager, hardware drivers, or device virtualization stack**. Report actual section sizes at every milestone and treat growth as an engineering trade-off rather than a reason to omit correctness checks.

## Evidence and references

- Baumann et al., [*The Multikernel: A New OS Architecture for Scalable Multicore Systems*](https://people.inf.ethz.ch/troscoe/pubs/sosp09-barrelfish.pdf): explicit inter-core communication, hardware-neutral OS structure, and replicated state.
- [Linux/x86 Boot Protocol](https://github.com/torvalds/linux/blob/master/Documentation/arch/x86/boot.rst): required boot parameter blocks, processor state, image entry points, and EFI handoff details for Linux.
- [Microsoft Hyper-V Top-Level Functional Specification](https://learn.microsoft.com/en-us/virtualization/hyper-v-on-windows/tlfs/tlfs): partitions, hypercalls, and the documented `HV#1` guest interface; it does not replace full guest testing.
- [Intel 64 and IA-32 Architectures SDM, Volume 3C](https://cdrdv2-public.intel.com/812396/326019-sdm-vol-3c.pdf): VMX operation and VMCS processor-state mechanisms.
- [Xen Project User Handbook: HVM Guests](https://handbook.xenproject.org/users/guests/hvm-guests.html): direct evidence that hardware VMs run unmodified operating systems, including Windows, on virtualized hardware.
- [GNU Multiboot Specification](https://www.gnu.org/software/grub/manual/multiboot/html_node/Specification.html): the boot protocol used only for Baker's initial development image.

These sources establish mechanisms and requirements, not Baker compatibility. Each claimed capability must have its own reproducible Baker test.
