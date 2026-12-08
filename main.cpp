// Court Kings — Single-File C++17 Terminal Arcade Basketball
//
// Compile (Windows MinGW / Clang / MSVC):
//   g++ -std=c++17 -O2 main.cpp -o hoops.exe
//   clang++ -std=c++17 -O2 main.cpp -o hoops.exe
//   cl /std:c++17 /O2 /EHsc /utf-8 main.cpp /Fe:hoops.exe
//
// Compile (Linux / macOS):
//   g++ -std=c++17 -O2 main.cpp -o hoops
//
// Optional built-in physics & AI self-test:
//   hoops.exe --test

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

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

// ============================================================================
// Core Types & Geometry
// ============================================================================

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
};

enum class GameMode {
    OneVsOneCPU,
    TwoPlayerLocal,
    ThreePointContest
};

enum class Difficulty {
    Rookie,
    AllStar,
    HallOfFame
};

enum class TeamSide {
    Home,
    Away
};

struct BoxScore {
    int points = 0;
    int fgMade = 0;
    int fgAttempts = 0;
    int threeMade = 0;
    int threeAttempts = 0;
    int dunks = 0;
    int rebounds = 0;
    int blocks = 0;
    int steals = 0;
    int streak = 0;
    int bestStreak = 0;

    float fgPercent() const {
        return fgAttempts > 0
                   ? (100.0f * static_cast<float>(fgMade) / static_cast<float>(fgAttempts))
                   : 0.0f;
    }

    float threePercent() const {
        return threeAttempts > 0
                   ? (100.0f * static_cast<float>(threeMade) / static_cast<float>(threeAttempts))
                   : 0.0f;
    }
};

struct Player {
    std::string name;
    TeamSide side = TeamSide::Home;
    Vec2 pos{0.0f, 0.0f};
    Vec2 vel{0.0f, 0.0f};
    bool facingRight = true;
    bool onGround = true;
    bool hasBall = false;

    bool chargingShot = false;
    float shotCharge = 0.0f;
    bool chargeIncreasing = true;
    float stealCooldown = 0.0f;
    float stunTimer = 0.0f;
    float shootAnimTimer = 0.0f;
    float dribblePhase = 0.0f;

    BoxScore stats;
};

struct Ball {
    Vec2 pos{0.0f, 0.0f};
    Vec2 vel{0.0f, 0.0f};
    bool inFlight = false;
    bool isThreeAttempt = false;
    bool isDunk = false;
    bool hitRim = false;
    bool hitBackboard = false;
    bool scoredThisFlight = false;
    TeamSide lastShooter = TeamSide::Home;
    float pickupCooldown = 0.0f;
    std::vector<Vec2> trail;
};

struct CourtGeometry {
    static constexpr float Width = 80.0f;
    static constexpr float Height = 24.0f;
    static constexpr float FloorY = 21.0f;
    static constexpr float Gravity = 42.0f;

    static constexpr float LeftBackboardX = 5.0f;
    static constexpr float LeftRimX = 7.5f;
    static constexpr float RimY = 9.0f;
    static constexpr float RimRadius = 1.35f;
    static constexpr float BackboardTopY = 5.5f;
    static constexpr float BackboardBottomY = 10.5f;

    static constexpr float RightBackboardX = 75.0f;
    static constexpr float RightRimX = 72.5f;

    static constexpr float LeftThreeLineX = 24.0f;
    static constexpr float RightThreeLineX = 56.0f;
};

struct GameConfig {
    GameMode mode = GameMode::OneVsOneCPU;
    Difficulty difficulty = Difficulty::AllStar;
    int matchSeconds = 120;
    int shotClockSeconds = 18;
    std::string homeName = "PLAYER 1";
    std::string awayName = "CPU KING";
};

struct ShotFeedback {
    std::string label;
    std::string colorCode;
    float timer = 0.0f;
};

struct MenuState {
    int selectedRow = 0;
    GameConfig config;
};

struct ThreePointState {
    int rackIndex = 0;
    int ballInRack = 0;
    int score = 0;
    int makes = 0;
    int attempts = 0;
    int moneyballMakes = 0;
    float timeRemaining = 60.0f;
    bool finished = false;
    std::vector<int> ballResults;
};

// ============================================================================
// Cross-Platform Terminal & Input
// ============================================================================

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
    bool p1Left = false;
    bool p1Right = false;
    bool p1Jump = false;
    bool p1Shoot = false;
    bool p1Steal = false;

    bool p2Left = false;
    bool p2Right = false;
    bool p2Jump = false;
    bool p2Shoot = false;
    bool p2Steal = false;

    bool pause = false;
    bool quit = false;
};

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

class Terminal {
public:
    Terminal() = default;
    ~Terminal() { shutdown(); }

    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    void init() {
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
        std::cout << "\x1b[?25l\x1b[2J\x1b[H" << std::flush;
        initialized_ = true;
    }

