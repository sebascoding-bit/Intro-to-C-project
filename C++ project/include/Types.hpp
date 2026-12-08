#pragma once

#include <string>
#include <vector>

namespace hoops {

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
        return fgAttempts > 0 ? (100.0f * static_cast<float>(fgMade) / static_cast<float>(fgAttempts)) : 0.0f;
    }

    float threePercent() const {
        return threeAttempts > 0 ? (100.0f * static_cast<float>(threeMade) / static_cast<float>(threeAttempts)) : 0.0f;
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

    // Action states & timers (seconds)
    bool chargingShot = false;
    float shotCharge = 0.0f;      // 0.0 .. 1.0
    bool chargeIncreasing = true; // oscillates if held too long
    float stealCooldown = 0.0f;
    float stunTimer = 0.0f;       // brief recovery after steal attempt or getting dunked on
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
    // Logical court coordinates: width 80, height 24 (matches terminal grid nicely)
    static constexpr float Width = 80.0f;
    static constexpr float Height = 24.0f;
    static constexpr float FloorY = 21.0f;       // y increases downward in screen space
    static constexpr float Gravity = 42.0f;      // units / s^2

    // Left hoop (Away attacks left, or in 1v1 both attack respective hoops)
    static constexpr float LeftBackboardX = 5.0f;
    static constexpr float LeftRimX = 7.5f;
    static constexpr float RimY = 9.0f;
    static constexpr float RimRadius = 1.35f;
    static constexpr float BackboardTopY = 5.5f;
    static constexpr float BackboardBottomY = 10.5f;

    // Right hoop (Home attacks right)
    static constexpr float RightBackboardX = 75.0f;
    static constexpr float RightRimX = 72.5f;

    // 3-point lines (distance from respective hoop X)
    static constexpr float LeftThreeLineX = 24.0f;
    static constexpr float RightThreeLineX = 56.0f;
};

struct GameConfig {
    GameMode mode = GameMode::OneVsOneCPU;
    Difficulty difficulty = Difficulty::AllStar;
    int matchSeconds = 120; // 2-minute arcade match
    int shotClockSeconds = 18;
    std::string homeName = "PLAYER 1";
    std::string awayName = "CPU KING";
};

struct ShotFeedback {
    std::string label;     // e.g. "GREEN! +3", "SWISH!", "BRICK!", "SLAM DUNK!"
    std::string colorCode; // ANSI color tag
    float timer = 0.0f;
};

} // namespace hoops
