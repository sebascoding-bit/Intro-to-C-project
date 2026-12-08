#pragma once

#include "Types.hpp"

namespace hoops {

struct BallStepResult {
    bool scored = false;
    bool swish = false;
    bool bankShot = false;
    bool hitRim = false;
    bool hitFloor = false;
    int pointsScored = 0;
};

namespace physics {

Vec2 targetRimPos(TeamSide attacker);
bool isThreePointer(float shooterX, TeamSide attacker);
bool canDunk(const Player& player, TeamSide attacker);

// Computes launch velocity for a shot from releasePos toward targetRim.
// sweetSpot is 0.78; deviation from sweetSpot + contestFactor produces realistic misses.
Vec2 computeShotVelocity(Vec2 releasePos,
                         Vec2 targetRim,
                         float shotCharge,
                         float contestFactor,
                         float randomJitter);

// Advances ball physics by dt seconds with sub-stepping for rim/backboard accuracy.
BallStepResult stepBall(Ball& ball, float dt);

// Advances player horizontal movement, jumping, gravity, and cooldowns.
void stepPlayer(Player& player,
                bool moveLeft,
                bool moveRight,
                bool jumpPressed,
                float dt);

// Evaluates how tightly contested a shooter is (0.0 = wide open, 1.0 = smothered).
float computeContestFactor(const Player& shooter, const Player& defender, TeamSide attacker);

} // namespace physics

} // namespace hoops
