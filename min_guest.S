;nasm -f bin min_guest.S -o guest.bin
;truncate -s 4096 guest.bin
;./kvm_example

BITS 64
_start:
    jmp _start  ;Run in a never ending loop
