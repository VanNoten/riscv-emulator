CC = gcc
CFLAGS = -Wall -Wextra -O2

rv32i: rv32i.c
	$(CC) $(CFLAGS) -o rv32i rv32i.c

clean:
	rm -f rv32i *.o *.bin *.elf
