; First code of the 32-bit kernel: zero .bss, call kmain.
        bits 32
        section .text.entry
        global _start
        extern kmain, __bss_start, __bss_end
_start:
        cld
        mov  edi, __bss_start
        mov  ecx, __bss_end
        sub  ecx, edi
        xor  eax, eax
        rep  stosb
        call kmain
.halt:  hlt
        jmp  .halt
