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

enum { SCREEN_WIDTH = 640, SCREEN_HEIGHT = 480 };

typedef struct {
    lua_State *lua;
    SDL_Window *window;
    SDL_Renderer *renderer;
    bool running;
    int status;
} App;

static bool lua_result(lua_State *lua, int status)
{
    if (status == LUA_OK) return true;
    fprintf(stderr, "Lua: %s\n", lua_tostring(lua, -1));
    lua_pop(lua, 1);
    return false;
}

static bool load_script(lua_State *lua, const unsigned char *script, size_t size,
                        const char *name, const char *result)
{
    if (!lua_result(lua, luaL_loadbufferx(lua, (const char *)script, size, name, "t"))
        || !lua_result(lua, lua_pcall(lua, 0, result != NULL, 0))) {
        return false;
    }
    if (result) lua_setglobal(lua, result);
    return true;
}

static bool command(lua_State *lua, const char *action)
{
    lua_getglobal(lua, "game_command");
    lua_pushstring(lua, action);
    return lua_result(lua, lua_pcall(lua, 1, 0, 0));
}

static void rectangle(SDL_Renderer *renderer, int x, int y, int w, int h,
                      unsigned rgb)
{
    SDL_Rect rect = {x, y, w, h};
    SDL_SetRenderDrawColor(renderer, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255);
    SDL_RenderFillRect(renderer, &rect);
}

