.PHONY: all iso run clean

BUILD_DIR = build
ASMFLAGS = -f elf32
COMMON_CFLAGS = -m32 -ffreestanding -fno-stack-protector -fno-omit-frame-pointer -mno-sse -mno-sse2 -mno-mmx -mfpmath=387
CFLAGS = $(COMMON_CFLAGS) -Iinclude -c
USER_CFLAGS = $(COMMON_CFLAGS) -fno-pic -fno-pie -nostdlib
KERNEL_HEADERS = $(wildcard include/*.h include/*/*.h)
LDFLAGS = -m elf_i386 -T linker.ld
USER_COMMANDS = command help ls cd cat clear clean echo pwd ps
USER_OBJS = $(BUILD_DIR)/user.o $(USER_COMMANDS:%=$(BUILD_DIR)/cmd_%.o)

OBJS = $(BUILD_DIR)/boot.o $(BUILD_DIR)/kernel.o \
       $(BUILD_DIR)/driver.o $(BUILD_DIR)/pic.o $(BUILD_DIR)/keyboard.o $(BUILD_DIR)/tty.o \
       $(BUILD_DIR)/pmm.o $(BUILD_DIR)/vmm.o $(BUILD_DIR)/heap.o \
       $(BUILD_DIR)/vfs.o $(BUILD_DIR)/ipc.o $(BUILD_DIR)/timer.o $(BUILD_DIR)/sched.o $(BUILD_DIR)/sched_asm.o

all: iso_root/boot/kern503.bin iso_root/boot/user.bin

iso_root/boot/kern503.bin: $(OBJS)
	@mkdir -p iso_root/boot
	@ld $(LDFLAGS) $(OBJS) -o $@

$(BUILD_DIR)/user.o: user/user.c user/commands/command.h | $(BUILD_DIR)
	@gcc $(USER_CFLAGS) -Iuser -c $< -o $@

$(BUILD_DIR)/cmd_%.o: user/commands/%.c user/commands/command.h | $(BUILD_DIR)
	@gcc $(USER_CFLAGS) -c $< -o $@

iso_root/boot/user.bin: $(USER_OBJS) user/link.ld | iso_root/boot
	@ld -m elf_i386 -T user/link.ld $(USER_OBJS) -o $(BUILD_DIR)/user.elf
	@objcopy -O binary $(BUILD_DIR)/user.elf $@

iso_root/boot:
	@mkdir -p iso_root/boot

$(BUILD_DIR)/boot.o: boot.s | $(BUILD_DIR)
	@nasm $(ASMFLAGS) $< -o $@

$(BUILD_DIR)/kernel.o: kernel.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: drivers/%.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: tty/%.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: fs/%.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: ipc/%.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/sched_asm.o: sched/sched.s | $(BUILD_DIR)
	@nasm $(ASMFLAGS) $< -o $@

$(BUILD_DIR)/%.o: mm/%.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: sched/%.c $(KERNEL_HEADERS) | $(BUILD_DIR)
	@gcc $(CFLAGS) $< -o $@

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

iso: iso_root/boot/kern503.bin iso_root/boot/user.bin
	@mkdir -p iso_root/boot/grub
	@grub-mkrescue -o os.iso iso_root

run: iso
	@qemu-system-i386 -cdrom os.iso

clean:
	@rm -rf $(BUILD_DIR) os.iso iso_root/boot/kern503.bin iso_root/boot/user.bin
