#pragma once

#include "Types.hpp"

#include <random>

namespace hoops {

struct AIAction {
    bool moveLeft = false;
    bool moveRight = false;
    bool jump = false;
    bool shootHold = false;
    bool steal = false;
};

class AIController {
public:
    explicit AIController(Difficulty difficulty = Difficulty::AllStar);

    void setDifficulty(Difficulty difficulty);
    void resetPossessionPlan();
    AIAction update(const Player& cpu,
                    const Player& opponent,
                    const Ball& ball,
                    float shotClock,
                    float dt);

private:
    Difficulty difficulty_;
    std::mt19937 rng_;
    float decisionTimer_ = 0.0f;
    float targetAttackX_ = 16.0f;
    float desiredCharge_ = 0.78f;
    bool wantsDunk_ = false;
    bool wantsPullup_ = false;
    float jumpCooldown_ = 0.0f;
};

} // namespace hoops
