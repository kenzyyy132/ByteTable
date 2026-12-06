# ByteTable Makefile — GNU Make on Linux / WSL.
# Targets:
#   make            build the CLI, the test runner and the GTK GUI into build/
#   make core       build only the CLI and tests (no GTK needed)
#   make test       unit tests + end-to-end CLI tests
#   make sanitize   rebuild into build-san/ with ASan + UBSan and run all tests
#   make run-gui    start the GUI
#   make bench      timing and memory benchmark (bench/bench.sh, docs/BENCHMARKS.md)
#   make clean      delete build/, build-san/ and build-bench/

CC       = gcc
CFLAGS   = -std=c17 -Wall -Wextra -Wpedantic -g -O0 $(EXTRA_CFLAGS)
CPPFLAGS = -Isrc -MMD -MP
LDFLAGS  = $(EXTRA_LDFLAGS)
SAN      = -fsanitize=address,undefined -fno-omit-frame-pointer

# Output directory. "make sanitize" overrides it so the two builds never mix.
BUILD ?= build

# Source lists: every .c in src/ becomes part of the library automatically.
LIB_SRC  = $(wildcard src/*.c)
CLI_SRC  = cli/main.c
TEST_SRC = $(wildcard tests/*.c)
GUI_SRC  = $(wildcard gui/*.c)

# src/schema.c -> build/src/schema.o (same idea for cli/, tests/ and gui/)
LIB_OBJ  = $(patsubst %.c,$(BUILD)/%.o,$(LIB_SRC))
CLI_OBJ  = $(patsubst %.c,$(BUILD)/%.o,$(CLI_SRC))
TEST_OBJ = $(patsubst %.c,$(BUILD)/%.o,$(TEST_SRC))
GUI_OBJ  = $(patsubst %.c,$(BUILD)/%.o,$(GUI_SRC))

LIB   = $(BUILD)/libbytetable.a
CLI   = $(BUILD)/bytetable
TESTS = $(BUILD)/run_tests
GUI   = $(BUILD)/bytetable-gui

# GTK compile and link flags come from pkg-config (only used for the GUI).
GTK_CFLAGS = $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS   = $(shell pkg-config --libs gtk+-3.0)

.PHONY: all core gui test sanitize run-gui bench clean

all: core gui
core: $(CLI) $(TESTS)
gui: $(GUI)

# GUI resources (theme.css, logo, icons) are compiled into the program with
# glib-compile-resources, so the GUI finds them from any working directory.
RES_DIR  = gui/resources
RES_XML  = $(RES_DIR)/bytetable.gresource.xml
RES_DEPS = $(RES_XML) $(wildcard $(RES_DIR)/*.css $(RES_DIR)/*.svg $(RES_DIR)/icons/scalable/actions/*.svg)
RES_C    = $(BUILD)/gui/resources.c
RES_OBJ  = $(BUILD)/gui/resources.o

$(RES_C): $(RES_DEPS)
	@mkdir -p $(dir $@)
	glib-compile-resources --sourcedir=$(RES_DIR) --generate-source --target=$@ $(RES_XML)

# Generated code (one long byte array): compiled without -Wpedantic.
$(RES_OBJ): $(RES_C)
	$(CC) $(GTK_CFLAGS) -g $(EXTRA_CFLAGS) -c $< -o $@

# Compile one .c into one .o (create the output folder first).
# -MMD -MP also write a .d file listing the headers this .c includes.
$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# GUI objects additionally need the GTK include paths, and the absolute path
# of the demo/ folder for "Load demo dataset".
$(GUI_OBJ): CPPFLAGS += $(GTK_CFLAGS) -DBT_DEMO_DIR='"$(CURDIR)/demo"'

# Static library = an archive of the engine's object files.
$(LIB): $(LIB_OBJ)
	ar rcs $@ $^

# Link programs: their own objects first, then the library.
$(CLI): $(CLI_OBJ) $(LIB)
	$(CC) $(CFLAGS) $(CLI_OBJ) $(LIB) $(LDFLAGS) -o $@

$(TESTS): $(TEST_OBJ) $(LIB)
	$(CC) $(CFLAGS) $(TEST_OBJ) $(LIB) $(LDFLAGS) -o $@

$(GUI): $(GUI_OBJ) $(RES_OBJ) $(LIB)
	$(CC) $(CFLAGS) $(GUI_OBJ) $(RES_OBJ) $(LIB) $(LDFLAGS) $(GTK_LIBS) -o $@

test: $(TESTS) $(CLI)
	./$(TESTS)
	bash tests/integration.sh ./$(CLI)

sanitize:
	$(MAKE) BUILD=build-san EXTRA_CFLAGS="$(SAN)" EXTRA_LDFLAGS="$(SAN)" test

run-gui: $(GUI)
	./$(GUI)

bench:
	bash bench/bench.sh

clean:
	rm -rf build build-san build-bench

# Rebuild a .o when a header it includes changes (files exist after first build).
-include $(LIB_OBJ:.o=.d) $(CLI_OBJ:.o=.d) $(TEST_OBJ:.o=.d) $(GUI_OBJ:.o=.d)
