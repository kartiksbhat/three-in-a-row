// check.cpp: checks your code the way a reviewer would.
//
// Build it and run it in this folder (on Windows, type .\check instead of ./check):
//
//     g++ -std=c++17 -Wall -o check check.cpp board.cpp
//     ./check
//
// Each line says PASS or FAIL, and a FAIL line says what came back instead. Build check again after every
// change: it holds a copy of your code from the moment it was built. The checks type into your functions
// and read what they print, and checks that save files use temporary files, so your own files stay as they
// are. You do not need to change this file.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <io.h>
#include <atomic>
#include <chrono>
#include <thread>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "board.hpp"
#include <algorithm>

namespace kitcheck {

constexpr int kSeconds = 10;                      // the most time one check may take
constexpr std::size_t kMaxOutput = 200000;        // the most a check lets your code print

// ---------------------------------------------------------------- what a check can report
struct Failed : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct TooMuchOutput : std::runtime_error {
    TooMuchOutput() : std::runtime_error("") {}
};
struct TypingUsedUp : std::runtime_error {
    TypingUsedUp() : std::runtime_error("") {}
};
struct ReadKeyboard : std::runtime_error {
    ReadKeyboard() : std::runtime_error("") {}
};

void expect(bool ok, const std::string& message) {
    if (!ok) throw Failed(message);
}

// ---------------------------------------------------------------- how values look in a FAIL line
std::string show(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
}
std::string show(const char* text) { return show(std::string(text)); }
std::string show(char c) { return std::string("'") + c + "'"; }
std::string show(bool b) { return b ? "true" : "false"; }
std::string show(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    std::ostringstream s;
    s << std::setprecision(12) << x;
    return s.str();
}
template <class T>
std::enable_if_t<std::is_integral_v<T>, std::string> show(T value) { return std::to_string(value); }
template <class T>
std::string show(const std::optional<T>& value) { return value ? show(*value) : "nothing (std::nullopt)"; }
template <class T>
std::string show(const std::vector<T>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? ", " : "") + show(values[i]);
    return out + "}";
}

// ---------------------------------------------------------------- text helpers
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// The last few lines of a screen, to show in a FAIL line.
std::string tail(const std::string& screen, std::size_t n = 6) {
    std::vector<std::string> lines = lines_of(screen);
    while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) lines.pop_back();
    if (lines.empty()) return "\n| (nothing was printed)";
    std::string out;
    for (std::size_t i = lines.size() > n ? lines.size() - n : 0; i < lines.size(); ++i) {
        std::string line = lines[i].size() > 88 ? lines[i].substr(0, 85) + "..." : lines[i];
        out += "\n| " + line;
    }
    return out;
}

bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

