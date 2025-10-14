;nasm -f bin min_guest.S -o guest.bin
;truncate -s 4096 guest.bin
;./kvm_example

BITS 64

section .text
global _start

_start:
    xor rax, rax        ; rax = 0 (accumulator)
    mov rcx, 1          ; rcx = 1 (counter)

.loop:
    add rax, rcx        ; rax += rcx
    inc rcx             ; rcx++
    cmp rcx, 101        ; reached 101?
    jne .loop           ; if not, repeat

    ; after loop, rax contains 1+2+...+100 = 5050

    mov dx, 0x1234       ; select I/O port
    mov al, 0x56         ; value to write
    out dx, al           ; output to port (triggers KVM_EXIT_IO)


    ; Optional safety padding: if execution runs beyond, cause #UD
    ud2                 ; undefined instruction

    times 64 db 0x0f, 0x0b ; more ud2 padding

section .data

