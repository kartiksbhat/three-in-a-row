#include "board.hpp"

#include <cctype>
#include <iostream>
#include <stdexcept>

Board empty_board() {
    Board board;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) board.cells[row][col] = ' ';
    return board;
}

char mark_at(const Board& board, int cell) { return board.cells[(cell - 1) / 3][(cell - 1) % 3]; }

void place(Board& board, int cell, char mark) { board.cells[(cell - 1) / 3][(cell - 1) % 3] = mark; }

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string draw(const Board& board) {
    std::string text;
    for (int row = 0; row < 3; ++row) {
        text += "  ";
        for (int col = 0; col < 3; ++col) {
            char mark = board.cells[row][col];
            int cell = row * 3 + col + 1;
            char shown = (mark == ' ') ? static_cast<char>('0' + cell) : mark;
            text += ' ';
            text += shown;
            if (col < 2) text += " |";
            else text += '\n';
        }
        if (row < 2) text += "  ---+---+---\n";
    }
    return text;
}

std::optional<int> read_move(std::istream& in, std::ostream& out, const Board& board, char player) {
    for (;;) {
        out << player << ", choose a cell (1-9): ";
        std::string line;
        if (!std::getline(in, line)) return std::nullopt;
        line = trim(line);
        if (line.empty()) {
            out << "Type a cell number from 1 to 9.\n";
            continue;
        }
        if (line.size() != 1 || line[0] < '1' || line[0] > '9') {
            out << line << " is not a cell: type a number from 1 to 9.\n";
            continue;
        }
        int cell = line[0] - '0';
        if (mark_at(board, cell) != ' ') {
            out << "Cell " << cell << " is taken: choose an empty one.\n";
            continue;
        }
        return cell;
    }
}

char winner(const Board& board) {
    const auto& c = board.cells;
    for (int i = 0; i < 3; ++i) {
        if (c[i][0] != ' ' && c[i][0] == c[i][1] && c[i][1] == c[i][2]) return c[i][0];
        if (c[0][i] != ' ' && c[0][i] == c[1][i] && c[1][i] == c[2][i]) return c[0][i];
    }
    if (c[0][0] != ' ' && c[0][0] == c[1][1] && c[1][1] == c[2][2]) return c[0][0];
    if (c[0][2] != ' ' && c[0][2] == c[1][1] && c[1][1] == c[2][0]) return c[0][2];
    return ' ';
}

Status status(const Board& board) {
    char w = winner(board);
    if (w == 'X') return Status::XWins;
    if (w == 'O') return Status::OWins;
    for (int cell = 1; cell <= 9; ++cell) {
        if (mark_at(board, cell) == ' ') return Status::Playing;
    }
    return Status::Draw;
}

int run(std::istream& in, std::ostream& out) {
    out << WELCOME;
    int x_wins = 0, o_wins = 0, draws = 0;
    char first = 'X';

    for (int game = 1;; ++game) {
        if (game > 1) {
            out << '\n' << first << " goes first this time.\n";
        }

        Board board = empty_board();
        out << draw(board);
        char player = first;
        Status now = Status::Playing;

        while (now == Status::Playing) {
            std::optional<int> move = read_move(in, out, board, player);
            if (!move) {
                out << "\nGoodbye.\n";
                return 0;
            }
            place(board, *move, player);
            out << draw(board);
            now = status(board);
            player = (player == 'X') ? 'O' : 'X';
        }

        if (now == Status::XWins) {
            ++x_wins;
            out << "X wins!\n";
        } else if (now == Status::OWins) {
            ++o_wins;
            out << "O wins!\n";
        } else {
            ++draws;
            out << "It is a draw.\n";
        }
        out << "Score: X " << x_wins << ", O " << o_wins << ", draws " << draws << ".\n";

        bool play_again = false;
        for (;;) {
            out << "Play again? (y/n): ";
            std::string line;
            if (!std::getline(in, line)) {
                out << "\nGoodbye.\n";
                return 0;
            }
            std::string ans = lower(trim(line));
            if (ans == "y" || ans == "yes") {
                play_again = true;
                break;
            }
            if (ans == "n" || ans == "no") {
                play_again = false;
                break;
            }
            out << "Type y or n.\n";
        }

        if (!play_again) break;
        first = (first == 'X') ? 'O' : 'X';
    }

    out << "Goodbye.\n";
    return 0;
}