// ---------------------------------------------------------------- files
std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Failed("could not open " + path + ": run check in the starter folder (the one with check.cpp)");
    std::ostringstream text;
    text << file.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void write_file(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

// A file in this folder for one check, deleted when the check ends. .gitignore keeps check-temp-* out of git.
struct TempFile {
    std::string path;
    explicit TempFile(const std::string& name, const std::string& text = "") : path("check-temp-" + name) {
        std::remove(path.c_str());
        if (!text.empty()) write_file(path, text);
    }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

// ---------------------------------------------------------------- a pretend keyboard and screen
// Screen collects what your code prints. It stops a check that prints far too much (a loop that never ends).
class Screen : public std::streambuf {
public:
    std::string text;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (text.size() >= kMaxOutput) throw TooMuchOutput();
        text.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        if (text.size() + static_cast<std::size_t>(n) > kMaxOutput) throw TooMuchOutput();
        text.append(s, static_cast<std::size_t>(n));
        return n;
    }
};

// Keys hands your code one typed line at a time, like a person pressing Enter, and shows each line on the
// screen when your code reads it. After the last line it says "end of input", the way Ctrl+Z or Ctrl+D does.
class Keys : public std::streambuf {
public:
    Keys(std::vector<std::string> lines, Screen* echo) : lines_(std::move(lines)), echo_(echo) {}

protected:
    int_type underflow() override {
        if (gptr() < egptr()) return traits_type::to_int_type(*gptr());
        if (next_ >= lines_.size()) {
            if (++reads_after_end_ > 200) throw TypingUsedUp();
            return traits_type::eof();
        }
        line_ = lines_[next_++] + "\n";
        if (echo_) echo_->text += line_;
        setg(&line_[0], &line_[0], &line_[0] + line_.size());
        return traits_type::to_int_type(*gptr());
    }

private:
    std::vector<std::string> lines_;
    Screen* echo_;
    std::size_t next_ = 0;
    int reads_after_end_ = 0;
    std::string line_;
};

// A session: in is the keyboard (the lines you give), out is the screen. screen() is everything shown,
// typed lines included, as a terminal would show it.
struct Session {
    Screen shown;
    Keys keys;
    std::istream in;
    std::ostream out;
    explicit Session(std::vector<std::string> typed = {})
        : keys(std::move(typed), &shown), in(&keys), out(&shown) {
        in.exceptions(std::ios::badbit);
        out.exceptions(std::ios::badbit);
    }
    const std::string& screen() const { return shown.text; }
};

// Stands in for std::cin during a check: the checks type through the in stream your functions receive.
class NoKeyboard : public std::streambuf {
protected:
    int_type underflow() override { throw ReadKeyboard(); }
};

// ---------------------------------------------------------------- the list of checks
struct Check {
    std::string name;
    void (*fn)();
};

std::vector<Check>& all_checks() {
    static std::vector<Check> list;
    return list;
}

bool add(const char* name, void (*fn)()) {
    all_checks().push_back({name, fn});
    return true;
}

#define KIT_JOIN2(a, b) a##b
#define KIT_JOIN(a, b) KIT_JOIN2(a, b)
#define CHECK(name)                                                                                    \
    static void KIT_JOIN(kit_check_, __LINE__)();                                                     \
    [[maybe_unused]] static const bool KIT_JOIN(kit_added_, __LINE__) =                               \
        add(name, KIT_JOIN(kit_check_, __LINE__));                                                     \
    static void KIT_JOIN(kit_check_, __LINE__)()

// ---------------------------------------------------------------- the checks for this task
// A board from nine characters, row by row: "X O  O  X" is X in cells 1 and 9, O in 3 and 6.
Board board_of(const std::string& nine) {
    Board b = empty_board();
    for (int cell = 1; cell <= 9; ++cell) place(b, cell, nine[cell - 1]);
    return b;
}

std::string status_name(Status s) {
    switch (s) {
    case Status::Playing: return "Status::Playing";
    case Status::XWins: return "Status::XWins";
    case Status::OWins: return "Status::OWins";
    case Status::Draw: return "Status::Draw";
    }
    return "an unknown Status";
}

// Text line by line, each line after "| ", for a FAIL message.
std::string as_shown(const std::string& text) {
    std::string shown;
    for (const std::string& line : lines_of(text)) shown += "\n| " + line;
    return shown;
}

CHECK("empty_board and place: cell 5 is the middle, cell 7 the bottom left") {
    Board b = empty_board();
    place(b, 5, 'X');
    place(b, 7, 'O');
    expect(b.cells[1][1] == 'X' && b.cells[2][0] == 'O' && mark_at(b, 5) == 'X' && mark_at(b, 1) == ' ',
           "place(b, 5, 'X') should set cells[1][1] and place(b, 7, 'O') cells[2][0]");
}

CHECK("draw shows an empty board with the cell numbers") {
    std::string want = "   1 | 2 | 3\n  ---+---+---\n   4 | 5 | 6\n  ---+---+---\n   7 | 8 | 9\n";
    std::string got = draw(empty_board());
    expect(got == want, "draw(empty_board()) should give" + as_shown(want) + "\nIt gave" + as_shown(got));
}

CHECK("draw shows the marks, and the numbers of the empty cells") {
    std::string want = "   X | 2 | O\n  ---+---+---\n   4 | 5 | O\n  ---+---+---\n   7 | 8 | X\n";
    std::string got = draw(board_of("X O  O  X"));
    expect(got == want, "with X in cells 1 and 9 and O in 3 and 6, draw should give" + as_shown(want) +
                            "\nIt gave" + as_shown(got));
}

CHECK("read_move takes 5, and 9 with spaces around it, after the player's prompt") {
    Session a({"5"});
    std::optional<int> got = read_move(a.in, a.out, empty_board(), 'X');
    expect(got == 5, "typing 5 gave " + show(got) + ", expected 5");
    expect(contains(a.screen(), "X, choose a cell (1-9): "), "the prompt should be \"X, choose a cell (1-9): \"");
    Session b({"  9 "});
    got = read_move(b.in, b.out, empty_board(), 'O');
    expect(got == 9, "typing \"  9 \" gave " + show(got) + ", expected 9");
    expect(contains(b.screen(), "O, choose a cell (1-9): "), "for player O the prompt should start \"O, \"");
}

CHECK("read_move asks again after ten, 0, 10, 5 5 and a blank line, and says why") {
    Session s({"ten", "0", "10", "5 5", "", "3"});
    std::optional<int> got = read_move(s.in, s.out, empty_board(), 'X');
    expect(got == 3, "after five mistakes, 3 should come back; it gave " + show(got));
    for (const char* text : {"ten is not a cell", "0 is not a cell", "10 is not a cell", "5 5 is not a cell",
                             "Type a cell number from 1 to 9."})
        expect(contains(s.screen(), text), "the screen should say " + show(text) + ". It shows:" +
                                               tail(s.screen(), 12));
}

CHECK("read_move asks again for a cell that is taken") {
    Session s({"5", "1", "4"});
    std::optional<int> got = read_move(s.in, s.out, board_of("X   O    "), 'X');
    expect(got == 4, "cells 1 and 5 are taken, so 4 should come back; it gave " + show(got));
    expect(contains(s.screen(), "Cell 5 is taken") && contains(s.screen(), "Cell 1 is taken"),
           "the screen should say \"Cell 5 is taken\" and \"Cell 1 is taken\". It shows:" + tail(s.screen(), 8));
}

CHECK("read_move gives std::nullopt when the typing ends") {
    Session none;
    expect(!read_move(none.in, none.out, empty_board(), 'X'), "with nothing typed, expected std::nullopt");
    Session mistakes({"ten", "5"});
    std::optional<int> got = read_move(mistakes.in, mistakes.out, board_of("    O    "), 'X');
    expect(!got, "after ten and 5 (taken) the typing ends; read_move gave " + show(got) + ", expected std::nullopt");
}

CHECK("winner finds X and O on every row, every column and both diagonals") {
    const char* const lines[] = {"###      ", "   ###   ", "      ###", "#  #  #  ", " #  #  # ", "  #  #  #",
                                 "#   #   #", "  # # #  "};
    for (char mark : {'X', 'O'}) {
        char other = mark == 'X' ? 'O' : 'X';
        for (const char* line : lines) {
            std::string nine = line;
            for (char& c : nine) c = c == '#' ? mark : ' ';
            for (int i : {1, 3, 7})                       // up to two of the other mark, off the line
                if (nine[i] == ' ' && std::count(nine.begin(), nine.end(), other) < 2) nine[i] = other;
            char got = winner(board_of(nine));
            expect(got == mark, "on the board " + show(nine) + " (row by row) " + show(mark) + " has a line; winner "
                                "gave " + show(got));
        }
    }
}

CHECK("winner gives ' ' when nobody has a line: empty, two in a row, a full board") {
    for (const char* nine : {"         ", "XX O O   ", "XOXXOOOXX", "OXOOXXXOO"}) {
        char got = winner(board_of(nine));
        expect(got == ' ', "on the board " + show(nine) + " (row by row) nobody has a line; winner gave " +
                               show(got));
    }
}

CHECK("status gives Playing, XWins, OWins and Draw") {
    const std::pair<const char*, Status> cases[] = {
        {"         ", Status::Playing}, {"XO  X    ", Status::Playing}, {"XXXOO    ", Status::XWins},
        {"XX OOOX  ", Status::OWins},   {"XOXXOOOXX", Status::Draw},    {"XOXOXOOXX", Status::XWins}};
    for (const auto& [nine, want] : cases) {
        Status got = status(board_of(nine));
        expect(got == want, "status of the board " + show(nine) + " (row by row) gave " + status_name(got) +
                                ", expected " + status_name(want) +
                                (want == Status::XWins ? std::string(" (a full board with a line is a win)") : ""));
    }
}

CHECK("run: X wins along a diagonal, then n says Goodbye") {
    Session s({"1", "2", "5", "3", "9", "n"});
    int code = run(s.in, s.out);
    const std::string& screen = s.screen();
    expect(contains(screen, WELCOME), "run() should print WELCOME first");
    for (const char* text : {"X wins!", "Score: X 1, O 0, draws 0.", "Play again? (y/n): ", "Goodbye."})
        expect(contains(screen, text), "X took 1, 5 and 9, so the screen should show " + show(text) + ". It shows:" +
                                           tail(screen, 8));
    expect(contains(screen, draw(board_of("XOO X   X"))), "the final board should be drawn. The screen:" +
                                                               tail(screen, 10));
    expect(code == 0, "run() returned " + show(code) + "; it should return 0");
}

CHECK("run: the players take turns, X first") {
    Session s({"1", "2", "3"});
    run(s.in, s.out);
    const std::string& screen = s.screen();
    std::size_t a = screen.find("X, choose"), b = screen.find("O, choose", a == std::string::npos ? 0 : a),
                c = screen.find("X, choose", b == std::string::npos ? 0 : b + 1),
                d = screen.find("O, choose", c == std::string::npos ? 0 : c + 1);
    expect(a != std::string::npos && b != std::string::npos && c != std::string::npos && d != std::string::npos &&
               a < b && b < c && c < d,
           "the prompts should go X, O, X, O. The screen:" + tail(screen, 12));
}

CHECK("run: after a taken cell, the same player chooses again") {
    Session s({"5", "5", "1"});
    run(s.in, s.out);
    const std::string& screen = s.screen();
    std::size_t taken = screen.find("Cell 5 is taken");
    expect(taken != std::string::npos, "O typing 5 after X took it should give \"Cell 5 is taken\". The screen:" +
                                           tail(screen, 8));
    if (taken != std::string::npos) {
        std::string after = screen.substr(taken);
        std::size_t o = after.find("O, choose"), x = after.find("X, choose");
        expect(o != std::string::npos && (x == std::string::npos || o < x),
               "after \"Cell 5 is taken\", O should be asked again. The screen:" + tail(screen, 8));
    }
}

CHECK("run: a full board with no line is a draw") {
    Session s({"1", "2", "3", "5", "4", "6", "8", "7", "9", "n"});
    run(s.in, s.out);
    expect(contains(s.screen(), "It is a draw.") && contains(s.screen(), "Score: X 0, O 0, draws 1."),
           "X 1 3 4 8 9 and O 2 5 6 7 fill the board with no line: the screen should say \"It is a draw.\" and "
           "\"Score: X 0, O 0, draws 1.\" It shows:" + tail(s.screen(), 8));
}

CHECK("run: game 2 starts with O, and the score adds up") {
    Session s({"1", "2", "5", "3", "9", "y", "1", "2", "5", "3", "9", "n"});
    run(s.in, s.out);
    const std::string& screen = s.screen();
    expect(contains(screen, "O goes first this time."), "before game 2 the screen should say \"O goes first this "
                                                        "time.\" It shows:" + tail(screen, 12));
    expect(contains(screen, "O wins!") && contains(screen, "Score: X 1, O 1, draws 0."),
           "in game 2, O takes 1, 5 and 9: the screen should show \"O wins!\" and \"Score: X 1, O 1, draws 0.\" It "
           "shows:" + tail(screen, 8));
}

CHECK("run: Play again? asks until it gets y, yes, n or no, in any capitals") {
    Session s({"1", "2", "5", "3", "9", "maybe", "", "NO"});
    int code = run(s.in, s.out);
    expect(count(s.screen(), "Type y or n.") == 2 && contains(s.screen(), "Goodbye.") && code == 0,
           "maybe and a blank line should each get \"Type y or n.\", then NO should say Goodbye. The screen:" +
               tail(s.screen(), 8));
}

CHECK("run: when the typing ends, it says Goodbye and returns 0") {
    Session mid({"5", "1"});
    int code = run(mid.in, mid.out);
    expect(code == 0 && contains(mid.screen(), "Goodbye."),
           "when the typing ends in the middle of a game, run() should say Goodbye and return 0; it returned " +
               show(code) + ". The screen:" + tail(mid.screen(), 4));
    Session end({"1", "2", "5", "3", "9"});
    code = run(end.in, end.out);
    expect(code == 0 && contains(end.screen(), "Goodbye."),
           "when the typing ends at Play again?, run() should say Goodbye and return 0. The screen:" +
               tail(end.screen(), 4));
}

// ---------------------------------------------------------------- running them
const char* running = nullptr;        // the check that is running now
std::size_t running_no = 0;
bool on_terminal = false;

const char* const kCrashMemory =
    "your code crashed the program: it used memory it does not own. Usual causes: an index past\n"
    "        the end of an array or vector, a pointer to nothing (nullptr), an object already deleted,\n"
    "        or a function that keeps calling itself.";
const char* const kCrashDivide =
    "your code crashed the program: a whole number was divided by zero. Check the number before\n"
    "        you divide with / or %.";
const char* const kCrashStack =
    "your code crashed the program: the stack ran out, which usually means a function keeps calling\n"
    "        itself and never reaches the case that stops it.";
const char* const kCrashAbort =
    "your code stopped the program (abort). Read any message printed just above. Usual causes: * or\n"
    "        .value() on an empty std::optional, an index past the end of a vector, an exception thrown\n"
    "        out of a destructor, or memory deleted twice.";
const char* const kCrashOther = "your code crashed the program.";
const char* const kTooSlow =
    "still running after 10 seconds: look for a loop that never ends. A stream that failed (for\n"
    "        example after letters where a number was expected) and was never cleared is the usual cause.";

void raw_write(const char* text) {    // safe to use while the program is crashing
#if defined(_WIN32)
    int ignored = _write(1, text, static_cast<unsigned>(std::strlen(text)));
#else
    ssize_t ignored = ::write(1, text, std::strlen(text));
#endif
    (void)ignored;
}

[[noreturn]] void stop(const char* why) {
    raw_write(on_terminal ? "\r  FAIL  " : "  FAIL  ");
    raw_write(running ? running : "(between two checks)");
    raw_write("\n        ");
    raw_write(why);
    char line[160];
    std::snprintf(line, sizeof line, "\n\nThe checks stopped at check %u of %u. Fix this one, then build check "
                  "and run it again.\n", static_cast<unsigned>(running_no),
                  static_cast<unsigned>(all_checks().size()));
    raw_write(line);
    std::_Exit(1);
}

extern "C" void kit_on_signal(int sig) {
    if (sig == SIGABRT) stop(kCrashAbort);
    if (sig == SIGFPE) stop(kCrashDivide);
    if (sig == SIGSEGV) stop(kCrashMemory);
#if !defined(_WIN32)
    if (sig == SIGBUS) stop(kCrashMemory);
    if (sig == SIGALRM) stop(kTooSlow);
#endif
    stop(kCrashOther);
}

#if defined(_WIN32)
// Windows reports a crash as an exception code, not a signal. The first field of EXCEPTION_POINTERS
// points to an EXCEPTION_RECORD, whose first field is that code.
}  // namespace kitcheck
struct _EXCEPTION_POINTERS;
typedef long(__stdcall* KitCrashFilter)(struct _EXCEPTION_POINTERS*);
extern "C" __declspec(dllimport) KitCrashFilter __stdcall SetUnhandledExceptionFilter(KitCrashFilter);
namespace kitcheck {

long __stdcall on_crash(struct _EXCEPTION_POINTERS* info) {
    unsigned long code = **reinterpret_cast<unsigned long**>(info);
    if (code == 0xC0000005UL) stop(kCrashMemory);   // access violation
    if (code == 0xC0000094UL) stop(kCrashDivide);   // integer divide by zero
    if (code == 0xC00000FDUL) stop(kCrashStack);    // stack overflow
    stop(kCrashOther);
}

std::atomic<long long> deadline{0};   // milliseconds on the steady clock; 0 while no check runs

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void watch_for_crashes() {
    SetUnhandledExceptionFilter(on_crash);
    std::signal(SIGABRT, kit_on_signal);
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            long long at = deadline.load();
            if (at && now_ms() > at) stop(kTooSlow);
        }
    }).detach();
}
void arm() { deadline = now_ms() + kSeconds * 1000LL; }
void disarm() { deadline = 0; }
#else
void watch_for_crashes() {
    static char spare_stack[1 << 16];     // the crash report needs a stack even when the stack ran out
    stack_t spare;
    std::memset(&spare, 0, sizeof spare);
    spare.ss_sp = spare_stack;
    spare.ss_size = sizeof spare_stack;
    sigaltstack(&spare, nullptr);
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_handler = kit_on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGABRT, SIGALRM}) sigaction(sig, &action, nullptr);
}
void arm() { alarm(kSeconds); }
void disarm() { alarm(0); }
#endif

