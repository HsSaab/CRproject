#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include "lua_scripts.h"

enum { WIDTH = 640, HEIGHT = 480 };

static lua_State *lua;
static SDL_Window *window;
static SDL_Renderer *renderer;
static bool running;
static int status;

static bool lua_ok(int result)
{
    if (result == LUA_OK) return true;
    fprintf(stderr, "Lua: %s\n", lua_tostring(lua, -1));
    lua_pop(lua, 1);
    return false;
}

static bool load_script(const unsigned char *script, size_t size, const char *name)
{
    if (!lua_ok(luaL_loadbuffer(lua, (const char *)script, size, "embedded Lua"))
        || !lua_ok(lua_pcall(lua, 0, name != NULL, 0))) {
        return false;
    }
    if (name) lua_setglobal(lua, name);
    return true;
}

static void set_color(unsigned rgb)
{
    SDL_SetRenderDrawColor(renderer, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255);
}

static unsigned tile_color(char tile)
{
    switch (tile) {
    case '#': return 0x808080; /* wall */
    case '.': return 0x008000; /* goal */
    case '$': return 0xffff00; /* crate */
    case '*': return 0x00ff00; /* crate on goal */
    case '@': case '+': return 0x0080ff; /* player */
    default: return 0x202020; /* floor */
    }
}

static bool render(void)
{
    lua_getglobal(lua, "game_view");
    if (!lua_ok(lua_pcall(lua, 0, 7, 0))) return false;

    const char *board = lua_tostring(lua, -7);
    int width = (int)lua_tointeger(lua, -6);
    int height = (int)lua_tointeger(lua, -5);
    int level = (int)lua_tointeger(lua, -4);
    int total = (int)lua_tointeger(lua, -3);
    int moves = (int)lua_tointeger(lua, -2);
    bool won = lua_toboolean(lua, -1);
    int size = SDL_min(WIDTH / width, HEIGHT / height) - 6;
    int left = (WIDTH - width * size) / 2;
    int top = (HEIGHT - height * size) / 2;

    set_color(won ? 0x004000 : 0x000000);
    SDL_RenderClear(renderer);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            SDL_Rect cell = {left + x * size, top + y * size, size - 2, size - 2};
            set_color(tile_color(board[y * width + x]));
            SDL_RenderFillRect(renderer, &cell);
        }
    }
    SDL_RenderPresent(renderer);

    char title[128];
    snprintf(title, sizeof(title), "Warehouse | Level %d/%d | Moves %d%s",
             level, total, moves, won ? " | Clear! Enter to continue" : "");
    SDL_SetWindowTitle(window, title);
    lua_pop(lua, 7);
    return true;
}

static const char *action_for_key(SDL_Keycode key)
{
    switch (key) {
    case SDLK_UP: case SDLK_w: return "up";
    case SDLK_LEFT: case SDLK_a: return "left";
    case SDLK_DOWN: case SDLK_s: return "down";
    case SDLK_RIGHT: case SDLK_d: return "right";
    case SDLK_z: return "undo";
    case SDLK_r: return "restart";
    case SDLK_RETURN: case SDLK_KP_ENTER: return "next";
    default: return NULL;
    }
}

static void tick(void)
{
    SDL_Event event;
    while (running && SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) running = false;
        if (event.type != SDL_KEYDOWN || event.key.repeat) continue;

        SDL_Keycode key = event.key.keysym.sym;
#ifndef __EMSCRIPTEN__
        if (key == SDLK_ESCAPE) running = false;
#endif
        const char *action = action_for_key(key);
        if (!action) continue;

        lua_getglobal(lua, "game_command");
        lua_pushstring(lua, action);
        if (!lua_ok(lua_pcall(lua, 1, 0, 0))) {
            status = 1;
            running = false;
        }
    }
    if (running && !render()) {
        status = 1;
        running = false;
    }
}

static void cleanup(void)
{
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    lua_close(lua);
}

#ifdef __EMSCRIPTEN__
static void web_tick(void)
{
    tick();
    if (running) return;
    emscripten_cancel_main_loop();
    cleanup();
}
#else
static bool smoke_test(void)
{
    SDL_Event key = {0};
    key.type = SDL_KEYDOWN;
    key.key.keysym.sym = SDLK_RIGHT;
    if (SDL_PushEvent(&key) != 1 || SDL_PushEvent(&key) != 1) return false;
    tick();
    return status == 0 && strstr(SDL_GetWindowTitle(window), "Moves 2 | Clear!") != NULL;
}
#endif

int main(int argc, char **argv)
{
    lua = luaL_newstate();
    if (!lua) return 1;
    luaL_openlibs(lua);
    if (!load_script(script_game, sizeof(script_game), "Game")
        || !load_script(script_levels, sizeof(script_levels), "levels")
        || !load_script(script_bridge, sizeof(script_bridge), NULL)) {
        cleanup();
        return 1;
    }

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) == 0) {
        window = SDL_CreateWindow("Warehouse", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                  WIDTH, HEIGHT, SDL_WINDOW_RESIZABLE);
    }
    if (window) renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer || SDL_RenderSetLogicalSize(renderer, WIDTH, HEIGHT) != 0) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        cleanup();
        return 1;
    }

    running = true;
#ifdef __EMSCRIPTEN__
    (void)argc;
    (void)argv;
    emscripten_set_main_loop(web_tick, 0, 1);
#else
    if (argc == 2 && strcmp(argv[1], "--smoke") == 0) {
        status = smoke_test() ? 0 : 1;
    } else {
        while (running) {
            tick();
            SDL_Delay(16);
        }
    }
#endif
    cleanup();
    return status;
}
