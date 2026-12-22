CC     ?= cc
CFLAGS ?= -O1 -g -Wall

# These two programs read armstrong.mc from the current directory.
STAGES = build/sdt build/lr

all: $(STAGES)

build/sdt: $(wildcard SDT/*.h SDT/*.c SDT/*.tbl)
build/lr: $(wildcard LR-Parser/*.h LR-Parser/*.c LR-Parser/*.tbl)
build/sdt: SRC = SDT/main.c
build/lr: SRC = LR-Parser/main.c

$(STAGES):
	@mkdir -p build
	$(CC) -std=gnu99 $(CFLAGS) -o $@ $(SRC)

# The generated files are checked in, so building does not need Python.
grammar:
	python3 tools/gentable.py grammar/minic.gr src/grammar.h src/grammar.c

test: all
	python3 -m unittest discover -s tests

clean:
	rm -rf build

.PHONY: all grammar test clean
