CC = gcc
CFLAGS = -O2 -Wall -static
NASM = nasm
GUEST_SIZE = 4096

TARGET = vmm
SRC = vmm.c
GUEST_SOURCES = guest.S halting_guest.S io_guest.S mmio_guest.S min_guest.S min_io_guest.S
GUEST_BINARIES = $(GUEST_SOURCES:.S=.bin)

.PHONY: all monitor guests clean

all: monitor guests

monitor: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

guests: $(GUEST_BINARIES)

%.bin: %.S
	$(NASM) -f bin $< -o $@
	truncate -s $(GUEST_SIZE) $@

clean:
	rm -f $(TARGET) $(GUEST_BINARIES)
