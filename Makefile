# MT6835 Magnetic Encoder Driver - Makefile
#
# This Makefile builds a static library for the MT6835 driver
# For platform-specific builds, see the examples directory

# Compiler and flags
CC := gcc
AR := ar
CFLAGS := -Wall -Wextra -O2 -std=c99 -pedantic
INCLUDES := -Iinclude

# Directories
SRC_DIR := src
INC_DIR := include
BUILD_DIR := build
LIB_DIR := lib

# Target library
TARGET_LIB := $(LIB_DIR)/libmt6835.a

# Source files
SOURCES := $(wildcard $(SRC_DIR)/*.c)
OBJECTS := $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
DEPENDS := $(OBJECTS:.o=.d)

# Default target
.PHONY: all
all: $(TARGET_LIB)

# Create directories
$(BUILD_DIR) $(LIB_DIR):
	@mkdir -p $@

# Build static library
$(TARGET_LIB): $(OBJECTS) | $(LIB_DIR)
	@echo "Creating static library: $@"
	$(AR) rcs $@ $^
	@echo "Library created successfully!"

# Compile source files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@echo "Compiling: $<"
	$(CC) $(CFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

# Include dependencies
-include $(DEPENDS)

# Clean build artifacts
.PHONY: clean
clean:
	@echo "Cleaning build artifacts..."
	rm -rf $(BUILD_DIR) $(LIB_DIR)
	@echo "Clean complete!"

# Install header and library (optional)
PREFIX ?= /usr/local
INSTALL_INC_DIR := $(PREFIX)/include
INSTALL_LIB_DIR := $(PREFIX)/lib

.PHONY: install
install: $(TARGET_LIB)
	@echo "Installing MT6835 library..."
	install -d $(INSTALL_INC_DIR)
	install -d $(INSTALL_LIB_DIR)
	install -m 644 $(INC_DIR)/mt6835.h $(INSTALL_INC_DIR)/
	install -m 644 $(TARGET_LIB) $(INSTALL_LIB_DIR)/
	@echo "Installation complete!"

.PHONY: uninstall
uninstall:
	@echo "Uninstalling MT6835 library..."
	rm -f $(INSTALL_INC_DIR)/mt6835.h
	rm -f $(INSTALL_LIB_DIR)/libmt6835.a
	@echo "Uninstall complete!"

# Print build information
.PHONY: info
info:
	@echo "MT6835 Driver Build Information"
	@echo "================================"
	@echo "Compiler: $(CC)"
	@echo "Flags: $(CFLAGS)"
	@echo "Includes: $(INCLUDES)"
	@echo "Sources: $(SOURCES)"
	@echo "Objects: $(OBJECTS)"
	@echo "Target: $(TARGET_LIB)"
	@echo "Install prefix: $(PREFIX)"

# Help target
.PHONY: help
help:
	@echo "MT6835 Driver Makefile"
	@echo "======================"
	@echo ""
	@echo "Available targets:"
	@echo "  all         - Build the static library (default)"
	@echo "  clean       - Remove build artifacts"
	@echo "  install     - Install library and headers to $(PREFIX)"
	@echo "  uninstall   - Remove installed files"
	@echo "  info        - Display build information"
	@echo "  help        - Show this help message"
	@echo ""
	@echo "Environment variables:"
	@echo "  CC          - C compiler (default: gcc)"
	@echo "  CFLAGS      - Compiler flags"
	@echo "  PREFIX      - Installation prefix (default: /usr/local)"
	@echo ""
	@echo "Examples:"
	@echo "  make                    # Build the library"
	@echo "  make clean              # Clean build files"
	@echo "  make install PREFIX=~/.local  # Install to home directory"
	@echo "  make CC=arm-none-eabi-gcc     # Cross-compile for ARM"
