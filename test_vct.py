import gomoku_core

def print_board(board):
    for row in board:
        print(" ".join(map(str, row)))

# VCT Test Case 1
# Black to move and win. Expected winning move is (7, 7)
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . O . . . . . . . .
# . . . . . X . X . . . . . . .
# . . . . . . X . . . . . . . .
# . . . . . O . . O . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .
# . . . . . . . . . . . . . . .

# Player: NONE = 0, BLACK = 1, WHITE = 2
test_board = [
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 2, 0, 0, 2, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
]

game = gomoku_core.GomokuGame()
game.set_board(test_board, "black")

print("Board set for VCT test. Black to move.")
print_board(game.get_board())

print("\nTriggering AI move...")
game.trigger_ai_move()

last_move = game.get_last_move()
print(f"\nAI moved to: ({last_move.point.row}, {last_move.point.col})")

if last_move.point.row == 7 and last_move.point.col == 7:
    print("SUCCESS: AI found the correct VCT winning move.")
else:
    print("FAILURE: AI did not find the correct VCT winning move.")
