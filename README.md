# DonutOS

An operating system whose only feature is a spinning ASCII donut.
No Linux, no GRUB, no libraries: its own boot code, kernel and image builder.

[DonutOS.iso](https://github.com/prankapple/DonutOS/releases/download/DonutOS/DonutOS.iso) boots on BIOS and UEFI (64-bit x86), from CD/DVD, USB or hard disk.`

## Run it in a VM

* **VirtualBox**: New VM, type "Other", version "Other/Unknown (64-bit)", 128 MB RAM,
  no hard disk. Attach `DonutOS.iso` as the optical disc and start. EFI may be on or off.
* **VMware**: New VM, choose the ISO, guest OS "Other", start.
* **QEMU**: `qemu-system-x86_64 -cdrom DonutOS.iso -m 128`

## Run it on a real PC (from USB)

Writing the image ERASES the target drive. Check the device name carefully.

* Windows: Rufus (choose "DD image" mode if asked) or balenaEtcher.
* Linux: `sudo dd if=DonutOS.iso of=/dev/sdX bs=4M conv=fsync status=progress`
* macOS: `diskutil unmountDisk /dev/diskN`, then
  `sudo dd if=DonutOS.iso of=/dev/rdiskN bs=4m`

Then pick the USB stick in the boot menu. On UEFI machines, turn Secure Boot off
(the program is not signed). Power off with the power button.

## Install to a hard disk

The OS is a single image with nothing to configure, so installing means writing
the same image to the disk (same `dd` command, with the internal disk as target,
run from another live system). This destroys everything on that disk.

For a VM disk: `VBoxManage convertfromraw DonutOS.iso DonutOS.vdi --format VDI`,
then attach `DonutOS.vdi` as the hard disk.

## Build from source (Linux)

Needs `nasm`, `gcc` (32-bit code generation), `ld`, `clang`, `lld`, `python3`, `make`.

    make

## Layout

| File | What it does |
|---|---|
| `src/boot.asm` | BIOS boot sector and switch to 32-bit mode |
| `src/entry.asm`, `src/kernel.ld` | kernel entry and memory layout |
| `src/kernel_bios.c` | VGA text output and timer |
| `src/uefi.c`, `src/font.h` | UEFI boot, framebuffer output, glyphs |
| `src/donut.c` | the donut, in integer maths |
| `tools/mkimage.py` | builds the hybrid ISO (ISO 9660, El Torito, MBR, FAT12) |

## Limits

x86 only: no ARM machines (including Apple Silicon Macs and their native VMs).
The UEFI path needs 64-bit firmware and a graphics output of at least 640x400.
