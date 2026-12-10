; make guests && ./vmm io_guest.bin
; Sums 1..100, writes a byte and then the sum to I/O port 0x1234, then halts.
; Expected: two KVM_EXIT_IO (OUT 0x56, OUT 0x13ba) followed by KVM_EXIT_HLT.

BITS 16                 ; the vCPU starts in real mode
ORG 0                   ; the VMM loads the image at guest physical address 0

_start:
    xor ax, ax          ; ax = 0 (accumulator)
    mov cx, 1           ; cx = 1 (counter)

.loop:
    add ax, cx          ; ax += cx
    inc cx              ; cx++
    cmp cx, 101         ; reached 101?
    jne .loop           ; if not, repeat

    ; after loop, ax contains 1+2+...+100 = 5050

    mov bx, ax          ; keep the sum
    mov dx, 0x1234      ; select I/O port
    mov al, 0x56        ; value to write
    out dx, al          ; 1-byte output to port (KVM_EXIT_IO)

    mov ax, bx
    out dx, ax          ; 2-byte output of the sum (KVM_EXIT_IO)

    hlt                 ; exit VM cleanly (KVM_EXIT_HLT)
