#pragma once

#include "Types.hpp"

#include <string>
#include <vector>

namespace hoops {

struct MenuState {
    int selectedRow = 0;
    GameConfig config;
};

struct ThreePointState {
    int rackIndex = 0;         // 0..4
    int ballInRack = 0;        // 0..4 (index 4 = moneyball)
    int score = 0;
    int makes = 0;
    int attempts = 0;
    int moneyballMakes = 0;
    float timeRemaining = 60.0f;
    bool finished = false;
    std::vector<int> ballResults; // -1 = pending, 0 = miss, 1 = make, 2 = moneyball make
};

class Renderer {
public:
    static std::string renderMenu(const MenuState& menu);
    static std::string renderMatch(const GameConfig& config,
                                   const Player& home,
                                   const Player& away,
                                   const Ball& ball,
                                   float matchClock,
                                   float shotClock,
                                   float netSwishLeft,
                                   float netSwishRight,
                                   const ShotFeedback& feedback,
                                   bool paused);
    static std::string renderThreePoint(const Player& shooter,
                                        const Ball& ball,
                                        const ThreePointState& tpState,
                                        float netSwishRight,
                                        const ShotFeedback& feedback,
                                        bool paused);
    static std::string renderBoxScore(const GameConfig& config,
                                      const Player& home,
                                      const Player& away);
    static std::string renderThreePointSummary(const ThreePointState& tpState);
};

} // namespace hoops
