local game = Game.new(levels)

function game_command(command)
    game:command(command)
end

function game_view()
    return game:board(), game.width, game.height, game.level, #levels, #game.history, game:won()
end
