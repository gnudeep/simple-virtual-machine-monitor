; make guests && ./vmm min_io_guest.bin
; Writes 0x56 to port 0x1234 forever.
; Expected: repeated KVM_EXIT_IO until the VMM's exit limit stops the run.

BITS 16                 ; the vCPU starts in real mode
ORG 0                   ; the VMM loads the image at guest physical address 0

_start:
    mov dx, 0x1234      ; select I/O port
    mov al, 0x56        ; value to write
    out dx, al          ; output to port (KVM_EXIT_IO)
    jmp _start          ; run in a never-ending loop