/* Five pixels per row. Only glyphs used by the interface are needed. */
static const struct {
    char letter;
    unsigned char rows[7];
} font[] = {
    {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},
    {'2',{14,17,1,2,4,8,31}},    {'3',{30,1,1,14,1,1,30}},
    {'4',{2,6,10,18,31,2,2}},    {'5',{31,16,16,30,1,1,30}},
    {'6',{14,16,16,30,17,17,14}}, {'7',{31,1,2,4,8,8,8}},
    {'8',{14,17,17,14,17,17,14}}, {'9',{14,17,17,15,1,1,14}},
    {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}},
    {'C',{14,17,16,16,16,17,14}}, {'D',{30,17,17,17,17,17,30}},
    {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
    {'G',{14,17,16,23,17,17,15}}, {'H',{17,17,17,31,17,17,17}},
    {'I',{14,4,4,4,4,4,14}},     {'J',{7,2,2,2,2,18,12}},
    {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
    {'M',{17,27,21,21,17,17,17}}, {'N',{17,25,21,19,17,17,17}},
    {'O',{14,17,17,17,17,17,14}}, {'P',{30,17,17,30,16,16,16}},
    {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
    {'S',{15,16,16,14,1,1,30}},   {'T',{31,4,4,4,4,4,4}},
    {'U',{17,17,17,17,17,17,14}}, {'V',{17,17,17,17,17,10,4}},
    {'W',{17,17,17,21,21,21,10}}, {'X',{17,17,10,4,10,17,17}},
    {'Y',{17,17,10,4,4,4,4}},    {'Z',{31,1,2,4,8,16,31}},
    {'/',{1,1,2,4,8,16,16}},      {'-',{0,0,0,31,0,0,0}},
};

static void text(SDL_Renderer *renderer, int x, int y, int scale,
                 unsigned color, const char *message)
{
    for (; *message; message++, x += 6 * scale) {
        for (size_t glyph = 0; glyph < sizeof(font) / sizeof(font[0]); glyph++) {
            if (font[glyph].letter != *message) continue;
            for (int row = 0; row < 7; row++) {
                for (int col = 0; col < 5; col++) {
                    if (font[glyph].rows[row] & (16 >> col))
                        rectangle(renderer, x + col * scale, y + row * scale,
                                  scale, scale, color);
                }
            }
            break;
        }
    }
}

static void draw_tile(SDL_Renderer *renderer, char tile, int x, int y, int size)
{
    bool goal = tile == '.' || tile == '*' || tile == '+';
    bool crate = tile == '$' || tile == '*';

    rectangle(renderer, x, y, size - 1, size - 1, 0x202c38);
    if (tile == '#') {
        rectangle(renderer, x, y, size - 1, size - 1, 0x41586b);
        rectangle(renderer, x + 3, y + 3, size - 7, 3, 0x638097);
        return;
    }
    if (goal) {
        rectangle(renderer, x + 5, y + 5, size - 11, size - 11, 0x61d7aa);
        rectangle(renderer, x + 8, y + 8, size - 17, size - 17, 0x253e3c);
    }
    if (crate) {
        rectangle(renderer, x + 10, y + 10, size - 21, size - 21,
                  goal ? 0x80e8b9 : 0xf3b568);
        rectangle(renderer, x + 14, y + 14, size - 29, size - 29,
                  goal ? 0x408c76 : 0x98603f);
    }
    if (tile == '@' || tile == '+') {
        rectangle(renderer, x + 12, y + 10, size - 25, size - 21, 0xb9dbff);
        rectangle(renderer, x + size / 2 - 7, y + 17, 4, 5, 0x202c38);
        rectangle(renderer, x + size / 2 + 3, y + 17, 4, 5, 0x202c38);
    }
}

static bool render(App *app)
{
    lua_State *lua = app->lua;
    SDL_Renderer *renderer = app->renderer;
    lua_getglobal(lua, "game_view");
    if (!lua_result(lua, lua_pcall(lua, 0, 7, 0))) return false;

    const char *board = lua_tostring(lua, -7);
    int width = (int)lua_tointeger(lua, -6);
    int height = (int)lua_tointeger(lua, -5);
    int level = (int)lua_tointeger(lua, -4);
    int total = (int)lua_tointeger(lua, -3);
    int moves = (int)lua_tointeger(lua, -2);
    bool won = lua_toboolean(lua, -1);
    int tile = SDL_min(54, 300 / height);
    int left = (SCREEN_WIDTH - width * tile) / 2;
    int top = 96 + (300 - height * tile) / 2;
    char status[64];

    rectangle(renderer, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0x111a22);
    rectangle(renderer, 0, 0, SCREEN_WIDTH, 88, 0x182531);
    text(renderer, 26, 22, 4, 0xe9f3fb, "WAREHOUSE");
    snprintf(status, sizeof(status), "LEVEL %d/%d   MOVES %d", level, total, moves);
    text(renderer, 27, 62, 2, 0x9db7c7, status);
    rectangle(renderer, left - 7, top - 7, width * tile + 13, height * tile + 13, 0x344653);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++)
            draw_tile(renderer, board[y * width + x], left + x * tile, top + y * tile, tile);
    }

    if (won) {
        const char *result = level == total ? "ALL LEVELS CLEAR - ENTER TO REPLAY"
                                           : "LEVEL CLEAR - ENTER TO CONTINUE";
        text(renderer, 26, 408, 2, 0x80e8b9, result);
    } else {
        text(renderer, 26, 408, 2, 0xe9f3fb, "PUSH CRATES ONTO THE GREEN TILES");
    }
    rectangle(renderer, 0, 437, SCREEN_WIDTH, 43, 0x182531);
    text(renderer, 26, 452, 2, 0x9db7c7, "ARROWS / WASD   Z UNDO   R RESTART");
    SDL_RenderPresent(renderer);
    lua_pop(lua, 7);
    return true;
}

static const char *action_for_key(SDL_Keycode key)
{
    switch (key) {
    case SDLK_UP: case SDLK_w: return "up";
    case SDLK_DOWN: case SDLK_s: return "down";
    case SDLK_LEFT: case SDLK_a: return "left";
    case SDLK_RIGHT: case SDLK_d: return "right";
    case SDLK_z: return "undo";
    case SDLK_r: return "restart";
    case SDLK_RETURN: case SDLK_KP_ENTER: return "next";
    default: return NULL;
    }
}

