# Contributing

Keep changes small, measurable, and tied to a documented milestone. Do not present stubs as working features or claim hardware/kernel compatibility without a reproducible test.

## Before submitting

```sh
make clean check analyze report
```

A change must compile with strict warnings, pass the QEMU boot test, remain within the 1 MiB kernel file budget, and avoid hosted C library dependencies. Explain any exception and its consequences in the change description.

Use C11 for kernel code. Assembly is for boot transitions and processor-specific operations. Hosted applications, firmware, guest images, and build artifacts are not part of the Baker kernel size measurement.

For major architectural choices, add a record to `docs/DECISIONS.md` with context, alternatives, consequences, and evidence. Do not introduce a conventional virtual-machine architecture without explicit owner approval.

## Commit scope

Include source, tests, and directly relevant documentation. Exclude `build/`, logs, core dumps, guest disks, and downloaded toolchains. Never test against or overwrite a physical disk during early-kernel development.
