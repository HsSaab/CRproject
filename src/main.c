#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include <stdbool.h>
#include <stdio.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "lua_scripts.h"

static lua_State *lua;

static bool lua_ok(int status)
{
    if (status == LUA_OK) return true;
    fprintf(stderr, "Lua: %s\n", lua_tostring(lua, -1));
    lua_pop(lua, 1);
    return false;
}

static bool load_script(const unsigned char *script, size_t size,
                        const char *name, const char *result)
{
    if (!lua_ok(luaL_loadbufferx(lua, (const char *)script, size, name, "t"))
        || !lua_ok(lua_pcall(lua, 0, result != NULL, 0))) {
        return false;
    }
    if (result) lua_setglobal(lua, result);
    return true;
}

/* The terminal and browser pass the same single-letter commands. */
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
int game_step(int key)
{
    char letter = (char)key;
    lua_getglobal(lua, "play_turn");
    lua_pushlstring(lua, &letter, 1);
    if (!lua_ok(lua_pcall(lua, 1, 1, 0))) return 1;

    puts(lua_tostring(lua, -1));
    lua_pop(lua, 1);
    return 0;
}

int main(void)
{
    lua = luaL_newstate();
    if (!lua) return 1;
    luaL_openlibs(lua);
    if (!load_script(script_game, sizeof(script_game), "@game.lua", "Game")
        || !load_script(script_levels, sizeof(script_levels), "@levels.lua", "levels")
        || !load_script(script_bridge, sizeof(script_bridge), "@bridge.lua", NULL)) {
        lua_close(lua);
        return 1;
    }

#ifdef __EMSCRIPTEN__
    /* Keep the same Lua game alive for subsequent form submissions. */
    return game_step(0);
#else
    puts("WAREHOUSE");
    puts("# wall  @ player  $ crate  . goal  * crate on goal  + player on goal");
    puts("WASD: move  Z: undo  R: restart  N: next  Q: quit");
    puts("Type one letter and press Enter.");

    int status = game_step(0);
    char input[32];
    while (status == 0) {
        fputs("> ", stdout);
        fflush(stdout);
        if (!fgets(input, sizeof(input), stdin)) break;
        if (input[0] == 'q' || input[0] == 'Q') break;
        status = game_step(input[0]);
    }

    lua_close(lua);
    return status;
#endif
}
