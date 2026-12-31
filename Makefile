CC = gcc
HOSTCC = gcc
OBJCOPY = objcopy
QEMU = qemu-system-x86_64
BUILD_DIR = build
KERNEL = $(BUILD_DIR)/baker-kernel.elf
BOOT_KERNEL = $(BUILD_DIR)/baker-kernel.multiboot.elf
HOST_TESTS = $(BUILD_DIR)/test-multiboot $(BUILD_DIR)/test-pmm
OBJECTS = $(BUILD_DIR)/boot.o $(BUILD_DIR)/main.o $(BUILD_DIR)/multiboot.o \
	$(BUILD_DIR)/pmm.o $(BUILD_DIR)/serial.o $(BUILD_DIR)/interrupts-asm.o \
	$(BUILD_DIR)/interrupts.o $(BUILD_DIR)/context-asm.o \
	$(BUILD_DIR)/scheduler.o

COMMON_FLAGS = -march=x86-64 -ffreestanding -fno-stack-protector -fno-stack-check -fno-pie \
	-fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-ident \
	-mno-red-zone -mno-mmx -mno-sse -mno-sse2 -O2 -g3
WARNINGS = -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion \
	-Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wcast-align \
	-Wwrite-strings
CFLAGS = -std=c11 -m64 -Iarch/x86_64 -Ikernel $(COMMON_FLAGS) $(WARNINGS)
HOST_CFLAGS = -std=c11 -O2 -g -Ikernel $(WARNINGS)
ASFLAGS = -m64 $(COMMON_FLAGS)
LDFLAGS = -m64 -nostdlib -no-pie -Wl,--build-id=none \
	-Wl,-z,max-page-size=0x1000 -Wl,-T,linker.ld

.PHONY: all clean check analyze report run

all: $(BOOT_KERNEL)

$(KERNEL): $(OBJECTS) linker.ld
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(BOOT_KERNEL): $(KERNEL)
	$(OBJCOPY) -O elf32-i386 $< $@

$(BUILD_DIR)/boot.o: arch/x86_64/boot.S | $(BUILD_DIR)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/main.o: kernel/main.c kernel/multiboot.h kernel/pmm.h kernel/serial.h kernel/scheduler.h arch/x86_64/interrupts.h arch/x86_64/io.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/multiboot.o: kernel/multiboot.c kernel/multiboot.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pmm.o: kernel/pmm.c kernel/pmm.h kernel/multiboot.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/serial.o: kernel/serial.c kernel/serial.h arch/x86_64/io.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/interrupts-asm.o: arch/x86_64/interrupts.S | $(BUILD_DIR)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/interrupts.o: arch/x86_64/interrupts.c arch/x86_64/interrupts.h arch/x86_64/io.h kernel/serial.h kernel/scheduler.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/context-asm.o: arch/x86_64/context.S | $(BUILD_DIR)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/scheduler.o: kernel/scheduler.c kernel/scheduler.h kernel/pmm.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/test-multiboot: tests/test_multiboot.c kernel/multiboot.c kernel/multiboot.h | $(BUILD_DIR)
	$(HOSTCC) $(HOST_CFLAGS) tests/test_multiboot.c kernel/multiboot.c -o $@

$(BUILD_DIR)/test-pmm: tests/test_pmm.c kernel/pmm.c kernel/pmm.h kernel/multiboot.c kernel/multiboot.h | $(BUILD_DIR)
	$(HOSTCC) $(HOST_CFLAGS) tests/test_pmm.c kernel/pmm.c kernel/multiboot.c -o $@

$(BUILD_DIR):
	mkdir -p $@

check: $(BOOT_KERNEL) $(HOST_TESTS)
	./$(BUILD_DIR)/test-multiboot
	./$(BUILD_DIR)/test-pmm
	./tests/boot.sh $(BOOT_KERNEL) $(KERNEL)

