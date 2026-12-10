; make guests && ./vmm mmio_guest.bin
; Sums 1..100, writes the sum to an address with no RAM behind it, reads it back, then halts.
; Expected: KVM_EXIT_MMIO write (0x13ba), KVM_EXIT_MMIO read, then KVM_EXIT_HLT.

BITS 16                 ; the vCPU starts in real mode
ORG 0                   ; the VMM loads the image at guest physical address 0

MMIO_ADDR equ 0x2000    ; above the 4 KiB of guest RAM, so accesses exit to the VMM

_start:
    xor ax, ax          ; ax = 0 (accumulator)
    mov cx, 1           ; cx = 1 (counter)

.loop:
    add ax, cx          ; ax += cx
    inc cx              ; cx++
    cmp cx, 101         ; reached 101?
    jne .loop           ; if not, repeat

    ; after loop, ax contains 1+2+...+100 = 5050

    mov bx, MMIO_ADDR   ; load MMIO address
    mov [bx], ax        ; MMIO write of the sum (KVM_EXIT_MMIO)
    mov ax, [bx]        ; MMIO read; the VMM supplies the value (KVM_EXIT_MMIO)

    hlt                 ; exit VM cleanly (KVM_EXIT_HLT)