std::string kind_of(const std::exception& e) {
    if (dynamic_cast<const std::invalid_argument*>(&e)) return "std::invalid_argument";
    if (dynamic_cast<const std::out_of_range*>(&e)) return "std::out_of_range";
    if (dynamic_cast<const std::length_error*>(&e)) return "std::length_error";
    if (dynamic_cast<const std::domain_error*>(&e)) return "std::domain_error";
    if (dynamic_cast<const std::logic_error*>(&e)) return "std::logic_error";
    if (dynamic_cast<const std::overflow_error*>(&e)) return "std::overflow_error";
    if (dynamic_cast<const std::range_error*>(&e)) return "std::range_error";
    if (dynamic_cast<const std::ios_base::failure*>(&e)) return "std::ios_base::failure";
    if (dynamic_cast<const std::runtime_error*>(&e)) return "std::runtime_error";
    if (dynamic_cast<const std::bad_alloc*>(&e)) return "std::bad_alloc";
    if (dynamic_cast<const std::bad_cast*>(&e)) return "std::bad_cast";
    return "an exception";
}

std::string explain_current() {
    try {
        throw;
    } catch (const Failed& e) {
        return e.what();
    } catch (const TooMuchOutput&) {
        return "your code printed more than 200,000 characters, so a loop probably never ends. A stream that "
               "failed (for example after letters where a number was expected) and was never cleared is the "
               "usual cause.";
    } catch (const TypingUsedUp&) {
        return "your code kept reading after the typing ran out. When reading fails at the end of input, leave "
               "the loop.";
    } catch (const ReadKeyboard&) {
        return "your code read from std::cin. Read from the in stream your function receives, so the checks "
               "(and anything else) can type into it.";
    } catch (const std::logic_error& e) {
        std::string what = e.what();
        if (what.rfind("TODO ", 0) == 0) return "not written yet: " + what;
        return "your code threw " + kind_of(e) + ": " + what;
    } catch (const std::bad_optional_access&) {
        return "your code threw std::bad_optional_access: it used .value() on an empty std::optional.";
    } catch (const std::exception& e) {
        return "your code threw " + kind_of(e) + ": " + e.what();
    } catch (...) {
        return "your code threw something that is not a std::exception.";
    }
}

