#include "AI.hpp"
#include "Physics.hpp"
#include "Types.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace hoops;

void testThreePointLineDetection() {
    assert(physics::isThreePointer(40.0f, TeamSide::Home));
    assert(physics::isThreePointer(CourtGeometry::RightThreeLineX, TeamSide::Home));
    assert(!physics::isThreePointer(CourtGeometry::RightThreeLineX + 1.0f, TeamSide::Home));

    assert(physics::isThreePointer(40.0f, TeamSide::Away));
    assert(physics::isThreePointer(CourtGeometry::LeftThreeLineX, TeamSide::Away));
    assert(!physics::isThreePointer(CourtGeometry::LeftThreeLineX - 1.0f, TeamSide::Away));
}

void testPerfectShotSwishes() {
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

    assert(scored);
    assert(swish);
    assert(pts == 3);
}

void testBadShotMissesAndBounces() {
    Ball ball;
    ball.inFlight = true;
    ball.isThreeAttempt = false;
    ball.lastShooter = TeamSide::Home;
    ball.pos = {58.0f, 18.0f};

    Vec2 rim = physics::targetRimPos(TeamSide::Home);
    // Very early release (way too short)
    ball.vel = physics::computeShotVelocity(ball.pos, rim, 0.20f, 0.0f, 0.0f);

    bool scored = false;
    bool hitFloor = false;
    for (int step = 0; step < 150; ++step) {
        BallStepResult res = physics::stepBall(ball, 1.0f / 30.0f);
        if (res.scored) {
            scored = true;
        }
        if (res.hitFloor) {
            hitFloor = true;
        }
    }

    assert(!scored);
    assert(hitFloor);
}

void testDunkEligibility() {
    Player p;
    p.side = TeamSide::Home;
    p.pos = {CourtGeometry::RightRimX - 2.0f, CourtGeometry::FloorY};
    p.onGround = true;
    assert(!physics::canDunk(p, TeamSide::Home));

    // Airborne near rim
    p.pos.y = CourtGeometry::FloorY - 2.0f;
    p.onGround = false;
    assert(physics::canDunk(p, TeamSide::Home));

    // Too far from rim
    p.pos.x = 50.0f;
    assert(!physics::canDunk(p, TeamSide::Home));
}

void testBackboardRebound() {
    Ball ball;
    ball.inFlight = true;
    ball.lastShooter = TeamSide::Home;
    ball.pos = {CourtGeometry::RightBackboardX - 1.0f, 8.0f};
    ball.vel = {20.0f, -2.0f};

    physics::stepBall(ball, 1.0f / 30.0f);
    assert(ball.hitBackboard);
    assert(ball.vel.x < 0.0f);
}

void testAIProducesValidActions() {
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

int main() {
    testThreePointLineDetection();
    testPerfectShotSwishes();
    testBadShotMissesAndBounces();
    testDunkEligibility();
    testBackboardRebound();
    testAIProducesValidActions();
    std::cout << "All Court Kings C++ physics & AI unit tests passed!\n";
    return 0;
}
