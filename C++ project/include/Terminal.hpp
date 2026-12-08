#pragma once

#include <string>

namespace hoops {

enum class MenuKey {
    None,
    Up,
    Down,
    Left,
    Right,
    Select,
    Back,
    Quit
};

struct InputState {
    // Player 1 (WASD + Space / E)
    bool p1Left = false;
    bool p1Right = false;
    bool p1Jump = false;
    bool p1Shoot = false;
    bool p1Steal = false;

    // Player 2 (Arrows or J/L/I + Enter or K/U)
    bool p2Left = false;
    bool p2Right = false;
    bool p2Jump = false;
    bool p2Shoot = false;
    bool p2Steal = false;

    // Global
    bool pause = false;
    bool quit = false;
};

class Terminal {
public:
    Terminal();
    ~Terminal();

    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    void init();
    void shutdown();

    void clearScreen();
    void presentFrame(const std::string& frame);

    MenuKey pollMenuKey();
    InputState pollGameInput(bool allowArrowsForP1);
    void drainInput();

private:
    bool initialized_ = false;
#ifdef _WIN32
    unsigned long origOutMode_ = 0;
    unsigned int origCodePage_ = 0;
#endif
};

} // namespace hoops
