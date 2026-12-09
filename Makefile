CC      ?= gcc
STD      = -std=gnu11
WARN     = -Wall -Wextra -Wpedantic -Wshadow -Wformat=2 -Wconversion -Wstrict-prototypes

# make SAN=1  ->  AddressSanitizer + UBSan build (use it while debugging!)
ifeq ($(SAN),1)
  OPT     = -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
  HARDEN  = -fstack-protector-strong -fPIE
  SANLD   = -fsanitize=address,undefined
  BUILD   = build-san
else
  OPT     = -O2 -g -D_FORTIFY_SOURCE=2
  HARDEN  = -fstack-protector-strong -fPIE
  SANLD   =
  BUILD   = build
endif

CFLAGS  += $(STD) $(WARN) $(OPT) $(HARDEN) -Iinclude
LDFLAGS += $(SANLD) -pie -Wl,-z,relro,-z,now,-z,noexecstack

SRCS     = $(wildcard src/*.c)
LIB_SRCS = $(filter-out src/main.c,$(SRCS))
OBJS     = $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))
LIB_OBJS = $(patsubst src/%.c,$(BUILD)/%.o,$(LIB_SRCS))
TARGET   = $(BUILD)/tinyhttpd

.PHONY: all test attack clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/%.o: src/%.c $(wildcard include/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_%: tests/test_%.c $(LIB_OBJS)
	$(CC) $(CFLAGS) $< $(LIB_OBJS) $(LDFLAGS) -o $@

test: $(BUILD)/test_utils $(BUILD)/test_parser
	./$(BUILD)/test_utils
	./$(BUILD)/test_parser

attack: $(TARGET)
	python3 tests/attack_tests.py $(TARGET)

clean:
	rm -rf build build-san
