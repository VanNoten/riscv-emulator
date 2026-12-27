CC = gcc
CFLAGS = -Wall -Wextra -O2

rv32im: rv32im.c
	$(CC) $(CFLAGS) -o rv32im rv32im.c

clean:
	rm -f rv32im *.o *.bin *.elf
