// main.cpp: starts Three in a Row. The game itself is run() in board.cpp, which reads from the stream in
// and writes to the stream out: here the keyboard and the screen. The check program passes its own, so it
// can play moves and read what the game prints. You do not need to change this file.
#include <exception>
#include <iostream>

#include "board.hpp"

int main() {
    try {
        return run(std::cin, std::cout);
    } catch (const std::exception& e) {
        std::cerr << "Three in a Row stopped: " << e.what() << '\n';
        return 1;
    }
}
