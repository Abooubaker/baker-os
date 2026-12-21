#!/bin/sh
set -eu

kernel=${1:-build/baker-kernel.multiboot.elf}
debug_kernel=${2:-build/baker-kernel.elf}
qemu=${QEMU:-qemu-system-x86_64}
log=build/boot.log
budget=1048576

[ -f "$kernel" ] || {
    echo "FAIL: missing kernel: $kernel" >&2
    exit 1
}
[ -f "$debug_kernel" ] || {
    echo "FAIL: missing ELF64 image: $debug_kernel" >&2
    exit 1
}

file_size=$(stat -c %s "$kernel")
debug_file_size=$(stat -c %s "$debug_kernel")
[ "$file_size" -le "$budget" ] || {
    echo "FAIL: Multiboot kernel is $file_size bytes; budget is $budget" >&2
    exit 1
}
[ "$debug_file_size" -le "$budget" ] || {
    echo "FAIL: ELF64 image is $debug_file_size bytes; budget is $budget" >&2
    exit 1
}

readelf -h "$kernel" | grep -q 'Class:.*ELF32' || {
    echo 'FAIL: Multiboot container is not ELF32' >&2
    exit 1
}
readelf -h "$debug_kernel" | grep -q 'Class:.*ELF64' || {
    echo 'FAIL: debugging image is not ELF64' >&2
    exit 1
}

if readelf -Ws "$kernel" | awk '$7 == "UND" && $8 != "" { print; missing = 1 } END { exit missing ? 0 : 1 }'; then
    echo 'FAIL: unresolved symbols in freestanding kernel' >&2
    exit 1
fi

if readelf -d "$kernel" 2>&1 | grep -q '(NEEDED)'; then
    echo 'FAIL: kernel has a hosted runtime dependency' >&2
    exit 1
fi

rm -f "$log"
set +e
timeout 15s "$qemu" \
    -machine pc,accel=tcg \
    -cpu qemu64 \
    -m 16M \
    -kernel "$kernel" \
    -display none \
    -serial stdio \
    -monitor none \
    -no-reboot \
    -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    >"$log" 2>&1
status=$?
set -e
cat "$log"

[ "$status" -eq 33 ] || {
    echo "FAIL: QEMU status $status; expected 33 from the guest success code" >&2
    exit 1
}

grep -q '^BAKER_BOOT_OK' "$log" || {
    echo 'FAIL: success marker missing from COM1 output' >&2
    exit 1
}

grep -q '^mode: x86_64 long mode' "$log" || {
    echo 'FAIL: long-mode confirmation missing from COM1 output' >&2
    exit 1
}

grep -q '^memory map: valid' "$log" || {
    echo 'FAIL: validated Multiboot memory map missing from COM1 output' >&2
    exit 1
}

grep -q ' usable' "$log" || {
    echo 'FAIL: memory map contains no reported usable region' >&2
    exit 1
}

echo "PASS: Multiboot kernel ($file_size bytes) reached C and validated its memory map"
