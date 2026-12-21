CC = gcc
OBJCOPY = objcopy
QEMU = qemu-system-x86_64
BUILD_DIR = build
KERNEL = $(BUILD_DIR)/baker-kernel.elf
BOOT_KERNEL = $(BUILD_DIR)/baker-kernel.multiboot.elf
OBJECTS = $(BUILD_DIR)/boot.o $(BUILD_DIR)/main.o

COMMON_FLAGS = -ffreestanding -fno-stack-protector -fno-stack-check -fno-pie \
	-fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-ident \
	-mno-red-zone -mno-mmx -mno-sse -mno-sse2 -O2 -g3
WARNINGS = -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion \
	-Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wcast-align \
	-Wwrite-strings
CFLAGS = -std=c11 -m64 $(COMMON_FLAGS) $(WARNINGS)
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

$(BUILD_DIR)/main.o: kernel/main.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $@

check: $(BOOT_KERNEL)
	./tests/boot.sh $(BOOT_KERNEL) $(KERNEL)

analyze: | $(BUILD_DIR)
	$(CC) $(CFLAGS) -fanalyzer -c kernel/main.c -o $(BUILD_DIR)/main-analyzer.o
	$(CC) $(ASFLAGS) -c arch/x86_64/boot.S -o $(BUILD_DIR)/boot-analyzer.o

report: $(BOOT_KERNEL)
	size -A $(BOOT_KERNEL)
	@printf 'Total Multiboot file size: %s bytes\n' "$$(stat -c %s $(BOOT_KERNEL))"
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
