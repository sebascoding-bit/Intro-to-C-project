cmake_minimum_required(VERSION 3.16)
project(CourtKingsBasketball VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(hoops_core
    src/Physics.cpp
    src/AI.cpp
    src/Renderer.cpp
    src/Terminal.cpp
    src/Game.cpp
)

target_include_directories(hoops_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if (MSVC)
    target_compile_options(hoops_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(hoops_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(hoops src/main.cpp)
target_link_libraries(hoops PRIVATE hoops_core)

enable_testing()
add_executable(hoops_tests tests/test_physics.cpp)
target_link_libraries(hoops_tests PRIVATE hoops_core)
add_test(NAME PhysicsAndAITests COMMAND hoops_tests)
