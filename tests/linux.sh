#!/usr/bin/env bash
set -eu
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root/bin"
"${HOSTCC:-gcc}" -std=c11 -Wall -Wextra -Werror -DBAKER_PREFIX="\"$root\"" -pthread linux/baker.c linux/robotics.c -o "$root/baker"
cd "$root"
printf '#!/bin/sh\necho "$@"\n' > bin/sudo
chmod +x bin/sudo
reject() {
    if ./baker "$@" >/dev/null 2>&1; then
        echo "Unexpected success: $*" >&2
        exit 1
    fi
}
reject bench unknown
reject windows install
reject windows start
reject setup --noconfirm
reject setup windows
[[ $(./baker setup) == "$root/bin/pacman -S --needed -- btop fd fzf ripgrep" ]]
[[ $(./baker setup --dry-run) == "$root/bin/sudo $(./baker setup)" ]]
mkdir -p os/Windows/System32/config esp/EFI/Microsoft/Boot
echo fixture >os/Windows/System32/ntoskrnl.exe
reject windows check os esp
for file in os/Windows/System32/{winload.efi,config/SYSTEM,smss.exe} esp/EFI/Microsoft/Boot/{BCD,bootmgfw.efi}; do
    echo fixture >"$file"
done
./baker windows check os esp
: >esp/EFI/Microsoft/Boot/BCD
reject windows check os esp
echo 'PASS: Baker Linux command tests'
