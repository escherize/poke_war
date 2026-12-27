# POKE WAR — Pokemon FireRed Battle Draw in Blood + raylib 5.5 (Native macOS & WebAssembly)

BLOOD ?= /Users/bcm/.blood/bin/blood
EMCC ?= EM_CONFIG=$(CURDIR)/build/.emscripten emcc

RAYLIB_SRC := third_party/raylib-5.5/src
RAYLIB_NATIVE_LIB := build/raylib_native/libraylib.a
RAYLIB_WEB_LIB := build/raylib_web/libraylib.a
WASM_IR_DIR := build/blood_wasm_ir

.PHONY: all check test native web pages clean

all: check test native web pages

check:
	$(BLOOD) check

test:
	$(BLOOD) test --release

native:
	@mkdir -p build
	$(BLOOD) build poke_war.main --release -o build/poke_war

web:
	@mkdir -p build web
	@rm -rf $(WASM_IR_DIR)
	$(BLOOD) build poke_war.main --emit ir --target wasm32-unknown-unknown --release -o $(WASM_IR_DIR)
	python3 scripts/patch_blood_wasm_rt.py $(WASM_IR_DIR)/0021-rt.ll
	$(EMCC) -O2 -Wno-override-module \
		-I$(RAYLIB_SRC) \
		$(WASM_IR_DIR)/*.ll platform/bridge_web.c $(RAYLIB_WEB_LIB) \
		-s USE_GLFW=3 \
		-s ASYNCIFY \
		-s ALLOW_MEMORY_GROWTH=1 \
		-s INITIAL_MEMORY=134217728 \
		-s TOTAL_STACK=8388608 \
		-s EXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU8,HEAP32,HEAP16 \
		--preload-file assets@/assets \
		--shell-file web/shell.html \
		-o web/index.html

pages: web
	@mkdir -p docs
	cp web/index.html web/index.js web/index.wasm web/index.data docs/

clean:
	rm -rf build/poke_war $(WASM_IR_DIR) web/index.html web/index.js web/index.wasm web/index.data
