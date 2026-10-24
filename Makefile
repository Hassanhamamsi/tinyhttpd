CC      = gcc

# ── Security-oriented compiler flags ──────────────────────────────────
#
#   -Wall -Wextra -Wpedantic    → catch as many code issues as possible
#   -Wformat=2 -Wformat-overflow→ flag printf format-string bugs
#   -Wshadow                    → catch variable shadowing (a source of bugs)
#   -fstack-protector-strong    → detect stack smashing at runtime
#   -D_FORTIFY_SOURCE=2         → extra glibc runtime checks (strcpy etc.)
#   -g3                         → full debug symbols for GDB / valgrind
#
CFLAGS  = -Wall -Wextra -Wpedantic -Wshadow \
          -Wformat=2 -Wformat-overflow=2    \
          -fstack-protector-strong          \
          -D_FORTIFY_SOURCE=2               \
          -g3

# ── Linker hardening ───────────────────────────────────────────────────
#   -z relro   → make GOT read-only after startup (mitigates GOT overwrite)
#   -z now     → resolve all symbols at startup (enables full RELRO)
#
LDFLAGS = -Wl,-z,relro,-z,now

SRC_DIR = src
INC_DIR = include
OBJ_DIR = obj

SRCS    = $(wildcard $(SRC_DIR)/*.c)
OBJS    = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))
TARGET  = tinyhttpd

.PHONY: all clean tests

all: $(OBJ_DIR) $(TARGET)

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	@echo "[+] Built: $(TARGET)"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -I$(INC_DIR) -c $< -o $@

tests:
	$(CC) -Wall -g -I$(INC_DIR) \
	    $(SRC_DIR)/parser.c $(SRC_DIR)/utils.c \
	    tests/test_parser.c -o tests/run_tests
	./tests/run_tests

clean:
	rm -rf $(OBJ_DIR) $(TARGET) tests/run_tests
