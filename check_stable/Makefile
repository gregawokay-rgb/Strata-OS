C_SOURCES = $(wildcard kernel/*.c)
OBJ = boot/boot.o $(C_SOURCES:.c=.o)

CFLAGS = -m32 -ffreestanding -O2 -Wall -Wextra -Iinclude
LDFLAGS = -m32 -T linker.ld -ffreestanding -nostdlib

all: strata.bin

strata.bin: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ -lgcc

%.o: %.s
	nasm -f elf32 $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f kernel/*.o boot/*.o *.bin
