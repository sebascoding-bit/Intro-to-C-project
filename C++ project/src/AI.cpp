#include "AI.hpp"

#include "Physics.hpp"

#include <algorithm>
#include <cmath>

namespace hoops {

AIController::AIController(Difficulty difficulty)
    : difficulty_(difficulty), rng_(std::random_device{}()) {}

void AIController::setDifficulty(Difficulty difficulty) {
    difficulty_ = difficulty;
}

void AIController::resetPossessionPlan() {
    std::uniform_real_distribution<float> dist01(0.0f, 1.0f);
    float roll = dist01(rng_);

    if (roll < 0.35f) {
        // 3-point pull-up plan
        std::uniform_real_distribution<float> threeSpot(24.5f, 33.0f);
        targetAttackX_ = threeSpot(rng_);
        wantsDunk_ = false;
    } else if (roll < 0.70f) {
        // Mid-range jumper
        std::uniform_real_distribution<float> midSpot(13.0f, 21.0f);
        targetAttackX_ = midSpot(rng_);
        wantsDunk_ = false;
    } else {
        // Drive to the rim for a dunk!
        targetAttackX_ = 10.5f;
        wantsDunk_ = true;
    }

    float spread = 0.08f;
    if (difficulty_ == Difficulty::Rookie) {
        spread = 0.14f;
    } else if (difficulty_ == Difficulty::AllStar) {
        spread = 0.075f;
    } else {
        spread = 0.04f;
    }

    std::normal_distribution<float> chargeDist(0.78f, spread);
    desiredCharge_ = std::clamp(chargeDist(rng_), 0.45f, 0.98f);
    wantsPullup_ = false;
    decisionTimer_ = 0.0f;
}

AIAction AIController::update(const Player& cpu,
                              const Player& opponent,
                              const Ball& ball,
                              float shotClock,
                              float dt) {
    AIAction act;
    jumpCooldown_ = std::max(0.0f, jumpCooldown_ - dt);
    decisionTimer_ += dt;

    // Case 1: CPU has the ball (attacks Left rim at 7.5)
    if (cpu.hasBall) {
        if (cpu.chargingShot) {
            if (cpu.shotCharge < desiredCharge_) {
                act.shootHold = true;
            } else {
                // Release shot!
                act.shootHold = false;
                wantsPullup_ = false;
            }
            return act;
        }

        // Urgent shot clock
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
                act.shootHold = true; // triggers dunk immediately in Game
            }
            return act;
        }

        if (std::abs(distToTarget) > 1.8f) {
            if (distToTarget > 0.0f) {
                act.moveLeft = true;
            } else {
                act.moveRight = true;
            }

            // If defender blocks drive, maybe pull up or step back
            if (defenderInFront && decisionTimer_ > 1.2f && cpu.pos.x < 34.0f) {
                if (difficulty_ != Difficulty::Rookie && cpu.onGround && !wantsDunk_) {
                    act.shootHold = true;
                    return act;
                }
            }
        } else {
            // Reached spot: shoot!
            if (cpu.onGround && jumpCooldown_ <= 0.0f && difficulty_ != Difficulty::Rookie) {
                act.jump = true;
                jumpCooldown_ = 1.0f;
            }
            act.shootHold = true;
        }
        return act;
    }

    // Case 2: Ball is loose in the air / on court -> chase rebound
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

    // Case 3: Opponent has the ball -> defend Right rim (72.5)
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

    // Jump to block if opponent shoots or jumps near CPU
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

    // Occasional steal attempt when very close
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

} // namespace hoops