analyze: | $(BUILD_DIR)
	$(CC) $(CFLAGS) -fanalyzer -c kernel/main.c -o $(BUILD_DIR)/main-analyzer.o
	$(CC) $(CFLAGS) -fanalyzer -c kernel/multiboot.c -o $(BUILD_DIR)/multiboot-analyzer.o
	$(CC) $(CFLAGS) -fanalyzer -c kernel/pmm.c -o $(BUILD_DIR)/pmm-analyzer.o
	$(CC) $(CFLAGS) -fanalyzer -c kernel/serial.c -o $(BUILD_DIR)/serial-analyzer.o
	$(CC) $(CFLAGS) -fanalyzer -c arch/x86_64/interrupts.c -o $(BUILD_DIR)/interrupts-analyzer.o
	$(CC) $(CFLAGS) -fanalyzer -c kernel/scheduler.c -o $(BUILD_DIR)/scheduler-analyzer.o
	$(CC) $(ASFLAGS) -c arch/x86_64/boot.S -o $(BUILD_DIR)/boot-analyzer.o
	$(CC) $(ASFLAGS) -c arch/x86_64/interrupts.S -o $(BUILD_DIR)/interrupts-asm-analyzer.o
	$(CC) $(ASFLAGS) -c arch/x86_64/context.S -o $(BUILD_DIR)/context-asm-analyzer.o

report: $(BOOT_KERNEL)
	size -A $(BOOT_KERNEL)
	@printf 'Total Multiboot file size: %s bytes\n' "$$(stat -c %s $(BOOT_KERNEL))"
	@$(OBJCOPY) --strip-debug $(BOOT_KERNEL) $(BUILD_DIR)/baker-kernel.stripped.elf
	@printf 'Multiboot file without debug info: %s bytes\n' "$$(stat -c %s $(BUILD_DIR)/baker-kernel.stripped.elf)"
	@printf 'ELF64 debug file size: %s bytes\n' "$$(stat -c %s $(KERNEL))"
	@start=0x$$(nm -n $(KERNEL) | awk '$$3 == "__kernel_start" { print $$1 }'); \
	end=0x$$(nm -n $(KERNEL) | awk '$$3 == "__kernel_end" { print $$1 }'); \
	printf 'Static resident span (image through BSS): %s bytes\n' "$$((end - start))"

run: $(BOOT_KERNEL)
	@set +e; $(QEMU) -machine pc,accel=tcg -cpu qemu64 -m 16M \
		-kernel $(BOOT_KERNEL) -display none -serial stdio -monitor none -no-reboot \
		-device isa-debug-exit,iobase=0xf4,iosize=0x04; status=$$?; \
	set -e; test $$status -eq 33

clean:
	rm -rf $(BUILD_DIR)

.PHONY: bench
bench: $(BUILD_DIR)/bench-pmm
	./$(BUILD_DIR)/bench-pmm

$(BUILD_DIR)/bench-pmm: tests/bench_pmm.c kernel/pmm.c kernel/pmm.h kernel/multiboot.c kernel/multiboot.h | $(BUILD_DIR)
	$(HOSTCC) $(HOST_CFLAGS) tests/bench_pmm.c kernel/pmm.c kernel/multiboot.c -o $@

.PHONY: linux linux-check arch-package
linux: $(BUILD_DIR)/baker

$(BUILD_DIR)/baker: linux/baker.c linux/robotics.c linux/robotics.h | $(BUILD_DIR)
	$(HOSTCC) $(HOST_CFLAGS) -pthread linux/baker.c linux/robotics.c -o $@

linux-check: linux
	HOSTCC="$(HOSTCC)" bash tests/linux.sh

arch-package: linux-check
	mkdir -p $(BUILD_DIR)/arch
	cp linux/PKGBUILD linux/robotics.c linux/robotics.h linux/baker.c linux/baker-monitor.desktop linux/baker-os.svg LICENSE $(BUILD_DIR)/arch/
	cd $(BUILD_DIR)/arch && makepkg --nodeps --force --clean

.PHONY: desktop-installer
desktop-installer:
	./desktop/baker/build-installer

.PHONY: iso
iso: desktop-installer arch-package
	python iso/test-phases.py
	./iso/build

.PHONY: iso-test
iso-test:
	./iso/test-install
