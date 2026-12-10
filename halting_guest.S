; make guests && ./vmm halting_guest.bin
; Sums 1..100 in a loop, then halts.
; Expected: KVM_EXIT_HLT with rax = 0x13ba (5050).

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

    hlt                 ; exit VM cleanly (KVM_EXIT_HLT)
