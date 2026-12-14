CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -Werror
INCLUDES := -Iengine/include
ENGINE   := engine/src/world.cpp engine/src/scenes.cpp
BUILD    := build
EMSDK    ?= emscripten/emsdk:7.0.5

.PHONY: all test asan bench wasm web dev clean

all: $(BUILD)/test_world $(BUILD)/bench

$(BUILD)/test_world: tests/test_world.cpp $(ENGINE) engine/include/grainfall/world.hpp
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $(INCLUDES) tests/test_world.cpp $(ENGINE) -o $@

$(BUILD)/bench: bench/bench.cpp $(ENGINE) engine/include/grainfall/world.hpp
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -O3 -march=native $(INCLUDES) bench/bench.cpp $(ENGINE) -o $@

test: $(BUILD)/test_world
	./$(BUILD)/test_world

# Tests under AddressSanitizer and UndefinedBehaviorSanitizer.
asan:
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer $(INCLUDES) \
		tests/test_world.cpp $(ENGINE) -o $(BUILD)/test_world_asan
	./$(BUILD)/test_world_asan

bench: $(BUILD)/bench
	./$(BUILD)/bench

# Compiles the engine to WebAssembly with Emscripten (em++ if installed,
# otherwise the official Docker image).
EMXX := $(shell command -v em++ 2>/dev/null)
ifeq ($(EMXX),)
EMXX := docker run --rm -u $(shell id -u):$(shell id -g) -v $(CURDIR):/src -w /src $(EMSDK) em++
endif

wasm: web/src/wasm/grainfall.mjs

web/src/wasm/grainfall.mjs: wasm/bindings.cpp $(ENGINE) engine/include/grainfall/world.hpp
	@mkdir -p web/src/wasm
	$(EMXX) -std=c++20 -O3 -flto $(INCLUDES) wasm/bindings.cpp $(ENGINE) -o $@ \
		-sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web -sINITIAL_MEMORY=33554432 \
		-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU32,UTF8ToString -sFILESYSTEM=0 \
		-sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORT_NAME=createGrainfall

web: wasm
	cd web && npm ci && npm run build

dev: wasm
	cd web && npm run dev

clean:
	rm -rf $(BUILD) web/dist web/src/wasm/grainfall.mjs web/src/wasm/grainfall.wasm
