# Native (host) C++23 toolchain detection, shared by targets/native and tests.
# Requires: TOOLCHAIN. Provides: CXX, AR, TOOLCHAIN_FLAGS, TOOLCHAIN_LDFLAGS.

ifneq ($(wildcard $(TOOLCHAIN)/llvm/bin/clang++),)
  CXX               := $(TOOLCHAIN)/llvm/bin/clang++
  AR                := $(TOOLCHAIN)/llvm/bin/llvm-ar
  TOOLCHAIN_FLAGS   := -stdlib=libc++
  TOOLCHAIN_LDFLAGS := -fuse-ld=lld -stdlib=libc++ -Wl,-rpath,'$$ORIGIN/../../.toolchain/llvm/lib/x86_64-unknown-linux-gnu'
else ifneq ($(wildcard /usr/local/llvm/bin/clang++),)
  CXX               := /usr/local/llvm/bin/clang++
  AR                := /usr/local/llvm/bin/llvm-ar
  TOOLCHAIN_FLAGS   := -stdlib=libc++
  TOOLCHAIN_LDFLAGS := -fuse-ld=lld -stdlib=libc++ -Wl,-rpath,/usr/local/llvm/lib/x86_64-unknown-linux-gnu
else
  CXX               ?= clang++
  AR                ?= ar
  TOOLCHAIN_FLAGS   :=
  TOOLCHAIN_LDFLAGS :=
endif
