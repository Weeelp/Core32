ASMFLAGS = -f elf32
CFLAGS = -m32 -ffreestanding -c
LDFLAGS = -m elf_i386 -T linker.ld

all: kern503.bin

kern503.bin: boot.o kernel.o
	@ld $(LDFLAGS) boot.o kernel.o -o kern503.bin

boot.o: boot.s
	@nasm $(ASMFLAGS) boot.s -o boot.o

kernel.o: kernel.c
	@gcc $(CFLAGS) kernel.c -o kernel.o

run: kern503.bin
	@qemu-system-i386 -kernel kern503.bin

clean:
	@rm -f *.o kern503.bin
