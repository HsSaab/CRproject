local Game = dofile("src/game.lua")
local levels = dofile("src/levels.lua")
local directions = {u = "up", d = "down", l = "left", r = "right"}
local choices = {"up", "down", "left", "right"}

local function snapshot(game)
    return game:board() .. ":" .. #game.history
end

local function play(game, steps)
    for step in steps:gmatch(".") do
        assert(game:move(directions[step]), "solution has an invalid move")
    end
end

do
    local game = Game.new(levels)
    local start = snapshot(game)
    game:command("next")
    assert(game.level == 1, "unfinished level can be skipped")
    play(game, "rr")
    assert(game:won() and #game.history == 2, "first level must be solved in two pushes")
    assert(not game:move("left"), "moves after winning must be blocked")
    assert(game:undo() and not game:won(), "undo must reopen a finished level")
    assert(game:undo() and snapshot(game) == start, "undo must restore the starting state")
    assert(not game:undo(), "cannot undo before the first move")
    game:move("right")
    game:command("restart")
    assert(snapshot(game) == start, "restart must reset the board and move counter")
end

do
    local game = Game.new({{"#######", "# @$$##", "#  .. #", "#######"}})
    local start = snapshot(game)
    assert(not game:move("right") and snapshot(game) == start, "cannot push two crates")
    assert(not game:move("up") and snapshot(game) == start, "cannot walk into a wall")
    game = Game.new({{"#####", "# @$#", "# . #", "#####"}})
    start = snapshot(game)
    assert(not game:move("right") and snapshot(game) == start, "cannot push a crate into a wall")
end

do
    local game = Game.new(levels)
    for level, solution in ipairs({"rr", "ddururdd", "lluuddrrrruu"}) do
        assert(game.level == level, "unexpected level order")
        play(game, solution)
        assert(game:won(), "level " .. level .. " must be solvable")
        game:command("next")
        assert(#game.history == 0, "a new level must clear move history")
    end
    assert(game.level == 1, "replay must return to the first level")
end

math.randomseed(20261203)
local checks = 0
for level = 1, #levels do
    for _ = 1, 100 do
        local game = Game.new(levels)
        game:load(level)
        local _, crates = game:board():gsub("[$*]", "")
        for _ = 1, 60 do
            local before = snapshot(game)
            local direction = choices[math.random(#choices)]
            if game:move(direction) then
                local after = snapshot(game)
                local _, current_crates = game:board():gsub("[$*]", "")
                assert(current_crates == crates, "crate count changed")
                assert(#game.history > 0, "successful move must be recorded")
                assert(game:undo() and snapshot(game) == before, "move and undo must compose to identity")
                assert(game:move(direction) and snapshot(game) == after, "same move must reproduce state")
            else
                assert(snapshot(game) == before, "blocked move must leave the entire state intact")
            end
            if game:won() then game:command("restart") end
            checks = checks + 1
        end
    end
end

print(("Game tests passed, including %d generated move checks"):format(checks))
