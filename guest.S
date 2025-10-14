BITS 64

section .text
global _start

_start:
    ; safely increment a counter (RIP-relative)
    mov rax, [rel counter]
    inc rax
    mov [rel counter], rax

    ; halt execution cleanly
    hlt

    ; just in case: trigger #UD if RIP goes past `hlt`
    ud2                 ; undefined instruction causes KVM_EXIT_EXCEPTION

    ; pad with more ud2 to trap execution into unmapped area
    times 32 db 0x0f, 0x0b

section .data
counter:
    dq 0

