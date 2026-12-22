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

test: all
	python3 tests/test_golden.py

clean:
	rm -rf build

.PHONY: all test clean
