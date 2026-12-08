#pragma once

#include "AI.hpp"
#include "Renderer.hpp"
#include "Terminal.hpp"
#include "Types.hpp"

#include <random>

namespace hoops {

class Game {
public:
    Game();
    int run();

private:
    Terminal term_;
    MenuState menu_;
    AIController ai_;
    std::mt19937 rng_;

    void runMenu();
    void runMatch();
    void runThreePointContest();
    void waitSummaryScreen(const std::string& summaryFrame);

    void resetPositions(Player& home, Player& away, Ball& ball, TeamSide possession);
    void releaseShot(Player& shooter, const Player& defender, Ball& ball, bool isDunk);
};

} // namespace hoops
