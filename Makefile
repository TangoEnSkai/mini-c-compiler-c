# make                build ./minic
# make test           run all tests
# make grammar        regenerate the parsing tables (needs Python)
#
# make fuzz           run random programs for SECONDS, starting from SEED
#
# make coverage       run all tests, and fail if they cover less than MIN_COVERAGE percent
#                     of the lines or branches (needs clang and its LLVM tools)
#
# To use a sanitizer:  make test BUILD=build/ubsan BIN=build/ubsan/minic SANITIZE=undefined

CFLAGS ?= -O2 -g
BUILD  ?= build
BIN    ?= minic
SECONDS ?= 20
SEED   ?= 1
MIN_COVERAGE ?= 90

override CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes
ifdef WERROR
override CFLAGS += -Werror
endif
ifdef SANITIZE
override CFLAGS += -fsanitize=$(SANITIZE) -fno-sanitize-recover=all -fno-omit-frame-pointer
endif

OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(wildcard src/*.c))
FLAGS   := $(BUILD)/flags

$(BIN): $(OBJECTS) $(FLAGS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJECTS)

$(BUILD)/%.o: src/%.c Makefile $(FLAGS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

# This file changes when the compiler or its flags do, so that everything is built
# again. Otherwise, a build with SANITIZE would reuse objects without it. Old versions
# of make compare times in seconds, so the file must not be as old as the last objects.
$(FLAGS): FORCE
	@mkdir -p $(@D)
	@flags='$(CC) $(CFLAGS) $(LDFLAGS)'; \
	if [ ! -e $@ ]; then echo "$$flags" > $@; \
	elif [ "$$flags" != "$$(cat $@)" ]; then sleep 1; echo "$$flags" > $@; fi

test: $(BIN)
	MINIC=$(abspath $(BIN)) python3 -m unittest discover -s tests

$(BUILD)/fuzz: tests/fuzz.c $(OBJECTS) $(FLAGS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ tests/fuzz.c $(filter-out $(BUILD)/main.o,$(OBJECTS))

fuzz: $(BUILD)/fuzz
	$(BUILD)/fuzz $(SECONDS) $(SEED) samples/*.mc tests/seed.mc

# The tests start the compiler many times; %4m merges the counts of all runs.
COVERAGE := $(BUILD)/coverage
LLVM_COV = $(shell clang -print-prog-name=llvm-cov)
LLVM_PROFDATA = $(shell clang -print-prog-name=llvm-profdata)
coverage:
	rm -rf $(COVERAGE)
	LLVM_PROFILE_FILE='$(abspath $(COVERAGE))/%4m.profraw' $(MAKE) test CC=clang BUILD=$(COVERAGE) \
		BIN=$(COVERAGE)/minic CFLAGS='-O0 -g -fprofile-instr-generate -fcoverage-mapping'
	$(LLVM_PROFDATA) merge -o $(COVERAGE)/profile $(COVERAGE)/*.profraw
	$(LLVM_COV) report $(COVERAGE)/minic -instr-profile=$(COVERAGE)/profile
	$(LLVM_COV) export -summary-only $(COVERAGE)/minic -instr-profile=$(COVERAGE)/profile | \
		python3 tools/check_coverage.py $(MIN_COVERAGE)

# The generated files are checked in, so building does not need Python.
grammar:
	python3 tools/gentable.py grammar/minic.gr src/grammar.h src/grammar.c

clean:
	rm -rf build minic

-include $(OBJECTS:.o=.d)

.PHONY: test coverage fuzz grammar clean FORCE
.DELETE_ON_ERROR:
