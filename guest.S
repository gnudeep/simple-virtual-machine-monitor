; make guests && ./vmm guest.bin
; Increments a counter stored after the code, then halts.
; Expected: KVM_EXIT_HLT with rax = 1 (the counter's new value).

BITS 16                 ; the vCPU starts in real mode
ORG 0                   ; the VMM loads the image at guest physical address 0

_start:
    mov ax, [counter]   ; load counter (DS base is 0, so this is its physical address)
    inc ax
    mov [counter], ax   ; store it back

    hlt                 ; halt execution cleanly (KVM_EXIT_HLT)
    jmp _start          ; never reached: the VMM stops at the first HLT

counter:
    dw 0
