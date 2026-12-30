#!/bin/sh
set -eu

kernel=${1:-build/baker-kernel.multiboot.elf}
debug_kernel=${2:-build/baker-kernel.elf}
qemu=${QEMU:-qemu-system-x86_64}
log=build/boot.log
module_log=build/boot-module.log
module_file=build/pmm-test-module.bin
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

grep -q '^pmm: reservations verified' "$log" || {
    echo 'FAIL: exact boot reservations were not verified' >&2
    exit 1
}

grep -q '^pmm: self-test passed' "$log" || {
    echo 'FAIL: PMM allocation self-test did not pass' >&2
    exit 1
}

grep -q '^timer: PIT interrupts and return verified' "$log" || {
    echo 'FAIL: PIT interrupt delivery or return was not verified' >&2
    exit 1
}

grep -q '^scheduler: self-test passed' "$log" || {
    echo 'FAIL: scheduler interleaving and tick accounting were not verified' >&2
    exit 1
}

grep -q '^scheduler: survivor self-test passed' "$log" || {
    echo 'FAIL: a task running alone was not credited any timer ticks' >&2
    exit 1
}

# A second boot verifies that actual Multiboot module memory is reserved.
dd if=/dev/zero of="$module_file" bs=4096 count=2 status=none
rm -f "$module_log"
set +e
timeout 15s "$qemu" \
    -machine pc,accel=tcg \
    -cpu qemu64 \
    -m 16M \
    -kernel "$kernel" \
    -initrd "$module_file" \
    -display none \
    -serial stdio \
    -monitor none \
    -no-reboot \
    -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    >"$module_log" 2>&1
module_status=$?
set -e
cat "$module_log"

[ "$module_status" -eq 33 ] || {
    echo "FAIL: module QEMU status $module_status; expected 33" >&2
    exit 1
}
grep -q '^pmm: reservations verified' "$module_log" || {
    echo 'FAIL: module reservations were not verified exactly' >&2
    exit 1
}
grep -q '^pmm: self-test passed' "$module_log" || {
    echo 'FAIL: PMM self-test failed with a boot module present' >&2
    exit 1
}
grep -q '^timer: PIT interrupts and return verified' "$module_log" || {
    echo 'FAIL: PIT verification failed with a boot module present' >&2
    exit 1
}
grep -q '^scheduler: self-test passed' "$module_log" || {
    echo 'FAIL: scheduler self-test failed with a boot module present' >&2
    exit 1
}
grep -q '^scheduler: survivor self-test passed' "$module_log" || {
    echo 'FAIL: survivor self-test failed with a boot module present' >&2
    exit 1
}

total=$(sed -n 's/^pmm: total=\(0x[0-9a-f]*\) free=.*/\1/p' "$log")
module_total=$(sed -n 's/^pmm: total=\(0x[0-9a-f]*\) free=.*/\1/p' "$module_log")
[ -n "$total" ] && [ -n "$module_total" ] || {
    echo 'FAIL: could not read PMM frame accounting' >&2
    exit 1
}
difference=$((total - module_total))
[ "$difference" -ge 2 ] || {
    echo "FAIL: two-frame module reduced free frames by $difference, expected at least 2" >&2
    exit 1
}

echo "PASS: kernel ($file_size bytes), PIT timer, PMM self-test, scheduler interleaving, solo-task accounting, and module reservation ($difference frames)"
