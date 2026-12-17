CFLAGS = -m32 -march=i686 -ffreestanding -fno-pie -fno-stack-protector -nostdlib -O1 -Wall

all: os.img

boot.bin: boot.asm
	nasm -f bin boot.asm -o boot.bin

entry.o: entry.asm
	nasm -f elf32 entry.asm -o entry.o

kernel.o: kernel.c
	gcc $(CFLAGS) -c kernel.c -o kernel.o

kernel.bin: entry.o kernel.o linker.ld
	ld -m elf_i386 -T linker.ld --oformat binary entry.o kernel.o -o kernel.bin
	@test $$(stat -c %s kernel.bin) -le 16384 || (echo "kernel bigger than 16 KB!"; exit 1)

os.img: boot.bin kernel.bin
	cat boot.bin kernel.bin > os.img
	truncate -s 1M os.img

run: os.img
	qemu-system-i386 -drive format=raw,file=os.img

clean:
	rm -f *.bin *.o os.img
