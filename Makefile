CC ?= cc
PYTHON ?= python3
EMCC ?= emcc
WIN_CC ?= i686-w64-mingw32-gcc
SDL_CFLAGS ?= $(shell pkg-config --cflags sdl2)
SDL_LIBS ?= $(shell pkg-config --libs sdl2)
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

.PHONY: all test smoke web windows clean
all: build/linux/warehouse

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

build/windows/warehouse.exe: $(GAME_INPUTS)
	test -n "$(SDL_WIN)" && test -f "$(SDL_WIN)/bin/SDL2.dll"
	mkdir -p $(@D)
	$(WIN_CC) $(CFLAGS) $(INCLUDES) -I"$(SDL_WIN)/include/SDL2" $(GAME_SOURCE) $(LUA_SOURCES) -L"$(SDL_WIN)/lib" -lSDL2 -lm -o $@
	cp "$(SDL_WIN)/bin/SDL2.dll" $(@D)/

web: build/web/index.html

build/web/index.html: $(GAME_INPUTS) src/web_shell.html
	mkdir -p $(@D)
	$(EMCC) -O2 $(INCLUDES) --use-port=sdl2 -sSINGLE_FILE --shell-file src/web_shell.html $(GAME_SOURCE) $(LUA_SOURCES) -o $@

clean:
	rm -rf build
