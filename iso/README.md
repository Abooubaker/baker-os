# Baker OS installation media

Build as a regular user on x86-64 Omarchy with the desktop build dependencies,
base-devel, mkinitcpio, cpio, curl, GnuPG and the Omarchy keyring. Allow about
25 GiB for a clean build and another 15 GiB for a disposable install test.

```sh
make iso
(cd build && sha256sum -c baker-os-x86_64.iso.sha256)
make iso-test
```

On CachyOS or another host without Omarchy, build and test in Docker instead:

```sh
docker build -t baker-build - < iso/Dockerfile
docker run --rm --device /dev/kvm --group-add "$(stat -c %g /dev/kvm)" \
  -v "$PWD":/src baker-build sh -c 'make iso && make iso-test'
```

The container user has UID 1000 and needs write access to the checkout.
`make clean` also deletes the cached base image and the finished ISO.

The build downloads the [Omarchy 4.6.3 image](https://iso.omarchy.org/omarchy-4.6.3-x86.iso)
and checks its pinned SHA-256 and signing fingerprint. The locks record package
URLs and SHA-256 values from the stable pacman databases. Keep the base and
locks together when updating. The build caches downloads in
`build/iso-cache`. A missing upstream package stops the build.

The result is a derivative ISO with the original boot menus and live environment.
Use the normal installation flow and create the owner during installation.
The Try session previews upstream Omarchy. Deferred account creation is unsupported.
**Full-disk installation erases the selected disk.** Back up data first.
Never put the test layout or an unattended CIDATA drive alongside a real install.

Both initramfs images load an overlay that adds two installer phases. The first
verifies the offline packages before target preparation. The second installs the
Baker C tools, desktop, calculator and dependencies in a single pacman transaction,
then runs the desktop setup as the owner before boot validation and the factory
snapshot. The existing root filesystem and its integrity checks stay intact.
The profile hides selected inherited launchers. It leaves upstream packages in
the root image. The generated ISO has its own checksum and is unsigned.

The test requires KVM, QEMU for x86, edk2-ovmf, jq, socat, OpenSSL and OpenSSH.
It creates a temporary 40 GiB sparse disk, private UEFI variables, a random
passphrase and an SSH key. QEMU restricts guest networking and forwards a
loopback port for the installed-system checks. The test deletes the disposable
disk and credentials on exit. Logs remain under `build/vm.*`.
