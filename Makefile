CC ?= cc
CFLAGS ?= -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -O2
TARGET = phoenixshell

all: $(TARGET)

$(TARGET): src/phoenixshell.c
	$(CC) $(CFLAGS) -o $@ $<

test: $(TARGET)
	python3 tests/smoke.py

clean:
	rm -f $(TARGET) *.o

.PHONY: all test clean
