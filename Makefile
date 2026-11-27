CC32    = gcc
CC64    = clang
LD      = ld
B       = build

CFLAGS32 = -m32 -march=i386 -Os -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fcf-protection=none -fno-asynchronous-unwind-tables \
           -mgeneral-regs-only -fno-tree-loop-distribute-patterns -Isrc -I$(B)
CFLAGS64 = --target=x86_64-unknown-windows -O2 -Wall -Wextra -ffreestanding \
           -fno-stack-protector -mno-red-zone -mgeneral-regs-only -Isrc -I$(B)

all: donutos.iso

$(B):
	mkdir -p $(B)

$(B)/sintab.h: tools/mksintab.py | $(B)
	python3 $< $@

$(B)/boot.bin: src/boot.asm | $(B)
	nasm -f bin $< -o $@

$(B)/entry.o: src/entry.asm | $(B)
	nasm -f elf32 $< -o $@

$(B)/kernel_bios.o: src/kernel_bios.c src/donut.h | $(B)
	$(CC32) $(CFLAGS32) -c $< -o $@

$(B)/donut32.o: src/donut.c src/donut.h $(B)/sintab.h
	$(CC32) $(CFLAGS32) -c $< -o $@

$(B)/kernel.bin: $(B)/entry.o $(B)/kernel_bios.o $(B)/donut32.o src/kernel.ld
	$(LD) -m elf_i386 -T src/kernel.ld --oformat binary -o $@ $(B)/entry.o $(B)/kernel_bios.o $(B)/donut32.o

$(B)/bios.bin: $(B)/boot.bin $(B)/kernel.bin
	cat $^ > $@

$(B)/BOOTX64.EFI: src/uefi.c src/donut.c src/donut.h src/font.h $(B)/sintab.h
	$(CC64) $(CFLAGS64) -nostdlib -fuse-ld=lld -Wl,-entry:efi_main \
	    -Wl,-subsystem:efi_application -o $@ src/uefi.c src/donut.c

donutos.iso: $(B)/bios.bin $(B)/BOOTX64.EFI tools/mkimage.py
	python3 tools/mkimage.py $(B)/bios.bin $(B)/BOOTX64.EFI $@

run: donutos.iso
	qemu-system-x86_64 -cdrom donutos.iso -m 128

clean:
	rm -rf $(B) donutos.iso

.PHONY: all run clean
