#include "Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace hoops {
namespace {

constexpr int kCols = 80;
constexpr int kRows = 24;

// ANSI colors
const char* const kReset = "\x1b[0m";
const char* const kBold = "\x1b[1m";
const char* const kDim = "\x1b[2m";
const char* const kRed = "\x1b[91m";
const char* const kGreen = "\x1b[92m";
const char* const kYellow = "\x1b[93m";
const char* const kBlue = "\x1b[94m";
const char* const kMagenta = "\x1b[95m";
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
                    if (c.color.empty()) {
                        out += kReset;
                    } else {
                        out += c.color;
                    }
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

std::string formatClock(float seconds) {
    int total = std::max(0, static_cast<int>(std::ceil(seconds)));
    int mins = total / 60;
    int secs = total % 60;
    std::ostringstream oss;
    oss << mins << ":" << std::setw(2) << std::setfill('0') << secs;
    return oss.str();
}

void drawCourtBase(Canvas& c, float netSwishLeft, float netSwishRight, bool drawLeftHoop) {
    int floorY = static_cast<int>(CourtGeometry::FloorY);

    // Hardwood floor
    for (int x = 0; x < kCols; ++x) {
        std::string col = kYellow;
        if (x == 40) {
            c.set(x, floorY, "╬", kWhite);
        } else if (x == static_cast<int>(CourtGeometry::LeftThreeLineX) ||
                   x == static_cast<int>(CourtGeometry::RightThreeLineX)) {
            c.set(x, floorY, "▲", kCyan);
        } else if ((drawLeftHoop && x >= 5 && x <= 18) || (x >= 62 && x <= 75)) {
            c.set(x, floorY, "▓", kOrange);
        } else {
            c.set(x, floorY, "═", col);
        }
    }

    // Court markings below floor line
    c.drawText(36, floorY + 1, "HALF COURT", kGray);
    if (drawLeftHoop) {
        c.drawText(22, floorY + 1, "3PT", kCyan);
    }
    c.drawText(55, floorY + 1, "3PT", kCyan);

    // Right Hoop (always present)
    int rBoardX = static_cast<int>(CourtGeometry::RightBackboardX);
    int rRimX = static_cast<int>(CourtGeometry::RightRimX);
    int rimY = static_cast<int>(CourtGeometry::RimY);

    // Stanchion support
    for (int y = rimY - 1; y < floorY; ++y) {
        c.set(rBoardX + 2, y, "│", kGray);
    }
    c.set(rBoardX + 1, rimY - 1, "─", kGray);

    // Backboard
    for (int y = static_cast<int>(CourtGeometry::BackboardTopY);
         y <= static_cast<int>(CourtGeometry::BackboardBottomY); ++y) {
        c.set(rBoardX, y, "║", kWhite);
    }
    // Rim
    c.set(rRimX - 1, rimY, "═", kOrange);
    c.set(rRimX, rimY, "═", kOrange);
    c.set(rRimX + 1, rimY, "═", kOrange);

    // Net (animates on swish)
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

void drawPlayer(Canvas& c, const Player& p) {
    int px = static_cast<int>(std::round(p.pos.x));
    int py = static_cast<int>(std::round(p.pos.y));
    std::string jersey = (p.side == TeamSide::Home) ? kCyan : kRed;
    std::string headColor = (p.stats.streak >= 3) ? kOrange : kWhite;

    // Head
    c.set(px, py - 2, (p.stats.streak >= 3) ? "*" : "O", headColor);

    // Torso & arms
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

    // Legs
    if (!p.onGround) {
        c.set(px - 1, py, "<", jersey);
        c.set(px + 1, py, ">", jersey);
    } else {
        c.set(px - 1, py, "/", jersey);
        c.set(px + 1, py, "\\", jersey);
    }

    // Carried ball (dribble animation)
    if (p.hasBall && !p.chargingShot) {
        int bx = p.facingRight ? (px + 2) : (px - 2);
        int bounce = (std::sin(p.dribblePhase) > 0.0f) ? py : (py - 1);
        c.set(bx, bounce, "●", kOrange);
    } else if (p.hasBall && p.chargingShot) {
        int bx = p.facingRight ? (px + 1) : (px - 1);
        c.set(bx, py - 3, "●", kOrange);
    }

    // Shot charge meter floating above shooter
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

void drawBall(Canvas& c, const Ball& ball) {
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

std::string buildShotMeterLine(const Player& p) {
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

} // namespace

std::string Renderer::renderMenu(const MenuState& menu) {
    std::ostringstream out;

    auto line = [&](const std::string& s) {
        out << s << "\x1b[K\n";
    };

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

    // Clear remaining rows below menu
    for (int i = 0; i < 6; ++i) {
        line("");
    }
    return out.str();
}

std::string Renderer::renderMatch(const GameConfig& config,
                                  const Player& home,
                                  const Player& away,
                                  const Ball& ball,
                                  float matchClock,
                                  float shotClock,
                                  float netSwishLeft,
                                  float netSwishRight,
                                  const ShotFeedback& feedback,
                                  bool paused) {
    std::ostringstream top;

    // Scoreboard header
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

    // Draw center feedback banner inside upper court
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

    // Footer status / shot meter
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

std::string Renderer::renderThreePoint(const Player& shooter,
                                       const Ball& ball,
                                       const ThreePointState& tpState,
                                       float netSwishRight,
                                       const ShotFeedback& feedback,
                                       bool paused) {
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

std::string Renderer::renderBoxScore(const GameConfig& config,
                                     const Player& home,
                                     const Player& away) {
    std::ostringstream out;
    auto line = [&](const std::string& s) {
        out << s << "\x1b[K\n";
    };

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

std::string Renderer::renderThreePointSummary(const ThreePointState& tpState) {
    std::ostringstream out;
    auto line = [&](const std::string& s) {
        out << s << "\x1b[K\n";
    };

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

} // namespace hoops
