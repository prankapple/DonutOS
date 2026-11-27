; DonutOS BIOS boot code: 16-bit real mode -> 32-bit protected mode -> kernel.
; Sector 0 (512 bytes) is stage 1, sector 1 is stage 2, the kernel follows.
;
; Two ways of getting here:
;   CD/DVD (El Torito): the BIOS loads the whole blob at 0x7C00 for us.
;   USB/hard disk:      the BIOS loads only sector 0; we read the rest.
; tools/mkimage.py patches need_load / blob_lba / blob_sectors.

        bits 16
        org  0x7C00

        jmp  short start
        nop
        times 8-($-$$) db 0
need_load:      db 0            ; offset 8:  1 in the MBR copy
        db 0
blob_sectors:   dw 0            ; offset 10: total 512-byte sectors
blob_lba:       dd 0            ; offset 12: disk LBA of the blob
        times 64-($-$$) db 0    ; keep BIOS-patched areas clear

start:
        cli
        xor  ax, ax
        mov  ds, ax
        mov  es, ax
        mov  ss, ax
        mov  sp, 0x7C00
        jmp  0:.flat            ; force CS = 0
.flat:
        sti
        cld
        cmp  byte [need_load], 0
        je   stage2

        mov  eax, [blob_lba]
        inc  eax                ; sector 0 is already loaded
        mov  [dap_lba], eax
        mov  cx, [blob_sectors]
        dec  cx
.read:
        mov  si, dap
        mov  ah, 0x42           ; extended read, drive number still in DL
        push cx
        push dx
        int  0x13
        pop  dx
        pop  cx
        jc   disk_error
        add  word [dap_seg], 0x20       ; advance 512 bytes
        inc  dword [dap_lba]
        loop .read
        jmp  stage2

disk_error:
        mov  si, msg
.print: lodsb
        test al, al
        jz   .halt
        mov  ah, 0x0E
        mov  bx, 7
        int  0x10
        jmp  .print
.halt:  hlt
        jmp  .halt

msg:    db "DonutOS: disk read error", 0

        align 4
dap:    db 16, 0
        dw 1                    ; one sector per call
        dw 0                    ; offset
dap_seg:
        dw 0x07E0               ; segment (0x07E0:0 = 0x7E00)
dap_lba:
        dq 0

        times 440-($-$$) db 0
        times 510-($-$$) db 0   ; partition table is filled in by mkimage.py
        dw 0xAA55

; ---------------------------------------------------------------- stage 2
stage2:
        mov  ax, 0x0003         ; 80x25 colour text mode, clears screen
        int  0x10
        cli
        lgdt [gdt_desc]
        mov  eax, cr0
        or   eax, 1
        mov  cr0, eax
        jmp  0x08:pm32

        align 8
gdt:    dq 0
        dq 0x00CF9A000000FFFF   ; 0x08: flat 32-bit code
        dq 0x00CF92000000FFFF   ; 0x10: flat 32-bit data
gdt_desc:
        dw $ - gdt - 1
        dd gdt

        bits 32
pm32:
        mov  ax, 0x10
        mov  ds, ax
        mov  es, ax
        mov  fs, ax
        mov  gs, ax
        mov  ss, ax
        mov  esp, 0x7C00
        mov  eax, 0x8000        ; kernel entry point
        jmp  eax

        times 1024-($-$$) db 0  ; kernel starts at 0x8000 = 0x7C00 + 1024
