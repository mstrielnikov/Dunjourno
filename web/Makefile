# Dunjourno Web Workspace
# Bundles the TypeScript widget SDK and standalone demo page into build/wasm/.

WORKSPACE_ROOT := ..
OUT_DIR        := $(WORKSPACE_ROOT)/build/wasm
BUN            ?= bun

WIDGET_JS := $(OUT_DIR)/dunjourno-widget.js
DEMO_JS   := $(OUT_DIR)/demo.js
DEMO_HTML := $(OUT_DIR)/index.html

DEMO_TS := $(wildcard demo/*.ts)

.DEFAULT_GOAL := all

all: $(WIDGET_JS) $(DEMO_JS) $(DEMO_HTML)

$(WIDGET_JS): widget/dunjourno-widget.ts
	@mkdir -p $(dir $@)
	$(BUN) build widget/dunjourno-widget.ts --target browser --outfile $@

$(DEMO_JS): $(DEMO_TS) widget/dunjourno-widget.ts
	@mkdir -p $(dir $@)
	$(BUN) build demo/demo.ts --target browser --outfile $@

$(DEMO_HTML): demo/index.html
	@mkdir -p $(dir $@)
	cp $< $@

serve:
	@echo "Serving Dunjourno widget demo at http://localhost:8080"
	@$(BUN) run tools/serve.ts

clean:
	rm -f $(WIDGET_JS) $(DEMO_JS) $(DEMO_HTML)

.PHONY: all serve clean
