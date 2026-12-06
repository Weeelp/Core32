.PHONY: all iso run clean

BUILD_DIR = build
ASMFLAGS = -f elf32
CFLAGS = -m32 -ffreestanding -fno-stack-protector -mno-sse -mno-sse2 -mno-mmx -mfpmath=387 -Iinclude -c
LDFLAGS = -m elf_i386 -T linker.ld

OBJS = $(BUILD_DIR)/boot.o $(BUILD_DIR)/kernel.o \
       $(BUILD_DIR)/pic.o $(BUILD_DIR)/keyboard.o $(BUILD_DIR)/tty.o \
       $(BUILD_DIR)/pmm.o $(BUILD_DIR)/vmm.o $(BUILD_DIR)/heap.o

all: iso_root/boot/kern503.bin

iso_root/boot/kern503.bin: $(OBJS)
	@mkdir -p iso_root/boot
	@ld $(LDFLAGS) $(OBJS) -o $@

$(BUILD_DIR)/boot.o: boot.s | $(BUILD_DIR)
	@nasm $(ASMFLAGS) $< -o $@

$(BUILD_DIR)/kernel.o: kernel.c | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: drivers/%.c | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: tty/%.c | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: mm/%.c | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

iso: iso_root/boot/kern503.bin
	@mkdir -p iso_root/boot/grub
	@grub-mkrescue -o os.iso iso_root

run: iso
	@qemu-system-i386 -cdrom os.iso

clean:
	@rm -rf $(BUILD_DIR) os.iso iso_root/boot/kern503.bin
