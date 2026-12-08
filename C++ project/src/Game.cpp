#include "Game.hpp"

#include "Physics.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <thread>

namespace hoops {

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

Game::Game()
    : rng_(std::random_device{}()) {}

int Game::run() {
    term_.init();
    runMenu();
    term_.shutdown();
    return 0;
}

void Game::runMenu() {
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
                    // Advance option on Enter if on a config row
                    int m = menu_.selectedRow;
                    if (m == 0) {
                        menu_.config.mode = static_cast<GameMode>(
                            (static_cast<int>(menu_.config.mode) + 1) % 3);
                    } else if (m == 1) {
                        menu_.config.difficulty = static_cast<Difficulty>(
                            (static_cast<int>(menu_.config.difficulty) + 1) % 3);
                    } else if (m == 2) {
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

void Game::resetPositions(Player& home, Player& away, Ball& ball, TeamSide possession) {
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

void Game::releaseShot(Player& shooter, const Player& defender, Ball& ball, bool isDunk) {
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

void Game::runMatch() {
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
                // Active clock
                matchClock = std::max(0.0f, matchClock - kFixedDt);
                if (!ball.inFlight) {
                    shotClock -= kFixedDt;
                }

                // Determine Away actions (CPU or P2)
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

                // Step players movement
                physics::stepPlayer(home, input.p1Left, input.p1Right, input.p1Jump, kFixedDt);
                physics::stepPlayer(away, awayLeft, awayRight, awayJump, kFixedDt);

                // Helper lambda for shooting, dunking, and stealing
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
                            // Released shot!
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

                // Shot clock violation
                if (!ball.inFlight && shotClock <= 0.0f) {
                    TeamSide turnOverTo = home.hasBall ? TeamSide::Away : TeamSide::Home;
                    feedback = {"SHOT CLOCK VIOLATION!", "\x1b[91m", 1.6f};
                    resetPositions(home, away, ball, turnOverTo);
                    shotClock = static_cast<float>(cfg.shotClockSeconds);
                    if (turnOverTo == TeamSide::Away) {
                        ai_.resetPossessionPlan();
                    }
                }

                // Ball in flight: block check, physics step, score & rebound check
                if (ball.inFlight) {
                    // Check mid-air block by defender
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
                        // Rebound / loose ball pickup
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

                // Check buzzer! (allow final airborne shot to finish)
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

void Game::runThreePointContest() {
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

            // Allow jumping on shot
            physics::stepPlayer(shooter, false, false, input.p1Jump, kFixedDt);
            // Smoothly step shooter toward current rack position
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

                // Advance to next ball once ball drops below net or settles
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

void Game::waitSummaryScreen(const std::string& summaryFrame) {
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

} // namespace hoops