// Lines of at most 92 characters, so the report fits a terminal 100 characters wide. Lines that start
// with "| " show your program's screen and stay as they are.
std::string wrap(const std::string& text, std::size_t width = 92) {
    std::string out;
    for (const std::string& line : lines_of(text)) {
        if (!out.empty()) out += "\n";
        if (line.rfind("| ", 0) == 0 || line.size() <= width) {
            out += line;
            continue;
        }
        std::string rest = line;
        while (rest.size() > width) {
            std::size_t cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
            out += rest.substr(0, cut) + "\n";
            rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
        }
        out += rest;
    }
    return out;
}

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

int run_all() {
#if defined(_WIN32)
    on_terminal = _isatty(_fileno(stdout)) != 0;
#else
    on_terminal = isatty(fileno(stdout)) != 0;
#endif
    watch_for_crashes();
    std::streambuf* real_cout = std::cout.rdbuf();
    std::streambuf* real_cerr = std::cerr.rdbuf();
    std::streambuf* real_clog = std::clog.rdbuf();
    std::streambuf* real_cin = std::cin.rdbuf();

    say("Checking your code\n\n");
    std::size_t passed = 0;
    for (const Check& c : all_checks()) {
        running = c.name.c_str();
        ++running_no;
        if (on_terminal) say("  ....  " + c.name);
        Screen stray;
        NoKeyboard no_keys;
        std::cout.rdbuf(&stray);
        std::cerr.rdbuf(&stray);
        std::clog.rdbuf(&stray);
        std::cin.rdbuf(&no_keys);
        std::cin.exceptions(std::ios::badbit);
        std::string problem;
        arm();
        try {
            c.fn();
        } catch (...) {
            problem = explain_current();
            if (problem.empty()) problem = "failed";
        }
        disarm();
        std::cout.rdbuf(real_cout);
        std::cerr.rdbuf(real_cerr);
        std::clog.rdbuf(real_clog);
        std::cin.rdbuf(real_cin);
        std::cin.exceptions(std::ios::goodbit);
        std::cin.clear();
        if (!problem.empty() && !stray.text.empty() && problem.rfind("not written yet", 0) != 0)
            problem += "\n(Your code also printed to std::cout. Print to the out stream your function receives.)";
        std::string line = (on_terminal ? "\r" : "") + std::string(problem.empty() ? "  PASS  " : "  FAIL  ") + c.name;
        if (!problem.empty()) {
            for (const std::string& part : lines_of(wrap(problem))) line += "\n        " + part;
        } else {
            ++passed;
        }
        say(line + "\n");
    }
    running = nullptr;
    say("\n" + std::to_string(passed) + " of " + std::to_string(all_checks().size()) + " checks passed.\n");
    if (passed == all_checks().size())
        say("Your code does everything the checker tests. Now work through the test plan in the guide.\n");
    std::fflush(nullptr);
    std::_Exit(passed == all_checks().size() ? 0 : 1);
}

}  // namespace kitcheck

int main() { return kitcheck::run_all(); }
