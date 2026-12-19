# Headless unit tests for the raylib-free layers (core + geometry).
# No window, GPU, or raylib required:  make test   (from the project root)

WORKSPACE_ROOT := ../..
ENGINE_ROOT    := ..
include $(ENGINE_ROOT)/mk/common.mk
include $(ENGINE_ROOT)/mk/native-toolchain.mk

.DEFAULT_GOAL := run

# Only renderer-agnostic layers are linked here; any accidental raylib include breaks compilation.
TESTED_SRCS := $(wildcard $(ENGINE_ROOT)/src/core/*.cpp $(ENGINE_ROOT)/src/geometry/*.cpp)
TEST_SRCS   := $(wildcard *.cpp)

TEST_BIN := $(BUILD_ROOT)/tests/dunjourno-tests
CXXFLAGS := $(CXXSTD) $(WARNINGS) -g $(TOOLCHAIN_FLAGS) $(INCLUDES)

$(TEST_BIN): $(TEST_SRCS) $(TESTED_SRCS) $(wildcard *.hpp) $(shell find $(ENGINE_ROOT)/include -name '*.hpp')
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(TEST_SRCS) $(TESTED_SRCS) $(TOOLCHAIN_LDFLAGS) -o $@

run: $(TEST_BIN)
	@$(TEST_BIN)

clean:
	rm -f $(TEST_BIN)

.PHONY: run clean
