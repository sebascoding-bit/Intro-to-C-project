#include "Terminal.hpp"

#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <conio.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace hoops {

#ifndef _WIN32
namespace {
struct termios gOrigTermios;
bool gTermiosSaved = false;

int kbhitPosix() {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    struct timeval tv{0, 0};
    return select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0;
}
} // namespace
#endif

Terminal::Terminal() = default;

Terminal::~Terminal() {
    shutdown();
}

void Terminal::init() {
    if (initialized_) {
        return;
    }

#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD mode = 0;
        if (GetConsoleMode(hOut, &mode)) {
            origOutMode_ = mode;
            mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, mode);
        }
    }
    origCodePage_ = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
#else
    if (tcgetattr(STDIN_FILENO, &gOrigTermios) == 0) {
        gTermiosSaved = true;
        struct termios raw = gOrigTermios;
        raw.c_lflag &= static_cast<unsigned int>(~(ICANON | ECHO));
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
#endif

    // Hide cursor and clear screen
    std::cout << "\x1b[?25l\x1b[2J\x1b[H" << std::flush;
    initialized_ = true;
}

void Terminal::shutdown() {
    if (!initialized_) {
        return;
    }

    drainInput();
    // Reset attributes, show cursor, move below frame
    std::cout << "\x1b[0m\x1b[?25h\n" << std::flush;

#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE && origOutMode_ != 0) {
        SetConsoleMode(hOut, origOutMode_);
    }
    if (origCodePage_ != 0) {
        SetConsoleOutputCP(origCodePage_);
    }
#else
    if (gTermiosSaved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &gOrigTermios);
        gTermiosSaved = false;
    }
#endif

    initialized_ = false;
}

void Terminal::clearScreen() {
    std::cout << "\x1b[2J\x1b[H" << std::flush;
}

void Terminal::presentFrame(const std::string& frame) {
    std::cout << "\x1b[H" << frame << std::flush;
}

void Terminal::drainInput() {
#ifdef _WIN32
    while (_kbhit()) {
        (void)_getch();
    }
#else
    char ch = 0;
    while (kbhitPosix()) {
        if (read(STDIN_FILENO, &ch, 1) <= 0) {
            break;
        }
    }
#endif
}

MenuKey Terminal::pollMenuKey() {
#ifdef _WIN32
    if (!_kbhit()) {
        return MenuKey::None;
    }
    int ch = _getch();
    if (ch == 0 || ch == 224) {
        int ext = _getch();
        switch (ext) {
            case 72: return MenuKey::Up;
            case 80: return MenuKey::Down;
            case 75: return MenuKey::Left;
            case 77: return MenuKey::Right;
            default: return MenuKey::None;
        }
    }
    switch (ch) {
        case 'w':
        case 'W': return MenuKey::Up;
        case 's':
        case 'S': return MenuKey::Down;
        case 'a':
        case 'A': return MenuKey::Left;
        case 'd':
        case 'D': return MenuKey::Right;
        case '\r':
        case '\n':
        case ' ': return MenuKey::Select;
        case 27: return MenuKey::Back;
        case 'q':
        case 'Q': return MenuKey::Quit;
        default: return MenuKey::None;
    }
#else
    if (!kbhitPosix()) {
        return MenuKey::None;
    }
    char ch = 0;
    if (read(STDIN_FILENO, &ch, 1) <= 0) {
        return MenuKey::None;
    }
    if (ch == '\x1b') {
        if (!kbhitPosix()) {
            return MenuKey::Back;
        }
        char seq[2]{0, 0};
        if (read(STDIN_FILENO, &seq[0], 1) > 0 && seq[0] == '[') {
            if (read(STDIN_FILENO, &seq[1], 1) > 0) {
                switch (seq[1]) {
                    case 'A': return MenuKey::Up;
                    case 'B': return MenuKey::Down;
                    case 'D': return MenuKey::Left;
                    case 'C': return MenuKey::Right;
                    default: break;
                }
            }
        }
        return MenuKey::None;
    }
    switch (ch) {
        case 'w':
        case 'W': return MenuKey::Up;
        case 's':
        case 'S': return MenuKey::Down;
        case 'a':
        case 'A': return MenuKey::Left;
        case 'd':
        case 'D': return MenuKey::Right;
        case '\r':
        case '\n':
        case ' ': return MenuKey::Select;
        case 'q':
        case 'Q': return MenuKey::Quit;
        default: return MenuKey::None;
    }
#endif
}

InputState Terminal::pollGameInput(bool allowArrowsForP1) {
    InputState state;

#ifdef _WIN32
    auto down = [](int vk) -> bool {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    };

    state.p1Left = down('A');
    state.p1Right = down('D');
    state.p1Jump = down('W');
    state.p1Shoot = down(VK_SPACE);
    state.p1Steal = down('E') || down('S');

    if (allowArrowsForP1) {
        state.p1Left = state.p1Left || down(VK_LEFT);
        state.p1Right = state.p1Right || down(VK_RIGHT);
        state.p1Jump = state.p1Jump || down(VK_UP);
        state.p1Steal = state.p1Steal || down(VK_DOWN);
    } else {
        state.p2Left = down(VK_LEFT) || down('J');
        state.p2Right = down(VK_RIGHT) || down('L');
        state.p2Jump = down(VK_UP) || down('I');
        state.p2Shoot = down(VK_RETURN) || down('K');
        state.p2Steal = down(VK_DOWN) || down('U') || down('O');
    }

    state.pause = down('P') || down(VK_ESCAPE);
    state.quit = down('Q');

    // Keep stdin buffer empty so typed characters don't leak to shell on exit
    drainInput();
#else
    // POSIX non-blocking single-char poll
    while (kbhitPosix()) {
        char ch = 0;
        if (read(STDIN_FILENO, &ch, 1) <= 0) {
            break;
        }
        if (ch == '\x1b') {
            if (!kbhitPosix()) {
                state.pause = true;
                continue;
            }
            char seq[2]{0, 0};
            if (read(STDIN_FILENO, &seq[0], 1) > 0 && seq[0] == '[') {
                if (read(STDIN_FILENO, &seq[1], 1) > 0) {
                    if (allowArrowsForP1) {
                        if (seq[1] == 'D') state.p1Left = true;
                        if (seq[1] == 'C') state.p1Right = true;
                        if (seq[1] == 'A') state.p1Jump = true;
                        if (seq[1] == 'B') state.p1Steal = true;
                    } else {
                        if (seq[1] == 'D') state.p2Left = true;
                        if (seq[1] == 'C') state.p2Right = true;
                        if (seq[1] == 'A') state.p2Jump = true;
                        if (seq[1] == 'B') state.p2Steal = true;
                    }
                }
            }
            continue;
        }
        switch (ch) {
            case 'a': case 'A': state.p1Left = true; break;
            case 'd': case 'D': state.p1Right = true; break;
            case 'w': case 'W': state.p1Jump = true; break;
            case ' ': state.p1Shoot = true; break;
            case 'e': case 'E': case 's': case 'S': state.p1Steal = true; break;
            case 'j': case 'J': state.p2Left = true; break;
            case 'l': case 'L': state.p2Right = true; break;
            case 'i': case 'I': state.p2Jump = true; break;
            case '\r': case '\n': case 'k': case 'K': state.p2Shoot = true; break;
            case 'u': case 'U': case 'o': case 'O': state.p2Steal = true; break;
            case 'p': case 'P': state.pause = true; break;
            case 'q': case 'Q': state.quit = true; break;
            default: break;
        }
    }
#endif

    return state;
}

} // namespace hoops
