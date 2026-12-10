CC = gcc
CFLAGS = -O2 -Wall -static
NASM = nasm
GUEST_SIZE = 4096

TARGET = vmm
SRC = vmm.c
GUEST_SOURCES = guest.S halting_guest.S io_guest.S mmio_guest.S min_guest.S min_io_guest.S
GUEST_BINARIES = $(GUEST_SOURCES:.S=.bin)

# Guest to launch with `make run`, without the extension (e.g. make run GUEST=io_guest)
GUEST ?= guest

.PHONY: all monitor guests run clean

all: monitor guests

monitor: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

guests: $(GUEST_BINARIES)

%.bin: %.S
	$(NASM) -f bin $< -o $@
	truncate -s $(GUEST_SIZE) $@

run: $(TARGET) $(GUEST).bin
	./$(TARGET) $(GUEST).bin

clean:
	rm -f $(TARGET) $(GUEST_BINARIES)
