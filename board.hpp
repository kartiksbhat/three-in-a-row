// board.hpp: what Three in a Row can do. board.cpp holds the code, main.cpp starts the program, and
// check.cpp tests it. The guide explains every TODO step by step.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>

// The board: a 3 by 3 array of characters, ' ' for an empty cell, 'X' or 'O'. cells[row][column], both
// counted from 0. Players name a cell by its number, 1 to 9, as on a phone's keypad:
//    1 | 2 | 3
//    4 | 5 | 6
//    7 | 8 | 9
struct Board {
    char cells[3][3];
};

// How a game stands after a move.
enum class Status { Playing, XWins, OWins, Draw };

// The welcome, exactly as the game prints it. (inline lets a header define it once for every file.)
inline const std::string WELCOME =
    "Three in a Row: X and O take turns. Three marks in a line wins:\n"
    "across, down or corner to corner. Choose a cell by its number.\n";

// Done: a board with every cell empty.
Board empty_board();

// Done: the mark in cell 1 to 9, and putting a mark there. Cell 5 is cells[1][1].
char mark_at(const Board& board, int cell);
void place(Board& board, int cell, char mark);

// Done: text without the spaces and tabs at either end, and text in small letters.
std::string trim(const std::string& text);
std::string lower(std::string text);

// TODO 1: the board as five lines of text, each starting with two spaces; empty cells show their number.
std::string draw(const Board& board);

// TODO 2: ask player for a cell until the answer is the number of an empty cell; std::nullopt when the
// typing ends.
std::optional<int> read_move(std::istream& in, std::ostream& out, const Board& board, char player);

// TODO 3: 'X' or 'O' when that mark fills a row, a column or a diagonal; ' ' when nobody has.
char winner(const Board& board);

// TODO 4: XWins, OWins, Draw (every cell full, no winner) or Playing.
Status status(const Board& board);

// TODO 5: the games: turns, the result and the score, and Play again? Returns 0.
int run(std::istream& in, std::ostream& out);
