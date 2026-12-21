# Security

Baker OS is experimental and is not yet suitable for production, untrusted workloads, or direct use on physical hardware. The current kernel has no isolation boundary for guest operating systems and no implemented multi-kernel security claims.

Report vulnerabilities privately through the repository's GitHub Security Advisories page rather than opening a public issue. Include the affected commit, build commands, QEMU version, reproduction steps, and impact. Do not include credentials, proprietary operating-system images, or data from other users.

Security fixes must include a regression test when the relevant behavior can be exercised in the current QEMU environment.
