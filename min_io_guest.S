;nasm -f bin min_guest.S -o guest.bin
;truncate -s 4096 guest.bin
;./kvm_example

BITS 64
_start:
    mov dx, 0x1234       ; select I/O port
    mov al, 0x56         ; value to write
    out dx, al           ; output to port (triggers KVM_EXIT_IO)
    jmp _start  ;Run in a never ending loop
