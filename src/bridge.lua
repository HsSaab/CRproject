local game = Game.new(levels)
local keys = {
    w = "up", a = "left", s = "down", d = "right",
    z = "undo", r = "restart", n = "next",
}

function play_turn(key)
    local action = keys[key:lower()]
    if action then game:command(action) end

    local lines = {("LEVEL %d/%d  MOVES %d"):format(game.level, #levels, #game.history)}
    local board = game:board()
    for start = 1, #board, game.width do
        lines[#lines + 1] = board:sub(start, start + game.width - 1)
    end
    if game:won() then
        lines[#lines + 1] = game.level == #levels and "ALL LEVELS CLEAR - N: replay"
                                                   or "LEVEL CLEAR - N: next level"
    end
    return table.concat(lines, "\n")
end
