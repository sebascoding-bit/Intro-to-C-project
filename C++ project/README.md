# Court Kings — C++17 Arcade Basketball

A real-time, zero-dependency **C++17** terminal arcade basketball game featuring 2D parabolic ball physics, rim/backboard collisions, shot timing meter, slam dunks, steals, blocks, rebounds, AI opponent, 2-player local versus, and a 3-Point Shootout contest.

## Game Modes

1. **1v1 vs CPU**: Take on the CPU across three difficulty levels (*Rookie*, *All-Star*, *Hall of Fame*). Drive for a dunk, step back behind the 3-point line, jump to block shots, and battle for rebounds.
2. **2-Player Local Versus**: Two players on the same keyboard!
3. **3-Point Shootout Contest**: 60 seconds, 5 racks (25 balls including 5 two-point **Moneyballs**).

## Controls

### Player 1 (and 3-Point Contest)
| Action | Keys |
| :--- | :--- |
| Move Left / Right | `A` / `D` (or `Left` / `Right` in 1P modes) |
| Jump / Block | `W` (or `Up` in 1P modes) |
| Shoot / Dunk | Hold & Release `Space` (release near **78%** green mark) |
| Steal | `E` or `S` (or `Down` in 1P modes) |

### Player 2 (2-Player Local Mode)
| Action | Keys |
| :--- | :--- |
| Move Left / Right | `J` / `L` or `Left` / `Right` |
| Jump / Block | `I` or `Up` |
| Shoot / Dunk | Hold & Release `K` or `Enter` |
| Steal | `U`, `O`, or `Down` |

### Global
- `P` or `Esc`: Pause / Resume
- `Q`: Quit to Main Menu / Exit

> **Pro Tip**: Jump while carrying the ball close to your target hoop and press Shoot to throw down a **Slam Dunk**!

## Project Structure

- `include/Types.hpp` — Core geometry, player/ball structs, and box score stats
- `include/Physics.hpp`, `src/Physics.cpp` — 2D projectile kinematics, sub-stepped rim/backboard collision, shot contest calculation
- `include/AI.hpp`, `src/AI.cpp` — CPU offense, shot timing, defense, and rebound AI
- `include/Renderer.hpp`, `src/Renderer.cpp` — 80x24 double-buffered ANSI/UTF-8 court, scoreboard, shot meter, and box score renderer
- `include/Terminal.hpp`, `src/Terminal.cpp` — Windows (`Win32`/`_getch`/`GetAsyncKeyState`) and POSIX (`termios`) non-blocking I/O
- `include/Game.hpp`, `src/Game.cpp` — Fixed-timestep (30 FPS) match & shootout loops
- `tests/test_physics.cpp` — Unit tests for shot trajectory, 3PT detection, dunks, backboard rebounds, and AI

## Building & Running

### Windows (`build.bat`)
Requires a C++17 compiler on PATH (`g++`, `clang++`, or MSVC `cl.exe`):
```bat
build.bat
build\hoops.exe
```

### CMake (Windows / Linux / macOS)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/hoops
```

### Direct Compile (`g++` / `clang++`)
```bash
g++ -std=c++17 -O2 -Iinclude src/Physics.cpp src/AI.cpp src/Renderer.cpp src/Terminal.cpp src/Game.cpp src/main.cpp -o hoops
g++ -std=c++17 -O2 -Iinclude src/Physics.cpp src/AI.cpp tests/test_physics.cpp -o hoops_tests && ./hoops_tests
```
