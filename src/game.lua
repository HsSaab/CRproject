local Game = {}
Game.__index = Game

local directions = {
    up = {0, -1}, down = {0, 1},
    left = {-1, 0}, right = {1, 0},
}

function Game.new(levels)
    local self = setmetatable({levels = levels}, Game)
    self:load(1)
    return self
end

function Game:load(index)
    local rows = assert(self.levels[index], "unknown level")
    self.level = index
    self.width = #rows[1]
    self.height = #rows
    self.walls, self.goals, self.crates = {}, {}, {}
    self.history = {}
    local players, crates, goals = 0, 0, 0

    for y, row in ipairs(rows) do
        assert(#row == self.width, "level rows must have the same width")
        for x = 1, self.width do
            local tile = row:sub(x, x)
            local cell = (y - 1) * self.width + x
            assert(tile:match("^[# @$.+*]$"), "unknown tile")
            if tile == "#" then self.walls[cell] = true end
            if tile == "." or tile == "+" or tile == "*" then
                self.goals[cell] = true
                goals = goals + 1
            end
            if tile == "$" or tile == "*" then
                self.crates[cell] = true
                crates = crates + 1
            end
            if tile == "@" or tile == "+" then
                self.player = cell
                players = players + 1
            end
        end
    end
    assert(players == 1 and crates > 0 and crates == goals, "invalid players, crates or goals")
end

function Game:neighbor(cell, dx, dy)
    local x = (cell - 1) % self.width + 1 + dx
    local y = (cell - 1) // self.width + 1 + dy
    if x < 1 or x > self.width or y < 1 or y > self.height then return nil end
    return (y - 1) * self.width + x
end

function Game:won()
    for cell in pairs(self.goals) do
        if not self.crates[cell] then return false end
    end
    return true
end

function Game:move(direction)
    local delta = directions[direction]
    if not delta or self:won() then return false end
    local target = self:neighbor(self.player, delta[1], delta[2])
    if not target or self.walls[target] then return false end

    local crate_target
    if self.crates[target] then
        crate_target = self:neighbor(target, delta[1], delta[2])
        if not crate_target or self.walls[crate_target] or self.crates[crate_target] then
            return false
        end
        self.crates[target] = nil
        self.crates[crate_target] = true
    end

    self.history[#self.history + 1] = {
        player = self.player, target = target, crate_target = crate_target,
    }
    self.player = target
    return true
end

function Game:undo()
    local turn = table.remove(self.history)
    if not turn then return false end
    self.player = turn.player
    if turn.crate_target then
        self.crates[turn.crate_target] = nil
        self.crates[turn.target] = true
    end
    return true
end

function Game:command(command)
    if command == "undo" then
        self:undo()
    elseif command == "restart" then
        self:load(self.level)
    elseif command == "next" then
        if self:won() then self:load(self.level % #self.levels + 1) end
    else
        self:move(command)
    end
end

-- A flat board keeps the renderer independent of the game's rules.
function Game:board()
    local tiles = {}
    for cell = 1, self.width * self.height do
        if self.walls[cell] then
            tiles[cell] = "#"
        elseif self.player == cell then
            tiles[cell] = self.goals[cell] and "+" or "@"
        elseif self.crates[cell] then
            tiles[cell] = self.goals[cell] and "*" or "$"
        else
            tiles[cell] = self.goals[cell] and "." or " "
        end
    end
    return table.concat(tiles)
end

return Game
