RAYLIB_INC := third_party/raylib-5.5/src
RAYLIB_NATIVE := build/raylib_native/libraylib.a
RAYLIB_WEB := build/raylib_web/libraylib.a

SRCS := src/types.c src/species.c src/terrain.c src/audio.c src/sim.c src/ui.c src/main.c
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -I$(RAYLIB_INC) -Isrc

.PHONY: all native web clean

all: native web

native: build/poke_war

build/poke_war: $(SRCS) src/*.h $(RAYLIB_NATIVE)
	@mkdir -p build
	clang $(CFLAGS) -pthread $(SRCS) $(RAYLIB_NATIVE) \
		-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL \
		-lm -o build/poke_war

web: web/index.html

web/index.html: $(SRCS) src/*.h $(RAYLIB_WEB) web/shell.html
	@mkdir -p web
	EM_CONFIG=$(CURDIR)/build/.emscripten emcc $(CFLAGS) -DPLATFORM_WEB \
		$(SRCS) $(RAYLIB_WEB) \
		-s USE_GLFW=3 \
		-s ASYNCIFY \
		-s ALLOW_MEMORY_GROWTH=1 \
		-s INITIAL_MEMORY=134217728 \
		-s TOTAL_STACK=8388608 \
		-s EXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU8,HEAP32,HEAP16 \
		--preload-file assets@/assets \
		--shell-file web/shell.html \
		-o web/index.html

clean:
	rm -f build/poke_war web/index.html web/index.js web/index.wasm web/index.data
