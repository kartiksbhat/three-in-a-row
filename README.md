# Three in a Row

A two-player tic-tac-toe game for the command line, in C++: a 3 by 3 character array, a board redrawn after every move, checked moves, win and draw detection, and a running score.

**Built for:** Workora C++ Programming, Task 4 (Tic-Tac-Toe Game)

![The program running in a terminal](screenshot.png)

## What it does

- The board is a 3 by 3 char array; empty cells show their number, 1 to 9
- Moves are checked: a word, 0, 10 or a taken cell gets a message, and the same player tries again
- Finds a win on any row, column or diagonal, and a draw when the board is full
- Keeps the score across games, and swaps who goes first each game
- Ends cleanly on n, or at the end of the input

## Build and run it

You need a C++17 compiler: g++ 9 or newer, clang 10 or newer, or Visual Studio 2019 or newer.

1. Build it: `g++ -std=c++17 -Wall -o three-in-a-row main.cpp board.cpp`
2. Run it: `./three-in-a-row`. Two players share the keyboard; each types the number of a free cell.
3. After each game, y plays again (the other player goes first) and n ends the games.

## How I checked it

- `g++ -std=c++17 -Wall -o check check.cpp board.cpp`, then `./check`, runs the checks that came with the task (17 of 17 passed with no warnings).
  ![Check program output](screenshot-checks.png)
- Built and ran `three-in-a-row` by hand: played a full game where X won across the top row (cells 1, 2, 3), verified the board redrew after every move, checked that the score updated (`X 1, O 0, draws 0.`), and confirmed exiting with `n` prints `Goodbye.`.

## What this project taught me

I learned how to represent a 2D game grid with a `char[3][3]` array inside a struct, map cell numbers 1–9 to row and column indices using division and modulo, and validate line-based user input safely with `std::getline`. The trickiest part was getting the exact spacing right in `draw()` without trailing spaces and checking `winner()` before checking for a draw so a last-move win is detected properly. Next, I would add player names and a simple computer opponent for single-player mode.