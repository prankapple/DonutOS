#!/usr/bin/env python3
"""Build donutos.iso: a hybrid image that boots from CD/DVD, USB or hard disk,
on both BIOS and UEFI firmware. Writes the FAT12 and ISO 9660 structures itself.

usage: mkimage.py bios.bin BOOTX64.EFI output.iso
"""
import struct, sys

SEC = 2048


def pad(data, size):
    return data + bytes(-len(data) % size)


def fat12(efi):
    """1.44 MB FAT12 volume containing /EFI/BOOT/BOOTX64.EFI."""
    total, spf, root_entries = 2880, 9, 224
    img = bytearray(total * 512)
    img[:62] = struct.pack("<3s8sHBHBHHBHHHIIBBBI11s8s",
        b"\xeb\x3c\x90", b"DONUTOS ", 512, 1, 1, 2, root_entries, total, 0xF0,
        spf, 18, 2, 0, 0, 0, 0, 0x29, 0xD0017055, b"DONUTOS    ", b"FAT12   ")
    img[510:512] = b"\x55\xaa"
    data_start = 1 + 2 * spf + root_entries * 32 // 512
    fat = {0: 0xFF0, 1: 0xFFF}
    next_free = 2

    def store(blob):
        nonlocal next_free
        first, n = next_free, max(1, (len(blob) + 511) // 512)
        assert data_start + first - 2 + n <= total, "EFI program too large"
        for i in range(n):
            fat[first + i] = first + i + 1 if i < n - 1 else 0xFFF
        off = (data_start + first - 2) * 512
        img[off:off + len(blob)] = blob
        next_free += n
        return first

    def entry(name, attr, cluster, size=0):
        date = ((2026 - 1980) << 9) | (1 << 5) | 1
        return struct.pack("<11sB10xHHHI", name, attr, 0, date, cluster, size)

    efi_cl, boot_cl = 2, 3            # directories take the first two clusters
    file_cl = 4
    for expected, blob in (
        (efi_cl,  entry(b".          ", 0x10, efi_cl) +
                  entry(b"..         ", 0x10, 0) +
                  entry(b"BOOT       ", 0x10, boot_cl)),
        (boot_cl, entry(b".          ", 0x10, boot_cl) +
                  entry(b"..         ", 0x10, efi_cl) +
                  entry(b"BOOTX64 EFI", 0x20, file_cl, len(efi))),
    ):
        assert store(pad(blob, 512)) == expected
    assert store(efi) == file_cl

    table = bytearray(spf * 512)
    for n, v in fat.items():
        o = n * 3 // 2
        if n & 1:
            table[o] |= (v << 4) & 0xF0
            table[o + 1] = v >> 4
        else:
            table[o] = v & 0xFF
            table[o + 1] |= v >> 8
    img[512:512 + len(table)] = table
    img[512 + len(table):512 + 2 * len(table)] = table
    root = entry(b"DONUTOS    ", 0x08, 0) + entry(b"EFI        ", 0x10, efi_cl)
    off = (1 + 2 * spf) * 512
    img[off:off + len(root)] = root
    return bytes(img)


def both16(v): return struct.pack("<H", v) + struct.pack(">H", v)
def both32(v): return struct.pack("<I", v) + struct.pack(">I", v)

STAMP = bytes([126, 1, 1, 0, 0, 0, 0])


def dirrec(name, lba, size, is_dir=False):
    length = 33 + len(name) + (1 - len(name) % 2)
    r = (bytes([length, 0]) + both32(lba) + both32(size) + STAMP +
         bytes([2 if is_dir else 0, 0, 0]) + both16(1) +
         bytes([len(name)]) + name)
    return r.ljust(length, b"\0")


def main(bios_path, efi_path, out_path):
    bios = bytearray(pad(open(bios_path, "rb").read(), SEC))
    esp = pad(fat12(open(efi_path, "rb").read()), SEC)
    bios_sectors = len(bios) // 512
    assert bios_sectors <= 0x7F, "BIOS blob too large"

    PVD, BR, TERM, LPT, MPT, ROOT, CAT, BIOS = 16, 17, 18, 19, 20, 21, 22, 23
    ESP = BIOS + len(bios) // SEC
    total = ESP + len(esp) // SEC + 150          # trailing padding for drives
    iso = bytearray(total * SEC)

    def put(lba, data):
        iso[lba * SEC:lba * SEC + len(data)] = data

    root = (dirrec(b"\0", ROOT, SEC, True) + dirrec(b"\1", ROOT, SEC, True) +
            dirrec(b"BOOT.BIN;1", BIOS, len(bios)) +
            dirrec(b"BOOT.CAT;1", CAT, SEC) +
            dirrec(b"EFIBOOT.IMG;1", ESP, len(esp)))
    put(ROOT, root)
    put(LPT, struct.pack("<BBIH2s", 1, 0, ROOT, 1, b"\0\0"))
    put(MPT, struct.pack(">BBIH2s", 1, 0, ROOT, 1, b"\0\0"))

    p = bytearray(SEC)
    p[0:7] = b"\x01CD001\x01"
    p[8:40] = b" " * 32
    p[40:72] = b"DONUTOS".ljust(32)
    p[80:88] = both32(total)
    p[120:124] = both16(1)
    p[124:128] = both16(1)
    p[128:132] = both16(SEC)
    p[132:140] = both32(10)
    p[140:144] = struct.pack("<I", LPT)
    p[148:152] = struct.pack(">I", MPT)
    p[156:190] = dirrec(b"\0", ROOT, SEC, True)
    p[190:813] = b" " * 623
    for off in (813, 830, 847, 864):
        p[off:off + 17] = b"0" * 16 + b"\0"
    p[881] = 1
    put(PVD, p)
    put(BR, b"\x00CD001\x01" + b"EL TORITO SPECIFICATION".ljust(32, b"\0") +
            bytes(32) + struct.pack("<I", CAT))
    put(TERM, b"\xffCD001\x01")

    # El Torito boot catalog: BIOS default entry + EFI section
    val = bytearray(struct.pack("<BBH24sHBB", 1, 0, 0, b"DONUTOS", 0, 0x55, 0xAA))
    val[28:30] = struct.pack("<H", -sum(struct.unpack("<16H", val)) & 0xFFFF)
    cat = bytes(val)
    cat += struct.pack("<BBHBBHI20x", 0x88, 0, 0, 0, 0, bios_sectors, BIOS)
    cat += struct.pack("<BBH28s", 0x91, 0xEF, 1, b"")
    cat += struct.pack("<BBHBBHI20x", 0x88, 0, 0, 0, 0, len(esp) // 512, ESP)
    put(CAT, cat)

    bios[10:12] = struct.pack("<H", bios_sectors)
    bios[12:16] = struct.pack("<I", BIOS * 4)
    put(BIOS, bios)                              # CD copy: need_load = 0
    put(ESP, esp)

    # MBR for USB / hard disk boot (same stage 1, plus partition table)
    mbr = bytearray(bios[:512])
    mbr[8] = 1                                   # need_load
    mbr[440:446] = struct.pack("<IH", 0xD0017055, 0)

    def part(boot, kind, lba, count):
        return struct.pack("<B3sB3sII", boot, b"\xfe\xff\xff", kind,
                           b"\xfe\xff\xff", lba, count)

    table = part(0x80, 0x17, 0, total * 4) + part(0, 0xEF, ESP * 4, len(esp) // 512)
    mbr[446:510] = table.ljust(64, b"\0")
    iso[:512] = mbr
    open(out_path, "wb").write(iso)
    print(f"{out_path}: {len(iso)} bytes")


if __name__ == "__main__":
    main(*sys.argv[1:4])