    void shutdown() {
        if (!initialized_) {
            return;
        }
        drainInput();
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

    void clearScreen() {
        std::cout << "\x1b[2J\x1b[H" << std::flush;
    }

    void presentFrame(const std::string& frame) {
        std::cout << "\x1b[H" << frame << std::flush;
    }

    void drainInput() {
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

    MenuKey pollMenuKey() {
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
            case 'w': case 'W': return MenuKey::Up;
            case 's': case 'S': return MenuKey::Down;
            case 'a': case 'A': return MenuKey::Left;
            case 'd': case 'D': return MenuKey::Right;
            case '\r': case '\n': case ' ': return MenuKey::Select;
            case 27: return MenuKey::Back;
            case 'q': case 'Q': return MenuKey::Quit;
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
            case 'w': case 'W': return MenuKey::Up;
            case 's': case 'S': return MenuKey::Down;
            case 'a': case 'A': return MenuKey::Left;
            case 'd': case 'D': return MenuKey::Right;
            case '\r': case '\n': case ' ': return MenuKey::Select;
            case 'q': case 'Q': return MenuKey::Quit;
            default: return MenuKey::None;
        }
#endif
    }

    InputState pollGameInput(bool allowArrowsForP1) {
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
        drainInput();
#else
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

private:
    bool initialized_ = false;
#ifdef _WIN32
    unsigned long origOutMode_ = 0;
    unsigned int origCodePage_ = 0;
#endif
};

// ============================================================================
// Physics Engine
// ============================================================================

struct BallStepResult {
    bool scored = false;
    bool swish = false;
    bool bankShot = false;
    bool hitRim = false;
    bool hitFloor = false;
    int pointsScored = 0;
};

namespace physics {
namespace {

constexpr float kSweetSpot = 0.78f;
constexpr float kPlayerSpeed = 24.0f;
constexpr float kPlayerBallCarrierSpeed = 21.0f;
constexpr float kPlayerJumpVel = -22.5f;
constexpr float kRimPostRadius = 0.36f;

void collideBackboard(Ball& ball, float boardX, bool isLeftBoard) {
    if (ball.pos.y < CourtGeometry::BackboardTopY ||
        ball.pos.y > CourtGeometry::BackboardBottomY) {
        return;
    }
    if (isLeftBoard) {
        if (ball.pos.x <= boardX + 0.35f && ball.vel.x < 0.0f) {
            ball.pos.x = boardX + 0.35f;
            ball.vel.x = std::abs(ball.vel.x) * 0.72f;
            ball.hitBackboard = true;
        }
    } else {
        if (ball.pos.x >= boardX - 0.35f && ball.vel.x > 0.0f) {
            ball.pos.x = boardX - 0.35f;
            ball.vel.x = -std::abs(ball.vel.x) * 0.72f;
            ball.hitBackboard = true;
        }
    }
}

bool collideRimPost(Ball& ball, float postX, float postY) {
    float dx = ball.pos.x - postX;
    float dy = ball.pos.y - postY;
    float distSq = dx * dx + dy * dy;
    if (distSq <= kRimPostRadius * kRimPostRadius && distSq > 1e-6f) {
        float dist = std::sqrt(distSq);
        float nx = dx / dist;
        float ny = dy / dist;
        ball.pos.x = postX + nx * (kRimPostRadius + 0.02f);
        ball.pos.y = postY + ny * (kRimPostRadius + 0.02f);

        float vn = ball.vel.x * nx + ball.vel.y * ny;
        if (vn < 0.0f) {
            ball.vel.x -= 1.62f * vn * nx;
            ball.vel.y -= 1.62f * vn * ny;
            ball.hitRim = true;
            return true;
        }
    }
    return false;
}

} // namespace

inline Vec2 targetRimPos(TeamSide attacker) {
    if (attacker == TeamSide::Home) {
        return {CourtGeometry::RightRimX, CourtGeometry::RimY};
    }
    return {CourtGeometry::LeftRimX, CourtGeometry::RimY};
}

inline bool isThreePointer(float shooterX, TeamSide attacker) {
    if (attacker == TeamSide::Home) {
        return shooterX <= CourtGeometry::RightThreeLineX;
    }
    return shooterX >= CourtGeometry::LeftThreeLineX;
}

inline bool canDunk(const Player& player, TeamSide attacker) {
    Vec2 rim = targetRimPos(attacker);
    float dx = std::abs(player.pos.x - rim.x);
    return dx <= 4.5f && player.pos.y <= CourtGeometry::FloorY - 1.4f;
}

inline Vec2 computeShotVelocity(Vec2 releasePos,
                                Vec2 targetRim,
                                float shotCharge,
                                float contestFactor,
                                float randomJitter) {
    float dx = targetRim.x - releasePos.x;
    float dist = std::abs(dx);
    float T = std::clamp(0.92f + dist * 0.012f, 0.92f, 1.48f);

    float error = shotCharge - kSweetSpot;
    float greenWindow = std::max(0.03f, 0.075f - 0.035f * contestFactor);

    float targetX = targetRim.x;
    float dirSign = (dx >= 0.0f) ? 1.0f : -1.0f;

    if (std::abs(error) <= greenWindow) {
        targetX += (contestFactor * 0.85f + 0.15f) * randomJitter;
    } else {
        float excess = (error > 0.0f) ? (error - greenWindow) : (error + greenWindow);
        targetX += dirSign * (excess * 14.0f) + randomJitter * (0.6f + contestFactor);
    }

    float g = CourtGeometry::Gravity;
    float vx = (targetX - releasePos.x) / T;
    float vy = (targetRim.y - releasePos.y - 0.5f * g * T * T) / T;
    return {vx, vy};
}

inline BallStepResult stepBall(Ball& ball, float dt) {
    BallStepResult result;
    if (!ball.inFlight) {
        return result;
    }

    if (ball.pickupCooldown > 0.0f) {
        ball.pickupCooldown = std::max(0.0f, ball.pickupCooldown - dt);
    }

    constexpr int kSubSteps = 4;
    float subDt = dt / static_cast<float>(kSubSteps);
    Vec2 targetRim = targetRimPos(ball.lastShooter);

    for (int i = 0; i < kSubSteps; ++i) {
        float prevY = ball.pos.y;

        ball.vel.y += CourtGeometry::Gravity * subDt;
        ball.pos.x += ball.vel.x * subDt;
        ball.pos.y += ball.vel.y * subDt;

        collideBackboard(ball, CourtGeometry::LeftBackboardX, true);
        collideBackboard(ball, CourtGeometry::RightBackboardX, false);

        if (collideRimPost(ball, CourtGeometry::LeftRimX - CourtGeometry::RimRadius, CourtGeometry::RimY)) {
            result.hitRim = true;
        }
        if (collideRimPost(ball, CourtGeometry::LeftRimX + CourtGeometry::RimRadius, CourtGeometry::RimY)) {
            result.hitRim = true;
        }
        if (collideRimPost(ball, CourtGeometry::RightRimX - CourtGeometry::RimRadius, CourtGeometry::RimY)) {
            result.hitRim = true;
        }
        if (collideRimPost(ball, CourtGeometry::RightRimX + CourtGeometry::RimRadius, CourtGeometry::RimY)) {
            result.hitRim = true;
        }

        if (!ball.scoredThisFlight && prevY < CourtGeometry::RimY && ball.pos.y >= CourtGeometry::RimY) {
            float distToCenter = std::abs(ball.pos.x - targetRim.x);
            if (distToCenter <= CourtGeometry::RimRadius - 0.12f) {
                ball.scoredThisFlight = true;
                ball.vel.x *= 0.22f;
                ball.vel.y *= 0.42f;
                result.scored = true;
                result.swish = !ball.hitRim && !ball.hitBackboard;
                result.bankShot = ball.hitBackboard;
                result.pointsScored = ball.isThreeAttempt ? 3 : 2;
            }
        }

        if (ball.pos.x < 1.5f) {
            ball.pos.x = 1.5f;
            ball.vel.x = std::abs(ball.vel.x) * 0.7f;
        } else if (ball.pos.x > CourtGeometry::Width - 1.5f) {
            ball.pos.x = CourtGeometry::Width - 1.5f;
            ball.vel.x = -std::abs(ball.vel.x) * 0.7f;
        }

        if (ball.pos.y < 1.0f) {
            ball.pos.y = 1.0f;
            ball.vel.y = std::abs(ball.vel.y) * 0.6f;
        }

        if (ball.pos.y >= CourtGeometry::FloorY) {
            ball.pos.y = CourtGeometry::FloorY;
            result.hitFloor = true;
            if (std::abs(ball.vel.y) > 4.0f) {
                ball.vel.y = -std::abs(ball.vel.y) * 0.66f;
                ball.vel.x *= 0.86f;
            } else {
                ball.vel.y = 0.0f;
                ball.vel.x *= 0.90f;
            }
        }
    }

    ball.trail.push_back(ball.pos);
    if (ball.trail.size() > 8) {
        ball.trail.erase(ball.trail.begin());
    }

    return result;
}

inline void stepPlayer(Player& player,
                       bool moveLeft,
                       bool moveRight,
                       bool jumpPressed,
                       float dt) {
    if (player.stealCooldown > 0.0f) {
        player.stealCooldown = std::max(0.0f, player.stealCooldown - dt);
    }
    if (player.stunTimer > 0.0f) {
        player.stunTimer = std::max(0.0f, player.stunTimer - dt);
    }
    if (player.shootAnimTimer > 0.0f) {
        player.shootAnimTimer = std::max(0.0f, player.shootAnimTimer - dt);
    }

    float speed = player.hasBall ? kPlayerBallCarrierSpeed : kPlayerSpeed;
    if (player.stunTimer > 0.0f) {
        speed *= 0.35f;
    }

    float vx = 0.0f;
    if (moveLeft && !moveRight) {
        vx = -speed;
        player.facingRight = false;
    } else if (moveRight && !moveLeft) {
        vx = speed;
        player.facingRight = true;
    }

    if (player.chargingShot && player.onGround) {
        vx *= 0.25f;
    }

    player.vel.x = vx;

    if (jumpPressed && player.onGround && player.stunTimer <= 0.0f) {
        player.vel.y = kPlayerJumpVel;
        player.onGround = false;
    }

    player.vel.y += CourtGeometry::Gravity * dt;
    player.pos.x += player.vel.x * dt;
    player.pos.y += player.vel.y * dt;

    if (player.pos.y >= CourtGeometry::FloorY) {
        player.pos.y = CourtGeometry::FloorY;
        player.vel.y = 0.0f;
        player.onGround = true;
    }

    player.pos.x = std::clamp(player.pos.x, 3.0f, CourtGeometry::Width - 3.0f);

    if (player.hasBall && std::abs(player.vel.x) > 1.0f && player.onGround) {
        player.dribblePhase += dt * 10.0f;
    } else {
        player.dribblePhase += dt * 4.5f;
    }
}

inline float computeContestFactor(const Player& shooter,
                                  const Player& defender,
                                  TeamSide attacker) {
    Vec2 rim = targetRimPos(attacker);
    float dx = std::abs(shooter.pos.x - defender.pos.x);
    float dy = std::abs(shooter.pos.y - defender.pos.y);

    bool betweenRim = (attacker == TeamSide::Home)
                          ? (defender.pos.x >= shooter.pos.x - 1.5f && defender.pos.x <= rim.x)
                          : (defender.pos.x <= shooter.pos.x + 1.5f && defender.pos.x >= rim.x);

    if (!betweenRim && dx > 2.5f) {
        return 0.0f;
    }
    if (dx > 7.0f || dy > 4.0f) {
        return 0.0f;
    }

    float closeness = 1.0f - (dx / 7.0f);
    float jumpBonus = (!defender.onGround) ? 0.25f : 0.0f;
    return std::clamp(closeness * 0.85f + jumpBonus, 0.0f, 1.0f);
}

} // namespace physics

// ============================================================================
// CPU Opponent AI
// ============================================================================

struct AIAction {
    bool moveLeft = false;
    bool moveRight = false;
    bool jump = false;
    bool shootHold = false;
    bool steal = false;
};

class AIController {
public:
    explicit AIController(Difficulty difficulty = Difficulty::AllStar)
        : difficulty_(difficulty), rng_(std::random_device{}()) {}

    void setDifficulty(Difficulty difficulty) { difficulty_ = difficulty; }

    void resetPossessionPlan() {
        std::uniform_real_distribution<float> dist01(0.0f, 1.0f);
        float roll = dist01(rng_);

        if (roll < 0.35f) {
            std::uniform_real_distribution<float> threeSpot(24.5f, 33.0f);
            targetAttackX_ = threeSpot(rng_);
            wantsDunk_ = false;
        } else if (roll < 0.70f) {
            std::uniform_real_distribution<float> midSpot(13.0f, 21.0f);
            targetAttackX_ = midSpot(rng_);
            wantsDunk_ = false;
        } else {
            targetAttackX_ = 10.5f;
            wantsDunk_ = true;
        }

        float spread = (difficulty_ == Difficulty::Rookie)   ? 0.14f
                     : (difficulty_ == Difficulty::AllStar)  ? 0.075f
                                                             : 0.04f;
        std::normal_distribution<float> chargeDist(0.78f, spread);
        desiredCharge_ = std::clamp(chargeDist(rng_), 0.45f, 0.98f);
        decisionTimer_ = 0.0f;
    }

    AIAction update(const Player& cpu,
                    const Player& opponent,
                    const Ball& ball,
                    float shotClock,
                    float dt) {
        AIAction act;
        jumpCooldown_ = std::max(0.0f, jumpCooldown_ - dt);
        decisionTimer_ += dt;

        if (cpu.hasBall) {
            if (cpu.chargingShot) {
                act.shootHold = (cpu.shotCharge < desiredCharge_);
                return act;
            }
            if (shotClock <= 2.4f) {
                act.shootHold = true;
                return act;
            }

            float distToTarget = cpu.pos.x - targetAttackX_;
            bool defenderInFront = (opponent.pos.x < cpu.pos.x &&
                                    (cpu.pos.x - opponent.pos.x) < 5.5f);

            if (wantsDunk_ && cpu.pos.x <= 12.2f) {
                if (cpu.onGround && jumpCooldown_ <= 0.0f) {
                    act.jump = true;
                    jumpCooldown_ = 0.8f;
                }
                act.moveLeft = true;
                if (!cpu.onGround && physics::canDunk(cpu, TeamSide::Away)) {
                    act.shootHold = true;
                }
                return act;
            }

            if (std::abs(distToTarget) > 1.8f) {
                if (distToTarget > 0.0f) {
                    act.moveLeft = true;
                } else {
                    act.moveRight = true;
                }
                if (defenderInFront && decisionTimer_ > 1.2f && cpu.pos.x < 34.0f) {
                    if (difficulty_ != Difficulty::Rookie && cpu.onGround && !wantsDunk_) {
                        act.shootHold = true;
                        return act;
                    }
                }
            } else {
                if (cpu.onGround && jumpCooldown_ <= 0.0f && difficulty_ != Difficulty::Rookie) {
                    act.jump = true;
                    jumpCooldown_ = 1.0f;
                }
                act.shootHold = true;
            }
            return act;
        }

        if (ball.inFlight) {
            float dx = ball.pos.x - cpu.pos.x;
            if (dx < -1.0f) {
                act.moveLeft = true;
            } else if (dx > 1.0f) {
                act.moveRight = true;
            }
            if (std::abs(dx) < 3.5f && ball.pos.y >= 11.0f && ball.pos.y <= 17.5f &&
                ball.vel.y > 0.0f && cpu.onGround && jumpCooldown_ <= 0.0f) {
                act.jump = true;
                jumpCooldown_ = 0.7f;
            }
            return act;
        }

        float cushion = (difficulty_ == Difficulty::HallOfFame) ? 2.6f
                      : (difficulty_ == Difficulty::AllStar)    ? 3.4f
                                                                : 4.5f;
        float guardX = std::clamp(opponent.pos.x + cushion, 12.0f, CourtGeometry::RightRimX - 2.0f);
        float dx = guardX - cpu.pos.x;

        if (dx < -0.9f) {
            act.moveLeft = true;
        } else if (dx > 0.9f) {
            act.moveRight = true;
        }

        float playerDist = std::abs(opponent.pos.x - cpu.pos.x);
        if ((opponent.chargingShot || !opponent.onGround) && playerDist < 6.0f &&
            cpu.onGround && jumpCooldown_ <= 0.0f) {
            float blockChance = (difficulty_ == Difficulty::HallOfFame) ? 0.85f
                              : (difficulty_ == Difficulty::AllStar)    ? 0.55f
                                                                        : 0.25f;
            std::uniform_real_distribution<float> roll(0.0f, 1.0f);
            if (roll(rng_) < blockChance) {
                act.jump = true;
                jumpCooldown_ = 0.9f;
            }
        }

        if (playerDist < 2.3f && cpu.stealCooldown <= 0.0f && opponent.onGround) {
            float stealProb = (difficulty_ == Difficulty::HallOfFame) ? 0.14f
                            : (difficulty_ == Difficulty::AllStar)    ? 0.08f
                                                                      : 0.03f;
            std::uniform_real_distribution<float> roll(0.0f, 1.0f);
            if (roll(rng_) < stealProb * (dt * 10.0f)) {
                act.steal = true;
            }
        }

        return act;
    }

private:
    Difficulty difficulty_;
    std::mt19937 rng_;
    float decisionTimer_ = 0.0f;
    float targetAttackX_ = 16.0f;
    float desiredCharge_ = 0.78f;
    bool wantsDunk_ = false;
    float jumpCooldown_ = 0.0f;
};

// ============================================================================
// ANSI / UTF-8 Court & UI Renderer
// ============================================================================

namespace render_detail {

constexpr int kCols = 80;
constexpr int kRows = 24;

const char* const kReset = "\x1b[0m";
const char* const kBold = "\x1b[1m";
const char* const kRed = "\x1b[91m";
const char* const kGreen = "\x1b[92m";
const char* const kYellow = "\x1b[93m";
const char* const kCyan = "\x1b[96m";
const char* const kWhite = "\x1b[97m";
const char* const kOrange = "\x1b[38;5;208m";
const char* const kGray = "\x1b[90m";

struct Cell {
    std::string glyph = " ";
    std::string color;
};

class Canvas {
public:
    Canvas() : grid_(kRows, std::vector<Cell>(kCols)) {}

    void set(int x, int y, const std::string& glyph, const std::string& color = "") {
        if (x < 0 || x >= kCols || y < 0 || y >= kRows) {
            return;
        }
        grid_[y][x].glyph = glyph;
        grid_[y][x].color = color;
    }

    void drawText(int x, int y, const std::string& text, const std::string& color = "") {
        for (size_t i = 0; i < text.size(); ++i) {
            set(x + static_cast<int>(i), y, std::string(1, text[i]), color);
        }
    }

    std::string serialize() const {
        std::string out;
        out.reserve(kRows * (kCols + 16));
        for (int y = 0; y < kRows; ++y) {
            std::string activeColor;
            for (int x = 0; x < kCols; ++x) {
                const Cell& c = grid_[y][x];
                if (c.color != activeColor) {
                    out += c.color.empty() ? kReset : c.color;
                    activeColor = c.color;
                }
                out += c.glyph;
            }
            if (!activeColor.empty()) {
                out += kReset;
            }
            out += "\x1b[K\n";
        }
        return out;
    }

private:
    std::vector<std::vector<Cell>> grid_;
};

inline std::string formatClock(float seconds) {
    int total = std::max(0, static_cast<int>(std::ceil(seconds)));
    int mins = total / 60;
    int secs = total % 60;
    std::ostringstream oss;
    oss << mins << ":" << std::setw(2) << std::setfill('0') << secs;
    return oss.str();
}

inline void drawCourtBase(Canvas& c, float netSwishLeft, float netSwishRight, bool drawLeftHoop) {
    int floorY = static_cast<int>(CourtGeometry::FloorY);

    for (int x = 0; x < kCols; ++x) {
        if (x == 40) {
            c.set(x, floorY, "╬", kWhite);
        } else if (x == static_cast<int>(CourtGeometry::LeftThreeLineX) ||
                   x == static_cast<int>(CourtGeometry::RightThreeLineX)) {
            c.set(x, floorY, "▲", kCyan);
        } else if ((drawLeftHoop && x >= 5 && x <= 18) || (x >= 62 && x <= 75)) {
            c.set(x, floorY, "▓", kOrange);
        } else {
            c.set(x, floorY, "═", kYellow);
        }
    }

    c.drawText(36, floorY + 1, "HALF COURT", kGray);
    if (drawLeftHoop) {
        c.drawText(22, floorY + 1, "3PT", kCyan);
    }
    c.drawText(55, floorY + 1, "3PT", kCyan);

    int rBoardX = static_cast<int>(CourtGeometry::RightBackboardX);
    int rRimX = static_cast<int>(CourtGeometry::RightRimX);
    int rimY = static_cast<int>(CourtGeometry::RimY);

    for (int y = rimY - 1; y < floorY; ++y) {
        c.set(rBoardX + 2, y, "│", kGray);
    }
    c.set(rBoardX + 1, rimY - 1, "─", kGray);

    for (int y = static_cast<int>(CourtGeometry::BackboardTopY);
         y <= static_cast<int>(CourtGeometry::BackboardBottomY); ++y) {
        c.set(rBoardX, y, "║", kWhite);
    }
    c.set(rRimX - 1, rimY, "═", kOrange);
    c.set(rRimX, rimY, "═", kOrange);
    c.set(rRimX + 1, rimY, "═", kOrange);

    if (netSwishRight > 0.0f) {
        c.set(rRimX - 1, rimY + 1, "/", kWhite);
        c.set(rRimX, rimY + 1, "~", kYellow);
        c.set(rRimX + 1, rimY + 1, "\\", kWhite);
        c.set(rRimX, rimY + 2, "v", kWhite);
    } else {
        c.set(rRimX - 1, rimY + 1, "\\", kWhite);
        c.set(rRimX, rimY + 1, "|", kWhite);
        c.set(rRimX + 1, rimY + 1, "/", kWhite);
        c.set(rRimX, rimY + 2, "v", kGray);
    }

    if (drawLeftHoop) {
        int lBoardX = static_cast<int>(CourtGeometry::LeftBackboardX);
        int lRimX = static_cast<int>(CourtGeometry::LeftRimX);

        for (int y = rimY - 1; y < floorY; ++y) {
            c.set(lBoardX - 2, y, "│", kGray);
        }
        c.set(lBoardX - 1, rimY - 1, "─", kGray);

        for (int y = static_cast<int>(CourtGeometry::BackboardTopY);
             y <= static_cast<int>(CourtGeometry::BackboardBottomY); ++y) {
            c.set(lBoardX, y, "║", kWhite);
        }

        c.set(lRimX - 1, rimY, "═", kOrange);
        c.set(lRimX, rimY, "═", kOrange);
        c.set(lRimX + 1, rimY, "═", kOrange);

        if (netSwishLeft > 0.0f) {
            c.set(lRimX - 1, rimY + 1, "/", kWhite);
            c.set(lRimX, rimY + 1, "~", kYellow);
            c.set(lRimX + 1, rimY + 1, "\\", kWhite);
            c.set(lRimX, rimY + 2, "v", kWhite);
        } else {
            c.set(lRimX - 1, rimY + 1, "\\", kWhite);
            c.set(lRimX, rimY + 1, "|", kWhite);
            c.set(lRimX + 1, rimY + 1, "/", kWhite);
            c.set(lRimX, rimY + 2, "v", kGray);
        }
    }
}

inline void drawPlayer(Canvas& c, const Player& p) {
    int px = static_cast<int>(std::round(p.pos.x));
    int py = static_cast<int>(std::round(p.pos.y));
    std::string jersey = (p.side == TeamSide::Home) ? kCyan : kRed;
    std::string headColor = (p.stats.streak >= 3) ? kOrange : kWhite;

    c.set(px, py - 2, (p.stats.streak >= 3) ? "*" : "O", headColor);

    if (p.chargingShot || p.shootAnimTimer > 0.0f) {
        c.set(px, py - 1, "█", jersey);
        if (p.facingRight) {
            c.set(px + 1, py - 2, "/", jersey);
            c.set(px - 1, py - 1, "/", jersey);
        } else {
            c.set(px - 1, py - 2, "\\", jersey);
            c.set(px + 1, py - 1, "\\", jersey);
        }
    } else if (p.stunTimer > 0.0f) {
        c.set(px, py - 1, "▒", kGray);
        c.set(px - 1, py - 1, "-", kGray);
        c.set(px + 1, py - 1, "-", kGray);
    } else {
        c.set(px, py - 1, "█", jersey);
        c.set(px - 1, py - 1, "/", jersey);
        c.set(px + 1, py - 1, "\\", jersey);
    }

    if (!p.onGround) {
        c.set(px - 1, py, "<", jersey);
        c.set(px + 1, py, ">", jersey);
    } else {
        c.set(px - 1, py, "/", jersey);
        c.set(px + 1, py, "\\", jersey);
    }

    if (p.hasBall && !p.chargingShot) {
        int bx = p.facingRight ? (px + 2) : (px - 2);
        int bounce = (std::sin(p.dribblePhase) > 0.0f) ? py : (py - 1);
        c.set(bx, bounce, "●", kOrange);
    } else if (p.hasBall && p.chargingShot) {
        int bx = p.facingRight ? (px + 1) : (px - 1);
        c.set(bx, py - 3, "●", kOrange);
    }

    if (p.chargingShot) {
        int barX = std::clamp(px - 5, 1, kCols - 13);
        int barY = std::max(1, py - 5);
        int filled = static_cast<int>(std::round(p.shotCharge * 10.0f));
        c.set(barX, barY, "[", kWhite);
        for (int i = 0; i < 10; ++i) {
            if (i == 7 || i == 8) {
                c.set(barX + 1 + i, barY, (i < filled) ? "█" : "│", kGreen);
            } else {
                c.set(barX + 1 + i, barY, (i < filled) ? "█" : "░",
                      (p.shotCharge > 0.88f) ? kRed : kYellow);
            }
        }
        c.set(barX + 11, barY, "]", kWhite);
    }
}

inline void drawBall(Canvas& c, const Ball& ball) {
    if (!ball.inFlight) {
        return;
    }
    for (size_t i = 0; i + 1 < ball.trail.size(); ++i) {
        if (i % 2 == 0) {
            int tx = static_cast<int>(std::round(ball.trail[i].x));
            int ty = static_cast<int>(std::round(ball.trail[i].y));
            c.set(tx, ty, "·", kGray);
        }
    }
    int bx = static_cast<int>(std::round(ball.pos.x));
    int by = static_cast<int>(std::round(ball.pos.y));
    c.set(bx, by, "●", kOrange);
}

inline std::string buildShotMeterLine(const Player& p) {
    if (!p.chargingShot) {
        return "";
    }
    int width = 20;
    int filled = static_cast<int>(std::round(p.shotCharge * width));
    std::ostringstream oss;
    oss << "  SHOT POWER: [";
    for (int i = 0; i < width; ++i) {
        if (i == 15 || i == 16) {
            oss << kGreen << (i < filled ? "█" : "|") << kReset;
        } else if (i < filled) {
            oss << (p.shotCharge > 0.88f ? kRed : kYellow) << "█" << kReset;
        } else {
            oss << kGray << "░" << kReset;
        }
    }
    oss << "] " << static_cast<int>(p.shotCharge * 100.0f) << "% (SWEET SPOT: 78%)";
    return oss.str();
}

} // namespace render_detail

class Renderer {
public:
    static std::string renderMenu(const MenuState& menu) {
        using namespace render_detail;
        std::ostringstream out;
        auto line = [&](const std::string& s) { out << s << "\x1b[K\n"; };

        line("");
        line(std::string(kOrange) + kBold +
             "   ██████╗ ██████╗ ██╗   ██╗██████╗ ████████╗    ██╗  ██╗██╗███╗   ██╗ ██████╗ ███████╗" + kReset);
        line(std::string(kOrange) + kBold +
             "  ██╔════╝██╔═══██╗██║   ██║██╔══██╗╚══██╔══╝    ██║ ██╔╝██║████╗  ██║██╔════╝ ██╔════╝" + kReset);
        line(std::string(kYellow) + kBold +
             "  ██║     ██║   ██║██║   ██║██████╔╝   ██║       █████╔╝ ██║██╔██╗ ██║██║  ███╗███████╗" + kReset);
        line(std::string(kYellow) + kBold +
             "  ██║     ██║   ██║██║   ██║██╔══██╗   ██║       ██╔═██╗ ██║██║╚██╗██║██║   ██║╚════██║" + kReset);
        line(std::string(kRed) + kBold +
             "  ╚██████╗╚██████╔╝╚██████╔╝██║  ██║   ██║       ██║  ██╗██║██║ ╚████║╚██████╔╝███████║" + kReset);
        line(std::string(kRed) + kBold +
             "   ╚═════╝ ╚═════╝  ╚═════╝ ╚═╝  ╚═╝   ╚═╝       ╚═╝  ╚═╝╚═╝╚═╝  ╚═══╝ ╚═════╝ ╚══════╝" + kReset);
        line(std::string(kGray) + "                      C++17 ARCADE TERMINAL BASKETBALL" + kReset);
        line("");

        auto modeStr = [&]() -> std::string {
            switch (menu.config.mode) {
                case GameMode::OneVsOneCPU: return "1v1 vs CPU";
                case GameMode::TwoPlayerLocal: return "2-Player Local Versus";
                case GameMode::ThreePointContest: return "3-Point Shootout Contest";
            }
            return "";
        };

        auto diffStr = [&]() -> std::string {
            switch (menu.config.difficulty) {
                case Difficulty::Rookie: return "Rookie";
                case Difficulty::AllStar: return "All-Star";
                case Difficulty::HallOfFame: return "Hall of Fame";
            }
            return "";
        };

        auto row = [&](int idx, const std::string& label, const std::string& value) {
            std::ostringstream r;
            if (menu.selectedRow == idx) {
                r << "   " << kCyan << kBold << "▶ " << std::left << std::setw(22) << label
                  << kYellow << value << kReset;
            } else {
                r << "     " << kWhite << std::left << std::setw(22) << label
                  << kGray << value << kReset;
            }
            line(r.str());
        };

        row(0, "Game Mode:", "< " + modeStr() + " >");
        row(1, "CPU Difficulty:", "< " + diffStr() + " >");
        row(2, "Match Clock:", "< " + std::to_string(menu.config.matchSeconds / 60) + ":00 >");
        line("");
        row(3, "TIP OFF!", "[Press ENTER / SPACE]");
        row(4, "Quit Game", "[Press Q]");
        line("");
        line(std::string(kGray) + "  ──────────────────────────────────────────────────────────────────────────" + kReset);
        line(std::string(kCyan) + "  CONTROLS (1P / 3PT): " + kWhite +
             "A/D or Arrows = Move   W/Up = Jump   SPACE = Hold & Release Shot   E/S = Steal" + kReset);
        line(std::string(kRed) + "  CONTROLS (2P Local): " + kWhite +
             "J/L or Arrows = Move   I/Up = Jump   K/Enter = Hold & Release Shot  U/Down = Steal" + kReset);
        line(std::string(kGray) + "  TIP: Jump near the rim with the ball and tap SHOOT for a SLAM DUNK!" + kReset);
        line(std::string(kGray) + "       Release shots near the GREEN [|] mark (78%) for swishes!" + kReset);
        for (int i = 0; i < 6; ++i) {
            line("");
        }
        return out.str();
    }

    static std::string renderMatch(const GameConfig& config,
                                   const Player& home,
                                   const Player& away,
                                   const Ball& ball,
                                   float matchClock,
                                   float shotClock,
                                   float netSwishLeft,
                                   float netSwishRight,
                                   const ShotFeedback& feedback,
                                   bool paused) {
        using namespace render_detail;
        std::ostringstream top;

        top << kBold << kCyan << " " << std::left << std::setw(12) << config.homeName << " "
            << std::right << std::setw(3) << home.stats.points << kReset
            << (home.stats.streak >= 3 ? (std::string(kOrange) + " [HOT]" + kReset) : "      ")
            << "   " << kYellow << kBold << "TIME " << formatClock(matchClock) << kReset
            << "   " << (shotClock <= 5.0f ? kRed : kWhite) << kBold
            << "SHOT " << std::setw(2) << std::max(0, static_cast<int>(std::ceil(shotClock))) << "s" << kReset
            << "   "
            << (away.stats.streak >= 3 ? (std::string(kOrange) + "[HOT] " + kReset) : "      ")
            << kBold << kRed << std::setw(3) << away.stats.points << " "
            << std::left << std::setw(12) << config.awayName << kReset << "\x1b[K\n";

        Canvas canvas;
        drawCourtBase(canvas, netSwishLeft, netSwishRight, true);

        if (feedback.timer > 0.0f && !feedback.label.empty()) {
            int fx = std::max(2, (kCols - static_cast<int>(feedback.label.size())) / 2);
            canvas.drawText(fx, 3, feedback.label, feedback.colorCode);
        }

        if (paused) {
            canvas.drawText(28, 10, "╔══════════════════════╗", kYellow);
            canvas.drawText(28, 11, "║      GAME PAUSED     ║", kYellow);
            canvas.drawText(28, 12, "║  P/ESC: Resume       ║", kWhite);
            canvas.drawText(28, 13, "║  Q: Quit to Menu     ║", kWhite);
            canvas.drawText(28, 14, "╚══════════════════════╝", kYellow);
        }

        drawPlayer(canvas, away);
        drawPlayer(canvas, home);
        drawBall(canvas, ball);

        top << canvas.serialize();

        if (home.chargingShot) {
            top << buildShotMeterLine(home) << "\x1b[K\n";
        } else if (away.chargingShot && config.mode == GameMode::TwoPlayerLocal) {
            top << buildShotMeterLine(away) << "\x1b[K\n";
        } else {
            std::string poss = home.hasBall ? (config.homeName + " BALL")
                             : away.hasBall ? (config.awayName + " BALL")
                                            : "LOOSE BALL!";
            top << kGray << "  POSSESSION: " << kWhite << poss
                << kGray << "  |  A/D: Move  W: Jump  SPACE: Shoot/Dunk  E: Steal  P: Pause  Q: Quit"
                << kReset << "\x1b[K\n";
        }

        return top.str();
    }

    static std::string renderThreePoint(const Player& shooter,
                                        const Ball& ball,
                                        const ThreePointState& tpState,
                                        float netSwishRight,
                                        const ShotFeedback& feedback,
                                        bool paused) {
        using namespace render_detail;
        std::ostringstream top;

        top << kBold << kYellow << " 3-POINT CONTEST" << kReset
            << "   |   " << kCyan << kBold << "SCORE: " << tpState.score << kReset
            << "   |   " << kWhite << "RACK " << (tpState.rackIndex + 1) << "/5"
            << "   |   " << (tpState.timeRemaining <= 10.0f ? kRed : kYellow) << kBold
            << "TIME: " << formatClock(tpState.timeRemaining) << kReset
            << "   |   RACK: ";

        for (int i = 0; i < 5; ++i) {
            int idx = tpState.rackIndex * 5 + i;
            int res = (idx < static_cast<int>(tpState.ballResults.size())) ? tpState.ballResults[idx] : -1;
            if (res == 2) {
                top << kYellow << "★" << kReset;
            } else if (res == 1) {
                top << kGreen << "●" << kReset;
            } else if (res == 0) {
                top << kRed << "×" << kReset;
            } else if (i == 4) {
                top << kOrange << "◎" << kReset;
            } else {
                top << kGray << "○" << kReset;
            }
        }
        top << "\x1b[K\n";

        Canvas canvas;
        drawCourtBase(canvas, 0.0f, netSwishRight, false);

        if (tpState.ballInRack == 4) {
            canvas.drawText(33, 2, "★ MONEYBALL (2 PTS) ★", kYellow);
        }
        if (feedback.timer > 0.0f && !feedback.label.empty()) {
            int fx = std::max(2, (kCols - static_cast<int>(feedback.label.size())) / 2);
            canvas.drawText(fx, 4, feedback.label, feedback.colorCode);
        }

        if (paused) {
            canvas.drawText(28, 10, "╔══════════════════════╗", kYellow);
            canvas.drawText(28, 11, "║      GAME PAUSED     ║", kYellow);
            canvas.drawText(28, 12, "║  P/ESC: Resume       ║", kWhite);
            canvas.drawText(28, 13, "║  Q: Quit to Menu     ║", kWhite);
            canvas.drawText(28, 14, "╚══════════════════════╝", kYellow);
        }

        drawPlayer(canvas, shooter);
        drawBall(canvas, ball);

        top << canvas.serialize();

        if (shooter.chargingShot) {
            top << buildShotMeterLine(shooter) << "\x1b[K\n";
        } else {
            top << kGray << "  HOLD & RELEASE [SPACE] AT 78% TO DRAIN THE 3!   |   P: Pause   Q: Quit"
                << kReset << "\x1b[K\n";
        }

        return top.str();
    }

    static std::string renderBoxScore(const GameConfig& config,
                                      const Player& home,
                                      const Player& away) {
        using namespace render_detail;
        std::ostringstream out;
        auto line = [&](const std::string& s) { out << s << "\x1b[K\n"; };

        line("");
        std::string winnerBanner;
        if (home.stats.points > away.stats.points) {
            winnerBanner = std::string(kCyan) + kBold + "   ★ " + config.homeName + " WINS! ★";
        } else if (away.stats.points > home.stats.points) {
            winnerBanner = std::string(kRed) + kBold + "   ★ " + config.awayName + " WINS! ★";
        } else {
            winnerBanner = std::string(kYellow) + kBold + "   ★ TIE GAME! WHAT A BATTLE! ★";
        }
        line(winnerBanner + kReset);
        line("");
        line(std::string(kWhite) + kBold +
             "   FINAL SCORE:  " + config.homeName + " " + std::to_string(home.stats.points) +
             "  -  " + std::to_string(away.stats.points) + " " + config.awayName + kReset);
        line("");
        line(std::string(kGray) +
             "   TEAM/PLAYER      PTS    FG      FG%     3PT     DUNKS   REB   STL   BLK   BEST" + kReset);
        line(std::string(kGray) +
             "   ──────────────────────────────────────────────────────────────────────────────" + kReset);

        auto statRow = [&](const std::string& name, const BoxScore& s, const char* col) {
            std::ostringstream r;
            std::string fg = std::to_string(s.fgMade) + "/" + std::to_string(s.fgAttempts);
            std::string tp = std::to_string(s.threeMade) + "/" + std::to_string(s.threeAttempts);
            r << "   " << col << std::left << std::setw(16) << name << kWhite
              << std::setw(7) << s.points
              << std::setw(8) << fg
              << std::setw(8) << (std::to_string(static_cast<int>(std::round(s.fgPercent()))) + "%")
              << std::setw(8) << tp
              << std::setw(8) << s.dunks
              << std::setw(6) << s.rebounds
              << std::setw(6) << s.steals
              << std::setw(6) << s.blocks
              << s.bestStreak << kReset;
            line(r.str());
        };

        statRow(config.homeName, home.stats, kCyan);
        statRow(config.awayName, away.stats, kRed);
        line("");
        line(std::string(kYellow) + "   Press ENTER, SPACE, or Q to return to Main Menu." + kReset);
        for (int i = 0; i < 10; ++i) {
            line("");
        }
        return out.str();
    }

    static std::string renderThreePointSummary(const ThreePointState& tpState) {
        using namespace render_detail;
        std::ostringstream out;
        auto line = [&](const std::string& s) { out << s << "\x1b[K\n"; };

        line("");
        line(std::string(kYellow) + kBold + "   ★ 3-POINT CONTEST COMPLETE! ★" + kReset);
        line("");
        line(std::string(kCyan) + kBold + "   TOTAL SCORE:      " + std::to_string(tpState.score) + " / 30 PTS" + kReset);
        line(std::string(kWhite) + "   SHOTS MADE:       " + std::to_string(tpState.makes) + " / " + std::to_string(tpState.attempts) + kReset);
        line(std::string(kOrange) + "   MONEYBALLS MADE:  " + std::to_string(tpState.moneyballMakes) + " / 5" + kReset);

        std::string rank = (tpState.score >= 24) ? "SPLASH LEGEND (S)"
                         : (tpState.score >= 18) ? "SHARPSHOOTER (A)"
                         : (tpState.score >= 12) ? "SOLID STROKE (B)"
                                                 : "KEEP PRACTICING (C)";
        line(std::string(kGreen) + "   RANKING:          " + rank + kReset);
        line("");
        line(std::string(kYellow) + "   Press ENTER, SPACE, or Q to return to Main Menu." + kReset);
        for (int i = 0; i < 12; ++i) {
            line("");
        }
        return out.str();
    }
};

// ============================================================================
// Game Loop & Modes
// ============================================================================

namespace {

constexpr float kFixedDt = 1.0f / 30.0f;
constexpr float kChargeSpeed = 1.15f;

void updateShotCharge(Player& actor, float dt) {
    if (!actor.chargingShot) {
        actor.chargingShot = true;
        actor.shotCharge = 0.05f;
        actor.chargeIncreasing = true;
        actor.facingRight = (actor.side == TeamSide::Home);
        return;
    }
    if (actor.chargeIncreasing) {
        actor.shotCharge += kChargeSpeed * dt;
        if (actor.shotCharge >= 1.0f) {
            actor.shotCharge = 1.0f;
            actor.chargeIncreasing = false;
        }
    } else {
        actor.shotCharge -= kChargeSpeed * dt;
        if (actor.shotCharge <= 0.15f) {
            actor.shotCharge = 0.15f;
            actor.chargeIncreasing = true;
        }
    }
}

} // namespace

class Game {
public:
    Game() : rng_(std::random_device{}()) {}

    int run() {
        term_.init();
        runMenu();
        term_.shutdown();
        return 0;
    }

private:
    Terminal term_;
    MenuState menu_;
    AIController ai_;
    std::mt19937 rng_;

    void runMenu() {
        bool running = true;
        term_.clearScreen();

        while (running) {
            term_.presentFrame(Renderer::renderMenu(menu_));

            MenuKey key = MenuKey::None;
            while (key == MenuKey::None) {
                key = term_.pollMenuKey();
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }

            switch (key) {
                case MenuKey::Up:
                    menu_.selectedRow = (menu_.selectedRow + 4) % 5;
                    break;
                case MenuKey::Down:
                    menu_.selectedRow = (menu_.selectedRow + 1) % 5;
                    break;
                case MenuKey::Left:
                case MenuKey::Right: {
                    int dir = (key == MenuKey::Right) ? 1 : -1;
                    if (menu_.selectedRow == 0) {
                        int m = (static_cast<int>(menu_.config.mode) + dir + 3) % 3;
                        menu_.config.mode = static_cast<GameMode>(m);
                    } else if (menu_.selectedRow == 1) {
                        int d = (static_cast<int>(menu_.config.difficulty) + dir + 3) % 3;
                        menu_.config.difficulty = static_cast<Difficulty>(d);
                    } else if (menu_.selectedRow == 2) {
                        int mins = menu_.config.matchSeconds / 60;
                        mins = ((mins - 1 + dir + 3) % 3) + 1;
                        menu_.config.matchSeconds = mins * 60;
                    }
                    break;
                }
                case MenuKey::Select:
                    if (menu_.selectedRow == 3) {
                        if (menu_.config.mode == GameMode::ThreePointContest) {
                            runThreePointContest();
                        } else {
                            runMatch();
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds(150));
                        term_.drainInput();
                        term_.clearScreen();
                    } else if (menu_.selectedRow == 4) {
                        running = false;
                    } else {
                        if (menu_.selectedRow == 0) {
                            menu_.config.mode = static_cast<GameMode>(
                                (static_cast<int>(menu_.config.mode) + 1) % 3);
                        } else if (menu_.selectedRow == 1) {
                            menu_.config.difficulty = static_cast<Difficulty>(
                                (static_cast<int>(menu_.config.difficulty) + 1) % 3);
                        } else if (menu_.selectedRow == 2) {
                            int mins = (menu_.config.matchSeconds / 60) % 3 + 1;
                            menu_.config.matchSeconds = mins * 60;
                        }
                    }
                    break;
                case MenuKey::Quit:
                case MenuKey::Back:
                    running = false;
                    break;
                default:
                    break;
            }
        }
    }

    void resetPositions(Player& home, Player& away, Ball& ball, TeamSide possession) {
        home.pos = {24.0f, CourtGeometry::FloorY};
        home.vel = {0.0f, 0.0f};
        home.facingRight = true;
        home.onGround = true;
        home.chargingShot = false;
        home.shotCharge = 0.0f;
        home.stunTimer = 0.0f;

        away.pos = {56.0f, CourtGeometry::FloorY};
        away.vel = {0.0f, 0.0f};
        away.facingRight = false;
        away.onGround = true;
        away.chargingShot = false;
        away.shotCharge = 0.0f;
        away.stunTimer = 0.0f;

        home.hasBall = (possession == TeamSide::Home);
        away.hasBall = (possession == TeamSide::Away);
        ball.inFlight = false;
        ball.scoredThisFlight = false;
        ball.hitRim = false;
        ball.hitBackboard = false;
        ball.isDunk = false;
        ball.trail.clear();
    }

    void releaseShot(Player& shooter, const Player& defender, Ball& ball, bool isDunk) {
        shooter.hasBall = false;
        shooter.chargingShot = false;
        shooter.shootAnimTimer = 0.35f;

        Vec2 rim = physics::targetRimPos(shooter.side);
        ball.inFlight = true;
        ball.scoredThisFlight = false;
        ball.hitRim = false;
        ball.hitBackboard = false;
        ball.isDunk = isDunk;
        ball.lastShooter = shooter.side;
        ball.pickupCooldown = 0.30f;
        ball.trail.clear();

        shooter.stats.fgAttempts += 1;

        if (isDunk) {
            ball.isThreeAttempt = false;
            ball.pos = {rim.x, rim.y - 1.2f};
            ball.vel = {0.0f, 16.0f};
            shooter.pos.x = (shooter.side == TeamSide::Home) ? (rim.x - 1.5f) : (rim.x + 1.5f);
            shooter.pos.y = rim.y + 1.5f;
            shooter.vel.y = 4.0f;
            shooter.stats.dunks += 1;
            return;
        }

        bool isThree = physics::isThreePointer(shooter.pos.x, shooter.side);
        ball.isThreeAttempt = isThree;
        if (isThree) {
            shooter.stats.threeAttempts += 1;
        }

        float releaseOffsetX = shooter.facingRight ? 1.0f : -1.0f;
        ball.pos = {shooter.pos.x + releaseOffsetX, shooter.pos.y - 3.0f};

        float contest = physics::computeContestFactor(shooter, defender, shooter.side);
        std::uniform_real_distribution<float> jitterDist(-1.0f, 1.0f);
        ball.vel = physics::computeShotVelocity(
            ball.pos, rim, shooter.shotCharge, contest, jitterDist(rng_));
        shooter.shotCharge = 0.0f;
    }

    void runMatch() {
        GameConfig cfg = menu_.config;
        cfg.homeName = "PLAYER 1";
        cfg.awayName = (cfg.mode == GameMode::TwoPlayerLocal) ? "PLAYER 2" : "CPU KING";

        Player home;
        home.name = cfg.homeName;
        home.side = TeamSide::Home;

        Player away;
        away.name = cfg.awayName;
        away.side = TeamSide::Away;

        Ball ball;
        ai_.setDifficulty(cfg.difficulty);
        ai_.resetPossessionPlan();
        resetPositions(home, away, ball, TeamSide::Home);

        float matchClock = static_cast<float>(cfg.matchSeconds);
        float shotClock = static_cast<float>(cfg.shotClockSeconds);
        float inboundTimer = 0.0f;
        TeamSide nextInboundTeam = TeamSide::Away;
        float netSwishLeft = 0.0f;
        float netSwishRight = 0.0f;
        ShotFeedback feedback{"TIP OFF! LET'S BALL!", "\x1b[93m", 1.8f};

        bool paused = false;
        bool prevPauseKey = false;
        bool matchOver = false;
        bool allowArrowsForP1 = (cfg.mode == GameMode::OneVsOneCPU);

        term_.clearScreen();

        while (!matchOver) {
            auto frameStart = std::chrono::steady_clock::now();

            InputState input = term_.pollGameInput(allowArrowsForP1);
            if (input.quit) {
                return;
            }
            if (input.pause && !prevPauseKey) {
                paused = !paused;
            }
            prevPauseKey = input.pause;

            if (!paused) {
                if (feedback.timer > 0.0f) {
                    feedback.timer = std::max(0.0f, feedback.timer - kFixedDt);
                }
                if (netSwishLeft > 0.0f) {
                    netSwishLeft = std::max(0.0f, netSwishLeft - kFixedDt);
                }
                if (netSwishRight > 0.0f) {
                    netSwishRight = std::max(0.0f, netSwishRight - kFixedDt);
                }

                if (inboundTimer > 0.0f) {
                    inboundTimer -= kFixedDt;
                    physics::stepBall(ball, kFixedDt);
                    if (inboundTimer <= 0.0f) {
                        resetPositions(home, away, ball, nextInboundTeam);
                        shotClock = static_cast<float>(cfg.shotClockSeconds);
                        if (nextInboundTeam == TeamSide::Away) {
                            ai_.resetPossessionPlan();
                        }
                    }
                } else {
                    matchClock = std::max(0.0f, matchClock - kFixedDt);
                    if (!ball.inFlight) {
                        shotClock -= kFixedDt;
                    }

                    bool awayLeft = input.p2Left;
                    bool awayRight = input.p2Right;
                    bool awayJump = input.p2Jump;
                    bool awayShoot = input.p2Shoot;
                    bool awaySteal = input.p2Steal;

                    if (cfg.mode == GameMode::OneVsOneCPU) {
                        AIAction aiAct = ai_.update(away, home, ball, shotClock, kFixedDt);
                        awayLeft = aiAct.moveLeft;
                        awayRight = aiAct.moveRight;
                        awayJump = aiAct.jump;
                        awayShoot = aiAct.shootHold;
                        awaySteal = aiAct.steal;
                    }

                    physics::stepPlayer(home, input.p1Left, input.p1Right, input.p1Jump, kFixedDt);
                    physics::stepPlayer(away, awayLeft, awayRight, awayJump, kFixedDt);

                    auto handlePlayerBallActions = [&](Player& actor, Player& other,
                                                       bool shootHeld, bool stealPressed) {
                        if (actor.hasBall) {
                            if (shootHeld) {
                                if (!actor.chargingShot && physics::canDunk(actor, actor.side)) {
                                    releaseShot(actor, other, ball, true);
                                    return;
                                }
                                updateShotCharge(actor, kFixedDt);
                            } else if (actor.chargingShot) {
                                releaseShot(actor, other, ball, false);
                            }
                        } else if (other.hasBall && stealPressed &&
                                   actor.stealCooldown <= 0.0f && actor.stunTimer <= 0.0f) {
                            actor.stealCooldown = 1.15f;
                            float dx = std::abs(actor.pos.x - other.pos.x);
                            float dy = std::abs(actor.pos.y - other.pos.y);
                            if (dx <= 2.7f && dy <= 2.5f) {
                                std::uniform_real_distribution<float> roll(0.0f, 1.0f);
                                float chance = other.chargingShot ? 0.30f : 0.48f;
                                if (roll(rng_) < chance) {
                                    other.hasBall = false;
                                    other.chargingShot = false;
                                    other.shotCharge = 0.0f;
                                    other.stunTimer = 0.50f;
                                    actor.hasBall = true;
                                    actor.stats.steals += 1;
                                    shotClock = static_cast<float>(cfg.shotClockSeconds);
                                    feedback = {"STRIPPED! STEAL BY " + actor.name + "!", "\x1b[92m", 1.5f};
                                    if (actor.side == TeamSide::Away) {
                                        ai_.resetPossessionPlan();
                                    }
                                } else {
                                    actor.stunTimer = 0.35f;
                                }
                            } else {
                                actor.stunTimer = 0.25f;
                            }
                        }
                    };

                    handlePlayerBallActions(home, away, input.p1Shoot, input.p1Steal);
                    handlePlayerBallActions(away, home, awayShoot, awaySteal);

                    if (!ball.inFlight && shotClock <= 0.0f) {
                        TeamSide turnOverTo = home.hasBall ? TeamSide::Away : TeamSide::Home;
                        feedback = {"SHOT CLOCK VIOLATION!", "\x1b[91m", 1.6f};
                        resetPositions(home, away, ball, turnOverTo);
                        shotClock = static_cast<float>(cfg.shotClockSeconds);
                        if (turnOverTo == TeamSide::Away) {
                            ai_.resetPossessionPlan();
                        }
                    }

                    if (ball.inFlight) {
                        Player& defender = (ball.lastShooter == TeamSide::Home) ? away : home;
                        if (!ball.scoredThisFlight && !ball.isDunk && !defender.onGround &&
                            ball.pickupCooldown > 0.12f) {
                            float bdx = std::abs(ball.pos.x - defender.pos.x);
                            float bdy = std::abs(ball.pos.y - (defender.pos.y - 2.0f));
                            if (bdx <= 2.4f && bdy <= 2.4f) {
                                ball.vel.x = (defender.side == TeamSide::Home) ? 14.0f : -14.0f;
                                ball.vel.y = -8.0f;
                                ball.pickupCooldown = 0.25f;
                                defender.stats.blocks += 1;
                                feedback = {"REJECTED! BLOCK BY " + defender.name + "!", "\x1b[95m", 1.6f};
                            }
                        }

                        BallStepResult res = physics::stepBall(ball, kFixedDt);

                        if (res.scored) {
                            Player& scorer = (ball.lastShooter == TeamSide::Home) ? home : away;
                            scorer.stats.points += res.pointsScored;
                            scorer.stats.fgMade += 1;
                            if (ball.isThreeAttempt) {
                                scorer.stats.threeMade += 1;
                            }
                            scorer.stats.streak += 1;
                            scorer.stats.bestStreak = std::max(scorer.stats.bestStreak, scorer.stats.streak);

                            Player& opp = (ball.lastShooter == TeamSide::Home) ? away : home;
                            opp.stats.streak = 0;

                            if (ball.lastShooter == TeamSide::Home) {
                                netSwishRight = 0.45f;
                            } else {
                                netSwishLeft = 0.45f;
                            }

                            if (ball.isDunk) {
                                feedback = {"MONSTER SLAM DUNK! +" + std::to_string(res.pointsScored), "\x1b[93m", 1.8f};
                            } else if (res.swish && ball.isThreeAttempt) {
                                feedback = {"SWISH! FROM DOWNTOWN! +3", "\x1b[92m", 1.8f};
                            } else if (res.bankShot) {
                                feedback = {"GLASS IS OPEN! BANK SHOT! +" + std::to_string(res.pointsScored), "\x1b[96m", 1.6f};
                            } else if (res.swish) {
                                feedback = {"PURE SWISH! +" + std::to_string(res.pointsScored), "\x1b[92m", 1.5f};
                            } else {
                                feedback = {"BUCKET! +" + std::to_string(res.pointsScored), "\x1b[97m", 1.4f};
                            }

                            nextInboundTeam = (ball.lastShooter == TeamSide::Home) ? TeamSide::Away : TeamSide::Home;
                            inboundTimer = 1.05f;
                        } else if (!ball.scoredThisFlight && ball.pickupCooldown <= 0.0f &&
                                   ball.pos.y >= 15.0f) {
                            auto canPickup = [&](const Player& p) -> bool {
                                return std::abs(p.pos.x - ball.pos.x) <= 2.3f &&
                                       std::abs((p.pos.y - 1.0f) - ball.pos.y) <= 2.8f;
                            };
                            bool homeNear = canPickup(home);
                            bool awayNear = canPickup(away);
                            if (homeNear || awayNear) {
                                Player& picker = (homeNear && !awayNear) ? home
                                               : (awayNear && !homeNear) ? away
                                               : (std::abs(home.pos.x - ball.pos.x) <= std::abs(away.pos.x - ball.pos.x) ? home : away);
                                picker.hasBall = true;
                                picker.stats.rebounds += 1;
                                ball.inFlight = false;
                                ball.trail.clear();
                                shotClock = static_cast<float>(cfg.shotClockSeconds);
                                feedback = {"REBOUND " + picker.name + "!", "\x1b[96m", 1.2f};
                                if (picker.side == TeamSide::Away) {
                                    ai_.resetPossessionPlan();
                                }
                            }
                        }
                    }

                    if (matchClock <= 0.0f && !ball.inFlight && inboundTimer <= 0.0f) {
                        matchOver = true;
                    }
                }
            }

            term_.presentFrame(Renderer::renderMatch(
                cfg, home, away, ball, matchClock, shotClock,
                netSwishLeft, netSwishRight, feedback, paused));

            auto elapsed = std::chrono::steady_clock::now() - frameStart;
            auto target = std::chrono::milliseconds(33);
            if (elapsed < target) {
                std::this_thread::sleep_for(target - elapsed);
            }
        }

        waitSummaryScreen(Renderer::renderBoxScore(cfg, home, away));
    }

    void runThreePointContest() {
        static constexpr std::array<float, 5> kRackX = {54.0f, 48.0f, 42.0f, 36.0f, 30.0f};

        Player shooter;
        shooter.name = "SHARPSHOOTER";
        shooter.side = TeamSide::Home;
        shooter.pos = {kRackX[0], CourtGeometry::FloorY};
        shooter.facingRight = true;
        shooter.hasBall = true;

        Ball ball;
        ThreePointState tpState;
        tpState.ballResults.assign(25, -1);

        float netSwishRight = 0.0f;
        ShotFeedback feedback{"STEP UP TO THE LINE! HOLD SPACE TO SHOOT!", "\x1b[93m", 2.0f};
        bool paused = false;
        bool prevPauseKey = false;

        term_.clearScreen();

        while (!tpState.finished) {
            auto frameStart = std::chrono::steady_clock::now();
            InputState input = term_.pollGameInput(true);
            if (input.quit) {
                return;
            }
            if (input.pause && !prevPauseKey) {
                paused = !paused;
            }
            prevPauseKey = input.pause;

            if (!paused) {
                if (feedback.timer > 0.0f) {
                    feedback.timer = std::max(0.0f, feedback.timer - kFixedDt);
                }
                if (netSwishRight > 0.0f) {
                    netSwishRight = std::max(0.0f, netSwishRight - kFixedDt);
                }

                tpState.timeRemaining = std::max(0.0f, tpState.timeRemaining - kFixedDt);

                physics::stepPlayer(shooter, false, false, input.p1Jump, kFixedDt);
                float targetX = kRackX[tpState.rackIndex];
                shooter.pos.x += (targetX - shooter.pos.x) * 0.25f;

                if (shooter.hasBall) {
                    if (input.p1Shoot) {
                        updateShotCharge(shooter, kFixedDt);
                    } else if (shooter.chargingShot) {
                        Player dummyDef;
                        dummyDef.pos = {0.0f, CourtGeometry::FloorY};
                        releaseShot(shooter, dummyDef, ball, false);
                        tpState.attempts += 1;
                    }
                }

                if (ball.inFlight) {
                    BallStepResult res = physics::stepBall(ball, kFixedDt);
                    int globalIdx = tpState.rackIndex * 5 + tpState.ballInRack;
                    bool isMoney = (tpState.ballInRack == 4);

                    if (res.scored) {
                        int pts = isMoney ? 2 : 1;
                        tpState.score += pts;
                        tpState.makes += 1;
                        if (isMoney) {
                            tpState.moneyballMakes += 1;
                            feedback = {"MONEYBALL SPLASH! +2", "\x1b[93m", 1.3f};
                        } else {
                            feedback = {"SPLASH! +1", "\x1b[92m", 1.0f};
                        }
                        tpState.ballResults[globalIdx] = isMoney ? 2 : 1;
                        netSwishRight = 0.4f;
                    }

                    if ((ball.scoredThisFlight && ball.pos.y > 14.0f) ||
                        (!ball.scoredThisFlight && (res.hitFloor || ball.pos.y >= CourtGeometry::FloorY - 0.1f))) {
                        if (!ball.scoredThisFlight) {
                            tpState.ballResults[globalIdx] = 0;
                            feedback = {"BRICK!", "\x1b[91m", 0.9f};
                        }
                        ball.inFlight = false;
                        ball.trail.clear();
                        tpState.ballInRack += 1;
                        if (tpState.ballInRack >= 5) {
                            tpState.ballInRack = 0;
                            tpState.rackIndex += 1;
                        }
                        if (tpState.rackIndex >= 5) {
                            tpState.finished = true;
                        } else {
                            shooter.hasBall = true;
                        }
                    }
                }

                if (tpState.timeRemaining <= 0.0f && !ball.inFlight) {
                    tpState.finished = true;
                }
            }

            term_.presentFrame(Renderer::renderThreePoint(
                shooter, ball, tpState, netSwishRight, feedback, paused));

            auto elapsed = std::chrono::steady_clock::now() - frameStart;
            auto target = std::chrono::milliseconds(33);
            if (elapsed < target) {
                std::this_thread::sleep_for(target - elapsed);
            }
        }

        waitSummaryScreen(Renderer::renderThreePointSummary(tpState));
    }

    void waitSummaryScreen(const std::string& summaryFrame) {
        term_.drainInput();
        term_.clearScreen();
        term_.presentFrame(summaryFrame);

        while (true) {
            MenuKey key = term_.pollMenuKey();
            if (key == MenuKey::Select || key == MenuKey::Back || key == MenuKey::Quit) {
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
    }
};

// ============================================================================
// Built-in Physics & AI Self-Tests (--test)
// ============================================================================

inline int runSelfTests() {
    // 1. 3-point line detection
    assert(physics::isThreePointer(40.0f, TeamSide::Home));
    assert(physics::isThreePointer(CourtGeometry::RightThreeLineX, TeamSide::Home));
    assert(!physics::isThreePointer(CourtGeometry::RightThreeLineX + 1.0f, TeamSide::Home));
    assert(physics::isThreePointer(40.0f, TeamSide::Away));
    assert(physics::isThreePointer(CourtGeometry::LeftThreeLineX, TeamSide::Away));
    assert(!physics::isThreePointer(CourtGeometry::LeftThreeLineX - 1.0f, TeamSide::Away));

    // 2. Perfect release swishes for 3 points
    {
        Ball ball;
        ball.inFlight = true;
        ball.isThreeAttempt = true;
        ball.lastShooter = TeamSide::Home;
        ball.pos = {45.0f, 18.0f};
        Vec2 rim = physics::targetRimPos(TeamSide::Home);
        ball.vel = physics::computeShotVelocity(ball.pos, rim, 0.78f, 0.0f, 0.0f);

        bool scored = false;
        bool swish = false;
        int pts = 0;
        for (int step = 0; step < 120; ++step) {
            BallStepResult res = physics::stepBall(ball, 1.0f / 30.0f);
            if (res.scored) {
                scored = true;
                swish = res.swish;
                pts = res.pointsScored;
                break;
            }
        }
        assert(scored && swish && pts == 3);
    }

    // 3. Bad release misses and bounces on floor
    {
        Ball ball;
        ball.inFlight = true;
        ball.isThreeAttempt = false;
        ball.lastShooter = TeamSide::Home;
        ball.pos = {58.0f, 18.0f};
        Vec2 rim = physics::targetRimPos(TeamSide::Home);
        ball.vel = physics::computeShotVelocity(ball.pos, rim, 0.20f, 0.0f, 0.0f);

        bool scored = false;
        bool hitFloor = false;
        for (int step = 0; step < 150; ++step) {
            BallStepResult res = physics::stepBall(ball, 1.0f / 30.0f);
            if (res.scored) scored = true;
            if (res.hitFloor) hitFloor = true;
        }
        assert(!scored && hitFloor);
    }

    // 4. Dunk eligibility
    {
        Player p;
        p.side = TeamSide::Home;
        p.pos = {CourtGeometry::RightRimX - 2.0f, CourtGeometry::FloorY};
        p.onGround = true;
        assert(!physics::canDunk(p, TeamSide::Home));
        p.pos.y = CourtGeometry::FloorY - 2.0f;
        p.onGround = false;
        assert(physics::canDunk(p, TeamSide::Home));
        p.pos.x = 50.0f;
        assert(!physics::canDunk(p, TeamSide::Home));
    }

    // 5. Backboard bounce
    {
        Ball ball;
        ball.inFlight = true;
        ball.lastShooter = TeamSide::Home;
        ball.pos = {CourtGeometry::RightBackboardX - 1.0f, 8.0f};
        ball.vel = {20.0f, -2.0f};
        physics::stepBall(ball, 1.0f / 30.0f);
        assert(ball.hitBackboard && ball.vel.x < 0.0f);
    }

    // 6. AI controller produces valid action
    {
        AIController ai(Difficulty::AllStar);
        ai.resetPossessionPlan();
        Player cpu;
        cpu.side = TeamSide::Away;
        cpu.pos = {50.0f, CourtGeometry::FloorY};
        cpu.hasBall = true;
        Player user;
        user.side = TeamSide::Home;
        user.pos = {25.0f, CourtGeometry::FloorY};
        Ball ball;
        AIAction act = ai.update(cpu, user, ball, 12.0f, 1.0f / 30.0f);
        assert(act.moveLeft || act.shootHold);
    }

    std::cout << "All Court Kings C++ physics & AI self-tests passed!\n";
    return 0;
}

} // namespace hoops

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--test") {
        return hoops::runSelfTests();
    }
    hoops::Game game;
    return game.run();
}
