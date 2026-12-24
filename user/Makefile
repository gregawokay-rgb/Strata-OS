CC ?= cc
LD ?= ld

CFLAGS := -m64 -ffreestanding -fno-pie -fno-pic -fno-stack-protector -mno-red-zone -O2 -Wall -Wextra
LDFLAGS := -m elf_x86_64 -nostdlib -Ttext 0x00400000

SRCS_C := libc.c test_compat.c
OBJS   := crt0.o $(SRCS_C:.c=.o)

all: test_compat.elf

crt0.o: crt0.S
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c syscall.h
	$(CC) $(CFLAGS) -c $< -o $@

test_compat.elf: $(OBJS)
	$(LD) $(LDFLAGS) $(OBJS) -o $@

clean:
	rm -f $(OBJS) test_compat.elf

.PHONY: all clean
