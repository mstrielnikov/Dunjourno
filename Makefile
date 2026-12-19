# Dunjourno — Multi-Language Workspace Makefile
# ──────────────────────────────────────────────────────────────────────────────
# Layout:
#   engine/     Layered C++23 procedural terrain generator & isometric renderer
#               (core -> geometry -> render / ui -> app -> targets/{native,wasm})
#   web/        TypeScript DunjournoWidget SDK, interactive demo & Bun server
#   demo/       Reference screenshots
#   .toolchain/ Local bootstrapped SDKs (python 3.11, emsdk, raylib-src, vcpkg)
#   build/      All compiled/bundled build outputs
#
# Targets:
#   make gui         Build native desktop GUI           → build/bin/Dunjourno-gui
#   make wasm        Build Wasm engine + TS widget/demo → build/wasm/
#   make run         Build & run native desktop GUI
#   make test        Run headless C++23 unit tests (core + geometry, no GPU needed)
#   make serve       Build & serve web widget demo      (http://localhost:8080)
#   make setup-wasm  Bootstrap .toolchain/{python,emsdk,raylib-src}
#   make clean       Remove build artifacts

.DEFAULT_GOAL := gui

gui:
	$(MAKE) -C engine native

wasm:
	$(MAKE) -C engine wasm
	$(MAKE) -C web

run: gui
	@./build/bin/Dunjourno-gui

test:
	@$(MAKE) --no-print-directory -C engine test

serve: wasm
	@$(MAKE) --no-print-directory -C web serve

# Fetch standalone Python 3.11 BEFORE running emsdk so emsdk.py (which uses
# Python 3.10+ `match` syntax) works even on hosts with older system python3.
setup-wasm:
	@mkdir -p .toolchain
	@echo "=== Fetching standalone Python 3.11 (.toolchain/python) ==="
	@test -d .toolchain/python || ( \
		curl -sL https://github.com/indygreg/python-build-standalone/releases/download/20240415/cpython-3.11.9+20240415-x86_64-unknown-linux-gnu-install_only.tar.gz | tar xz -C .toolchain && \
		ln -sf python3.11 .toolchain/python/bin/python3 \
	)
	@echo "=== Setting up EMSDK sandbox (.toolchain/emsdk) ==="
	@test -d .toolchain/emsdk || git clone https://github.com/emscripten-core/emsdk.git .toolchain/emsdk
	@export EMSDK_PYTHON="$(abspath .toolchain/python/bin/python3.11)" && \
		export PATH="$(abspath .toolchain/python/bin):$$PATH" && \
		cd .toolchain/emsdk && ./emsdk install latest && ./emsdk activate latest
	@echo "=== Fetching Raylib source (.toolchain/raylib-src) ==="
	@test -d .toolchain/raylib-src || git clone --depth 1 https://github.com/raysan5/raylib.git .toolchain/raylib-src
	@echo "Done. Run 'make wasm' or 'make serve'."

clean:
	$(MAKE) -C engine clean
	$(MAKE) -C web clean
	rm -rf build

clean-all: clean
	$(MAKE) -C engine clean-all

.PHONY: gui wasm run test serve setup-wasm clean clean-all