static void tick(void *context)
{
    App *app = context;
    SDL_Event event;

    while (app->running && SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) app->running = false;
        if (event.type == SDL_KEYDOWN && !event.key.repeat) {
#ifndef __EMSCRIPTEN__
            if (event.key.keysym.sym == SDLK_ESCAPE) app->running = false;
#endif
            const char *action = action_for_key(event.key.keysym.sym);
            if (action && !command(app->lua, action)) {
                app->status = 1;
                app->running = false;
            }
        }
    }
    if (app->running && !render(app)) {
        app->status = 1;
        app->running = false;
    }
}

static void cleanup(App *app)
{
    SDL_DestroyRenderer(app->renderer);
    SDL_DestroyWindow(app->window);
    SDL_Quit();
    if (app->lua) lua_close(app->lua);
}

#ifdef __EMSCRIPTEN__
static void web_tick(void *context)
{
    App *app = context;
    tick(app);
    if (!app->running) {
        emscripten_cancel_main_loop();
        cleanup(app);
    }
}
#else
/* Exercise keyboard event -> C -> Lua -> renderer with a scriptable check. */
static bool smoke_test(App *app)
{
    for (int step = 0; step < 2; step++) {
        SDL_Event event = {0};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = SDLK_RIGHT;
        if (SDL_PushEvent(&event) != 1) return false;
        tick(app);
    }
    if (app->status) return false;
    lua_getglobal(app->lua, "game_view");
    if (!lua_result(app->lua, lua_pcall(app->lua, 0, 7, 0))) return false;
    bool ok = lua_tointeger(app->lua, -2) == 2 && lua_toboolean(app->lua, -1);
    lua_pop(app->lua, 7);
    return ok;
}
#endif

int main(int argc, char **argv)
{
    static App app;
    app.status = 1;
    app.lua = luaL_newstate();
    if (!app.lua) return 1;
    luaL_openlibs(app.lua);
    if (!load_script(app.lua, script_game, sizeof(script_game), "@game.lua", "Game")
        || !load_script(app.lua, script_levels, sizeof(script_levels), "@levels.lua", "levels")
        || !load_script(app.lua, script_bridge, sizeof(script_bridge), "@bridge.lua", NULL))
        goto done;

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) goto sdl_error;
    app.window = SDL_CreateWindow("Warehouse - Sokoban", SDL_WINDOWPOS_CENTERED,
                                 SDL_WINDOWPOS_CENTERED, SCREEN_WIDTH, SCREEN_HEIGHT,
                                 SDL_WINDOW_RESIZABLE);
    if (!app.window) goto sdl_error;
    app.renderer = SDL_CreateRenderer(app.window, -1, SDL_RENDERER_ACCELERATED);
    if (!app.renderer) app.renderer = SDL_CreateRenderer(app.window, -1, SDL_RENDERER_SOFTWARE);
    if (!app.renderer || SDL_RenderSetLogicalSize(app.renderer, SCREEN_WIDTH, SCREEN_HEIGHT) != 0)
        goto sdl_error;
    SDL_RenderSetIntegerScale(app.renderer, SDL_FALSE);

    app.status = 0;
    app.running = true;
#ifdef __EMSCRIPTEN__
    (void)argc;
    (void)argv;
    emscripten_set_main_loop_arg(web_tick, &app, 0, 1);
#else
    if (argc == 2 && strcmp(argv[1], "--smoke") == 0) {
        app.status = smoke_test(&app) ? 0 : 1;
        if (!app.status) puts("SDL input and embedded Lua smoke test passed");
    } else {
        while (app.running) {
            tick(&app);
            SDL_Delay(16);
        }
    }
#endif
    goto done;

sdl_error:
    fprintf(stderr, "SDL: %s\n", SDL_GetError());
done:
    cleanup(&app);
    return app.status;
}
