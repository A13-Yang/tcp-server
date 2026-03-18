################################################################################
# Makefile for TCP Server Project (Phase 4 - Restructured)
################################################################################

# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -I./include
LDFLAGS = -L./lib -Wl,-rpath,./lib

# Debug control (compile-time)
DEBUG ?= 0
ifeq ($(DEBUG), 1)
    CFLAGS += -DENABLE_DEBUG -g -O0
else
    CFLAGS += -O2
endif

# Directories
SRC_COMMON = src/common
SRC_SERVER = src/server
SRC_CLIENT = src/client
INC_DIR = include
LIB_DIR = lib
BIN_DIR = bin
OBJ_DIR = build

# Create directories
$(shell mkdir -p $(OBJ_DIR) $(LIB_DIR) $(BIN_DIR))

# Output files
SERVER_BIN = $(BIN_DIR)/server
CLIENT_BIN = $(BIN_DIR)/client
UTILS_LIB = $(LIB_DIR)/libutils.so

# Source files
COMMON_SRCS = $(wildcard $(SRC_COMMON)/*.c)
SERVER_SRCS = $(wildcard $(SRC_SERVER)/*.c)
CLIENT_SRCS = $(wildcard $(SRC_CLIENT)/*.c)

# Object files
COMMON_OBJS = $(patsubst $(SRC_COMMON)/%.c, $(OBJ_DIR)/common_%.o, $(COMMON_SRCS))
SERVER_OBJS = $(patsubst $(SRC_SERVER)/%.c, $(OBJ_DIR)/server_%.o, $(SERVER_SRCS))
CLIENT_OBJS = $(patsubst $(SRC_CLIENT)/%.c, $(OBJ_DIR)/client_%.o, $(CLIENT_SRCS))

# Phony targets
.PHONY: all clean test help structure

################################################################################
# Main targets
################################################################################

all: $(UTILS_LIB) $(SERVER_BIN) $(CLIENT_BIN)
	@echo ""
	@echo "=========================================="
	@echo "✓ Build complete!"
	@echo "=========================================="
	@echo "Executables:"
	@echo "  Server: $(SERVER_BIN)"
	@echo "  Client: $(CLIENT_BIN)"
	@echo "Shared library:"
	@echo "  Utils:  $(UTILS_LIB)"
	@echo ""
	@echo "Run server: $(SERVER_BIN) -l 1"
	@echo "Run client: $(CLIENT_BIN) -l 1 localhost 8888"
	@echo "=========================================="

################################################################################
# Shared library (libutils.so)
################################################################################

$(UTILS_LIB): $(COMMON_OBJS)
	@echo "[LINK] Creating shared library: $@"
	$(CC) -shared -o $@ $^
	@echo "✓ Shared library created: $@"

# Compile common objects with -fPIC
$(OBJ_DIR)/common_%.o: $(SRC_COMMON)/%.c
	@echo "[CC] $< -> $@"
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

################################################################################
# Server executable
################################################################################

$(SERVER_BIN): $(SERVER_OBJS) $(UTILS_LIB)
	@echo "[LINK] Creating server: $@"
	$(CC) $(CFLAGS) -o $@ $(SERVER_OBJS) $(LDFLAGS) -lutils
	@echo "✓ Server built: $@"

$(OBJ_DIR)/server_%.o: $(SRC_SERVER)/%.c
	@echo "[CC] $< -> $@"
	$(CC) $(CFLAGS) -c $< -o $@

################################################################################
# Client executable
################################################################################

$(CLIENT_BIN): $(CLIENT_OBJS) $(UTILS_LIB)
	@echo "[LINK] Creating client: $@"
	$(CC) $(CFLAGS) -o $@ $(CLIENT_OBJS) $(LDFLAGS) -lutils
	@echo "✓ Client built: $@"

$(OBJ_DIR)/client_%.o: $(SRC_CLIENT)/%.c
	@echo "[CC] $< -> $@"
	$(CC) $(CFLAGS) -c $< -o $@

################################################################################
# Clean
################################################################################

clean:
	@echo "Cleaning build artifacts..."
	rm -rf $(OBJ_DIR) $(LIB_DIR) $(BIN_DIR)
	rm -f *.o *.so server client
	rm -rf tests/test_logs_* 
	@echo "✓ Clean complete"

################################################################################
# Test targets
################################################################################

test: all
	@echo ""
	@echo "=========================================="
	@echo "Running Phase 4 Tests"
	@echo "=========================================="
	@cd tests && bash test_phase4.sh

test-complete: all
	@echo ""
	@echo "=========================================="
	@echo "Running Complete Requirements Tests"
	@echo "=========================================="
	@cd tests && bash test_phase5.sh

################################################################################
# Debug builds
################################################################################

debug:
	@echo "Building with DEBUG=1..."
	@$(MAKE) DEBUG=1 all

release:
	@echo "Building with DEBUG=0 (optimized)..."
	@$(MAKE) DEBUG=0 all

################################################################################
# Utility targets
################################################################################

structure:
	@echo "Project Structure:"
	@echo "=================="
	@tree -L 3 -I 'build|*.o|*.so' || ls -R

check:
	@echo "Checking build artifacts..."
	@echo ""
	@echo "Shared library:"
	@ls -lh $(UTILS_LIB) 2>/dev/null || echo "  ✗ libutils.so not found"
	@echo ""
	@echo "Executables:"
	@ls -lh $(SERVER_BIN) 2>/dev/null || echo "  ✗ server not found"
	@ls -lh $(CLIENT_BIN) 2>/dev/null || echo "  ✗ client not found"
	@echo ""
	@echo "Library dependencies:"
	@echo "Server:"
	@ldd $(SERVER_BIN) 2>/dev/null | grep libutils || echo "  ✗ Not linked to libutils.so"
	@echo "Client:"
	@ldd $(CLIENT_BIN) 2>/dev/null | grep libutils || echo "  ✗ Not linked to libutils.so"

symbols:
	@echo "Checking symbols in shared library..."
	@nm -D $(UTILS_LIB) | grep " T " | head -20

help:
	@echo "TCP Server Project - Makefile Help"
	@echo "==================================="
	@echo ""
	@echo "Targets:"
	@echo "  all           - Build everything (default)"
	@echo "  clean         - Remove all build artifacts"
	@echo "  test          - Run Phase 4 tests"
	@echo "  test-complete - Run complete requirements tests"
	@echo "  debug         - Build with debug symbols"
	@echo "  release       - Build optimized release"
	@echo "  check         - Check build artifacts and dependencies"
	@echo "  symbols       - Show exported symbols in libutils.so"
	@echo "  structure     - Show project structure"
	@echo "  help          - Show this help"
	@echo ""
	@echo "Variables:"
	@echo "  DEBUG=1       - Enable debug build (default: 0)"
	@echo ""
	@echo "Examples:"
	@echo "  make clean && make          # Clean build"
	@echo "  make DEBUG=1                # Debug build"
	@echo "  make test                   # Run tests"
	@echo "  make check                  # Check libraries"

################################################################################
# Dependencies (auto-generated)
################################################################################

-include $(COMMON_OBJS:.o=.d)
-include $(SERVER_OBJS:.o=.d)
-include $(CLIENT_OBJS:.o=.d)