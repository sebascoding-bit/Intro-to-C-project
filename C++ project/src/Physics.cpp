#include "Physics.hpp"

#include <algorithm>
#include <cmath>

namespace hoops {
namespace physics {

namespace {

constexpr float kSweetSpot = 0.78f;
constexpr float kPlayerSpeed = 24.0f;
constexpr float kPlayerBallCarrierSpeed = 21.0f;
constexpr float kPlayerJumpVel = -22.5f;
constexpr float kRimPostRadius = 0.36f;

void collideBackboard(Ball& ball, float boardX, bool isLeftBoard) {
    if (ball.pos.y < CourtGeometry::BackboardTopY || ball.pos.y > CourtGeometry::BackboardBottomY) {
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

Vec2 targetRimPos(TeamSide attacker) {
    if (attacker == TeamSide::Home) {
        return {CourtGeometry::RightRimX, CourtGeometry::RimY};
    }
    return {CourtGeometry::LeftRimX, CourtGeometry::RimY};
}

bool isThreePointer(float shooterX, TeamSide attacker) {
    if (attacker == TeamSide::Home) {
        return shooterX <= CourtGeometry::RightThreeLineX;
    }
    return shooterX >= CourtGeometry::LeftThreeLineX;
}

bool canDunk(const Player& player, TeamSide attacker) {
    Vec2 rim = targetRimPos(attacker);
    float dx = std::abs(player.pos.x - rim.x);
    return dx <= 4.5f && player.pos.y <= CourtGeometry::FloorY - 1.4f;
}

Vec2 computeShotVelocity(Vec2 releasePos,
                         Vec2 targetRim,
                         float shotCharge,
                         float contestFactor,
                         float randomJitter) {
    float dx = targetRim.x - releasePos.x;
    float dist = std::abs(dx);
    float T = std::clamp(0.92f + dist * 0.012f, 0.92f, 1.48f);

    float error = shotCharge - kSweetSpot;
    // Green window shrinks slightly under heavy defensive contest
    float greenWindow = std::max(0.03f, 0.075f - 0.035f * contestFactor);

    float targetX = targetRim.x;
    float dirSign = (dx >= 0.0f) ? 1.0f : -1.0f;

    if (std::abs(error) <= greenWindow) {
        // High-accuracy release: slight contest + jitter around center of rim
        targetX += (contestFactor * 0.85f + 0.15f) * randomJitter;
    } else {
        // Early release falls short; late release goes long off rim/backboard
        float excess = (error > 0.0f) ? (error - greenWindow) : (error + greenWindow);
        targetX += dirSign * (excess * 14.0f) + randomJitter * (0.6f + contestFactor);
    }

    float g = CourtGeometry::Gravity;
    float vx = (targetX - releasePos.x) / T;
    float vy = (targetRim.y - releasePos.y - 0.5f * g * T * T) / T;
    return {vx, vy};
}

BallStepResult stepBall(Ball& ball, float dt) {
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

        // Backboards
        collideBackboard(ball, CourtGeometry::LeftBackboardX, true);
        collideBackboard(ball, CourtGeometry::RightBackboardX, false);

        // Rim posts (both hoops)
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

        // Check score through target hoop while descending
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

        // Side walls
        if (ball.pos.x < 1.5f) {
            ball.pos.x = 1.5f;
            ball.vel.x = std::abs(ball.vel.x) * 0.7f;
        } else if (ball.pos.x > CourtGeometry::Width - 1.5f) {
            ball.pos.x = CourtGeometry::Width - 1.5f;
            ball.vel.x = -std::abs(ball.vel.x) * 0.7f;
        }

        // Ceiling
        if (ball.pos.y < 1.0f) {
            ball.pos.y = 1.0f;
            ball.vel.y = std::abs(ball.vel.y) * 0.6f;
        }

        // Floor bounce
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

    // Record short trail for visual arc
    ball.trail.push_back(ball.pos);
    if (ball.trail.size() > 8) {
        ball.trail.erase(ball.trail.begin());
    }

    return result;
}

void stepPlayer(Player& player,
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

    // Slow down while charging a jump shot on the ground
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

float computeContestFactor(const Player& shooter, const Player& defender, TeamSide attacker) {
    Vec2 rim = targetRimPos(attacker);
    float dx = std::abs(shooter.pos.x - defender.pos.x);
    float dy = std::abs(shooter.pos.y - defender.pos.y);

    // Defender must be reasonably close and generally between shooter and rim (or right next to shooter)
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
} // namespace hoops
