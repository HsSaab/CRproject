CC ?= cc
PYTHON ?= python3
EMCC ?= emcc
WIN_CC ?= i686-w64-mingw32-gcc
SDL_CFLAGS ?= $(shell pkg-config --cflags sdl2)
SDL_LIBS ?= $(shell pkg-config --libs sdl2)
SDL_VERSION = 2.32.10
SDL_MINGW_ARCHIVE = build/deps/SDL2-devel-$(SDL_VERSION)-mingw.tar.gz
SDL_MINGW_SHA256 = 83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2
SDL_LOCAL = SDL2-$(SDL_VERSION)/i686-w64-mingw32
SDL_CACHED = build/deps/$(SDL_LOCAL)
SDL_WIN ?= $(if $(wildcard $(SDL_LOCAL)/bin/SDL2.dll),$(SDL_LOCAL),$(SDL_CACHED))
ifeq ($(SDL_WIN),$(SDL_CACHED))
SDL_WIN_DEP = $(SDL_CACHED)/bin/SDL2.dll
endif
CFLAGS ?= -O2 -g
PROJECT_WARNINGS = -Wall -Wextra -Wpedantic
LUA_ARCHIVE = vendor/lua-5.4.8.tar.gz
LUA_BUILD = build/vendor
LUA_DIR = $(LUA_BUILD)/lua-5.4.8/src
LUA_READY = $(LUA_BUILD)/lua-5.4.8/.unpacked
LUA_SOURCES = $(addprefix $(LUA_BUILD)/,$(shell tar -tzf $(LUA_ARCHIVE) | grep '/src/.*[.]c$$' | grep -vE '/(lua|luac)[.]c$$'))
SCRIPTS = src/game.lua src/levels.lua src/bridge.lua
HEADER = build/lua_scripts.h
GAME_SOURCE = src/main.c
GAME_INPUTS = $(GAME_SOURCE) $(HEADER) $(LUA_READY)
INCLUDES = -I$(LUA_DIR) -Ibuild

.DELETE_ON_ERROR:
.PHONY: all run test smoke web windows run-windows clean
all: build/linux/warehouse

run: build/linux/warehouse
	./build/linux/warehouse

$(HEADER): tools/embed_lua.py $(SCRIPTS)
	mkdir -p $(@D)
	$(PYTHON) tools/embed_lua.py $@ $(SCRIPTS)

$(LUA_READY): $(LUA_ARCHIVE)
	mkdir -p $(LUA_BUILD)
	tar -xzf $< -C $(LUA_BUILD)
	touch $@

build/linux/main.o: $(GAME_INPUTS)
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PROJECT_WARNINGS) -std=c11 $(INCLUDES) $(SDL_CFLAGS) -c $(GAME_SOURCE) -o $@

build/linux/warehouse: build/linux/main.o $(LUA_READY)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -DLUA_USE_LINUX $< $(LUA_SOURCES) $(SDL_LIBS) -lm -ldl -o $@

build/lua: $(LUA_READY)
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -DLUA_USE_LINUX $(LUA_DIR)/lua.c $(LUA_SOURCES) -lm -ldl -o $@

test: build/lua
	build/lua tests/game_test.lua

smoke: build/linux/warehouse
	SDL_VIDEODRIVER=dummy build/linux/warehouse --smoke

windows: build/windows/warehouse.exe
	cp "$(SDL_WIN)/bin/SDL2.dll" build/windows/

run-windows: windows
	./build/windows/warehouse.exe

$(SDL_MINGW_ARCHIVE):
	mkdir -p $(@D)
	curl -fL --retry 3 "https://www.libsdl.org/release/$(@F)" -o "$@.tmp"
	printf '%s  %s\n' "$(SDL_MINGW_SHA256)" "$@.tmp" | sha256sum -c -
	mv "$@.tmp" "$@"

$(SDL_CACHED)/bin/SDL2.dll: $(SDL_MINGW_ARCHIVE)
	tar -xzf "$<" -C build/deps
	touch "$@"

build/windows/warehouse.exe: $(GAME_INPUTS) $(SDL_WIN_DEP)
	test -f "$(SDL_WIN)/bin/SDL2.dll"
	mkdir -p $(@D)
	$(WIN_CC) $(CFLAGS) $(INCLUDES) -I"$(SDL_WIN)/include/SDL2" $(GAME_SOURCE) $(LUA_SOURCES) -L"$(SDL_WIN)/lib" -lSDL2 -lm -o $@

web: build/web/index.html

build/web/index.html: $(GAME_INPUTS) src/web_shell.html
	mkdir -p $(@D)
	$(EMCC) -O2 $(INCLUDES) --use-port=sdl2 -sSINGLE_FILE --shell-file src/web_shell.html $(GAME_SOURCE) $(LUA_SOURCES) -o $@

clean:
	rm -rf build
