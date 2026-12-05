CC ?= cc
PYTHON ?= python3
EMCC ?= emcc
WIN_CC ?= i686-w64-mingw32-gcc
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
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PROJECT_WARNINGS) -std=c11 $(INCLUDES) -c $(GAME_SOURCE) -o $@

build/linux/warehouse: build/linux/main.o $(LUA_READY)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -DLUA_USE_LINUX $< $(LUA_SOURCES) -lm -ldl -o $@

build/lua: $(LUA_READY)
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -DLUA_USE_LINUX $(LUA_DIR)/lua.c $(LUA_SOURCES) -lm -ldl -o $@

test: build/lua
	build/lua tests/game_test.lua

smoke: build/linux/warehouse
	printf 'd\nd\nq\n' | ./build/linux/warehouse | grep -Fx 'LEVEL CLEAR - N: next level'

windows: build/windows/warehouse.exe

run-windows: windows
	./build/windows/warehouse.exe

build/windows/warehouse.exe: $(GAME_INPUTS)
	mkdir -p $(@D)
	$(WIN_CC) $(CFLAGS) $(INCLUDES) $(GAME_SOURCE) $(LUA_SOURCES) -lm -o $@

web: build/web/index.html

build/web/index.html: $(GAME_INPUTS) src/web_shell.html
	mkdir -p $(@D)
	$(EMCC) -O2 $(INCLUDES) -sSINGLE_FILE --shell-file src/web_shell.html $(GAME_SOURCE) $(LUA_SOURCES) -o $@

clean:
	rm -rf build
