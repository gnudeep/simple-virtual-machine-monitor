CC = gcc
CFLAGS = -O2 -Wall -static
TARGET = kvm_example
SRC = kvm_example.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

clean:
	rm -f $(TARGET)

