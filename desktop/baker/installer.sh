#!/bin/bash
# This header is followed by the exact tested pacman archive.
set -euo pipefail
case "${1:---plan}" in
  --plan|--cache|--install|--verify) mode=${1:---plan} ;;
  *) echo "Usage: $0 [--plan|--cache|--install|--verify]" >&2; exit 2 ;;
esac
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
pkg="$work/@PACKAGE@"
offset=$(LC_ALL=C grep -a -m1 -n '^__BAKER_PACKAGE__$' "$0" | cut -d: -f1)
tail -n "+$((offset+1))" "$0" > "$pkg"
echo "@SHA256@  $pkg" | sha256sum --check --status || { echo 'Damaged installer' >&2; exit 1; }
if [[ $mode == --verify ]]; then
  echo "Baker desktop package checksum verified."
  exit 0
fi
if [[ $(uname -m) != x86_64 ]] || ! pacman -Q omarchy >/dev/null; then
  echo 'This profile requires x86-64 Arch Linux with Omarchy installed.' >&2
  exit 1
fi
if (( EUID == 0 )); then
  echo 'Start as your desktop user. Pacman requests sudo when necessary.' >&2
  exit 1
fi
# Test compatibility with this machine's dock before touching the package database.
bsdtar -xf "$pkg" -C "$work" usr/share/baker
python "$work/usr/share/baker/apply-profile.py" --preflight
case "$mode" in
  --plan)
    pacman -Up --needed --print-format '%n %v %s' "$pkg" |
      awk '{printf "%-26s %-20s %7.2f MiB\n",$1,$2,$3/1048576; n++; total+=$3}
           END {printf "%d package(s), %.2f MiB before cache reuse (includes embedded package)\n",n,total/1048576}'
    echo "Run with --cache to prefetch, or --install to install and apply the profile."
    ;;
  --cache) sudo pacman -Uw --needed "$pkg" ;;
  --install)
    echo "Baker will replace the desktop layout, change defaults and apply its theme."
    echo "Existing affected settings will be backed up in your home directory."
    read -r -p 'Continue? [y/N] ' choice
    [[ $choice == [yY] ]] || exit 0
    sudo pacman -U --needed "$pkg"
    /usr/bin/baker-profile --apply
    ;;
esac
exit 0
__BAKER_PACKAGE__
