# Build and test environment for hosts without Omarchy, such as CachyOS.
FROM archlinux:latest
RUN echo 'Server = https://stable-mirror.omarchy.org/$repo/os/$arch' >/etc/pacman.d/mirrorlist \
 && pacman-key --init && pacman-key --populate archlinux \
 && pacman-key --keyserver hkps://keys.openpgp.org --recv-keys 40DFB630FF42BCFFB047046CF0134EE680CAC571 \
 && pacman-key --lsign-key 40DFB630FF42BCFFB047046CF0134EE680CAC571 \
 && printf '[omarchy]\nServer = https://pkgs.omarchy.org/stable/$arch\n' >>/etc/pacman.conf \
 && pacman -Syyuu --noconfirm omarchy-keyring base-devel cmake cpio curl desktop-file-utils \
    edk2-ovmf git gnupg jq kconfig mkinitcpio nodejs npm openssh openssl python python-pillow \
    qemu-img qemu-system-x86 qemu-ui-opengl qemu-hw-display-virtio-vga-gl \
    qt6-base qt6-declarative qt6-svg socat xdg-utils
# The desktop checks read Omarchy's files. Its full desktop dependencies are not needed.
RUN pacman -Sdd --noconfirm --noscriptlet omarchy omarchy-settings
RUN useradd -m builder
USER builder
WORKDIR /src
