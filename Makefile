# make                build ./minic
# make test           run all tests
# make grammar        regenerate the parsing tables (needs Python)
#
# make fuzz           run random programs for SECONDS, starting from SEED
#
# To use a sanitizer:  make test BUILD=build/ubsan BIN=build/ubsan/minic SANITIZE=undefined

CFLAGS ?= -O2 -g
BUILD  ?= build
BIN    ?= minic
SECONDS ?= 20
SEED   ?= 1

override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes
ifdef WERROR
override CFLAGS += -Werror
endif
ifdef SANITIZE
override CFLAGS += -fsanitize=$(SANITIZE) -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c))

$(BIN): $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS)

$(BUILD)/%.o: src/%.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

test: $(BIN)
	MINIC=$(abspath $(BIN)) python3 -m unittest discover -s tests

$(BUILD)/fuzz: tests/fuzz.c $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ tests/fuzz.c $(filter-out $(BUILD)/main.o,$(OBJECTS))

fuzz: $(BUILD)/fuzz
	$(BUILD)/fuzz $(SECONDS) $(SEED) samples/*.mc

# The generated files are checked in, so building does not need Python.
grammar:
	python3 tools/gentable.py grammar/minic.gr src/grammar.h src/grammar.c

clean:
	rm -rf build minic

-include $(OBJECTS:.o=.d)

.PHONY: test fuzz grammar clean
.DELETE_ON_ERROR:
