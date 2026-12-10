; make guests && ./vmm min_guest.bin
; Spins forever without exiting to the VMM; stop it with Ctrl-C.

BITS 16                 ; the vCPU starts in real mode
ORG 0                   ; the VMM loads the image at guest physical address 0

_start:
    jmp _start          ; run in a never-ending loop
