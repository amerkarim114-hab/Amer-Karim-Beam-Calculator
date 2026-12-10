# Amer Karim Beam Calculator
CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -Isrc
LDLIBS  += -lm

BIN     := build/beam
TESTBIN := build/test_beam
OBJ     := build/beam.o

.PHONY: all test clean

all: $(BIN)

build:
	mkdir -p build

$(OBJ): src/beam.c src/beam.h | build
	$(CC) $(CFLAGS) $(CPPFLAGS) -c src/beam.c -o $@

$(BIN): src/main.c $(OBJ) | build
	$(CC) $(CFLAGS) $(CPPFLAGS) src/main.c $(OBJ) -o $@ $(LDLIBS)

$(TESTBIN): tests/test_beam.c $(OBJ) | build
	$(CC) $(CFLAGS) $(CPPFLAGS) tests/test_beam.c $(OBJ) -o $@ $(LDLIBS)

test: $(TESTBIN)
	./$(TESTBIN)

clean:
	rm -rf build
