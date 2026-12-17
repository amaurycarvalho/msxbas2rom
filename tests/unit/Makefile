#------------------------------------------------------------------------------#
# MSXBAS2ROM unit testing makefile                                             #
# by Amaury Carvalho (2025)                                                    #
#------------------------------------------------------------------------------#

.PHONY: all clean setup build build-init run run-in-process sanitize tsan coverage

CC = gcc
CXX = g++
AR = ar
LD = g++
WINDRES = windres

SRC_ROOT = ../../src
DEBUG_ASSET_SOURCE_DIR = ../../.opencode/skills/msx-memory-debug-skill/scripts
DEBUG_ASSET_SOURCES = $(DEBUG_ASSET_SOURCE_DIR)/msx-memory-capture.tcl $(DEBUG_ASSET_SOURCE_DIR)/msx-memory-capture-procs.tcl $(DEBUG_ASSET_SOURCE_DIR)/xtest_key.py
GENERATED_DEBUG_ASSETS = $(SRC_ROOT)/infrastructure/emulator/embedded_debug_assets.h
TEST_SRC = ./src
INC = $(shell find $(SRC_ROOT) -type f \( -name "*.h" -o -name "*.hpp" \) -exec dirname {} + | uniq | sort)
CPPFLAGS = -I. $(foreach dir,$(INC),-I$(dir))
DEPFLAGS = -MMD -MP
TMP = ./tmp
SANITIZE ?= 0
SANITIZER_RUN =

ifeq ($(SANITIZE),1)
 OBJ = ./obj-sanitize
 BIN = ./bin-sanitize
 CFLAGS = -Wall -fexceptions -std=c++11 $(OSFLAG) -O0 -D_GLIBCXX_ASSERTIONS \
          -fsanitize=address,undefined -fno-omit-frame-pointer -g
 LDFLAGS = -fsanitize=address,undefined -fno-omit-frame-pointer -g -O0
 SANITIZER_ENV = ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1
else ifeq ($(SANITIZE),tsan)
 OBJ = ./obj-tsan
 BIN = ./bin-tsan
 CFLAGS = -Wall -fexceptions -std=c++11 $(OSFLAG) -O1 -D_GLIBCXX_ASSERTIONS \
          -fsanitize=thread -fno-omit-frame-pointer -g
 LDFLAGS = -fsanitize=thread -fno-omit-frame-pointer -g -O1
 SANITIZER_ENV = TSAN_OPTIONS=halt_on_error=1
else
 OBJ = ./obj
 BIN = ./bin
 CFLAGS = -Wall -fexceptions -std=c++11 $(OSFLAG) --coverage -O0 \
          -D_GLIBCXX_ASSERTIONS
 LDFLAGS = -static-libstdc++ -static-libgcc -static -lstdc++ -lgcc --coverage -O0
endif

SRC_FILES = $(shell find $(SRC_ROOT) -name '*.cpp' ! -path '$(SRC_ROOT)/cli/main.cpp' | sort)
SRC_OBJ = $(patsubst $(SRC_ROOT)/%.cpp,$(OBJ)/src_%.o,$(SRC_FILES))

TEST_SOURCES = $(shell find $(TEST_SRC) -name 'test_*.cpp' | sort)
TEST_OBJ = $(patsubst $(TEST_SRC)/%.cpp,$(OBJ)/%.o,$(TEST_SOURCES))
TEST_BIN = $(BIN)/test_unit
DEP = $(SRC_OBJ:.o=.d) $(TEST_OBJ:.o=.d)

ifeq ($(OS),Windows_NT)
 OSFLAG += -D Win $(PARMS)
 LDFLAGS += -s $(PARMS) -lodbc32 -lwsock32 -lwinspool -lwinmm -lshell32 -lcomctl32 -ladvapi32 -lglu32 -lole32 -loleaut32 -luuid
else
 UNAME_S := $(shell uname -s)
 ifeq ($(UNAME_S),Linux)
   OSFLAG += -D LINUX -pthread
   LDFLAGS += -pthread
   ifeq ($(SANITIZE),1)
     SANITIZER_ENV = ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
   endif
   ifeq ($(SANITIZE),tsan)
     SANITIZER_RUN = setarch $(shell uname -m) -R
   endif
   ifeq ($(SANITIZE),0)
     LDFLAGS += -Wl,--whole-archive -lpthread -Wl,--no-whole-archive
   endif
 endif
 ifeq ($(UNAME_S),Darwin)
   OSFLAG += -D MacOS -pthread
   ifeq ($(SANITIZE),0)
     LDFLAGS =
   endif
   LDFLAGS += -pthread
 endif
endif

all:
	@echo "📌 Run unit tests: make run"

run: build
	@echo "🧭 Running unit tests..."
	@$(SANITIZER_ENV) $(SANITIZER_RUN) $(TEST_BIN)
	@echo "✅ Unit testing finished"

run-in-process: build
	@echo "🧭 Running unit tests in-process..."
	@$(SANITIZER_ENV) $(SANITIZER_RUN) $(TEST_BIN) --in-process
	@echo "✅ Unit testing finished"

sanitize:
	@$(MAKE) SANITIZE=1 run

tsan:
	@$(MAKE) SANITIZE=tsan run

build: setup $(TEST_BIN)

clean:
	@echo "🧹 Cleaning artifacts..."
	@rm -rf $(BIN)/*
	@rm -rf $(OBJ)/*
	@rm -rf ./bin-sanitize ./obj-sanitize
	@rm -rf ./bin-tsan ./obj-tsan
	@rm -rf $(TMP)/*

setup:
	@echo "🧩 Setting up environment..."
	@mkdir -p $(OBJ)
	@mkdir -p $(BIN)

coverage: run
	@gcovr --root . --filter "$(SRC_ROOT)/" --filter "$(TEST_SRC)/" --exclude ".*doctest\.h$$" --exclude ".*third_party/.*" --json-summary=coverage-summary.json --json-summary-pretty --print-summary --fail-under-line 84

$(GENERATED_DEBUG_ASSETS): $(DEBUG_ASSET_SOURCES) ../../scripts/embed_debug_assets.py
	@echo "📦 Generating embedded debug assets..."
	@python3 ../../scripts/embed_debug_assets.py --source-dir $(DEBUG_ASSET_SOURCE_DIR) --output $@

$(OBJ)/src_infrastructure/emulator/openmsx_capture_runner.o: $(GENERATED_DEBUG_ASSETS)

$(OBJ)/src_%.o: $(SRC_ROOT)/%.cpp | setup
	@echo "📦 Compiling source module $<..."
	@mkdir -p $(dir $@)
	@$(CXX) $(CFLAGS) $(CPPFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJ)/test_%.o: $(TEST_SRC)/test_%.cpp | setup
	@echo "📦 Compiling unit test $<..."
	@$(CXX) $(CFLAGS) $(CPPFLAGS) $(DEPFLAGS) -c $< -o $@

$(BIN)/test_unit: $(TEST_OBJ) $(SRC_OBJ) | setup
	@echo "📦 Building unit test binary $@..."
	@$(LD) -o $@ $^ $(LDFLAGS)

-include $(DEP)
