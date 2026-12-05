cmake_minimum_required(VERSION 3.10)
project(screen_sim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SKETCH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../ScreenToLedMatrix)

add_executable(screen_sim main.cpp ${SKETCH_DIR}/LedImage.cpp)
# fake/ first, so <Arduino.h> and <M5Unified.h> resolve to the PC versions
target_include_directories(screen_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fake ${SKETCH_DIR})

if(MSVC)
  target_compile_options(screen_sim PRIVATE /W3 /wd4244 /wd4305 /D_CRT_SECURE_NO_WARNINGS /D_USE_MATH_DEFINES)
else()
  target_compile_options(screen_sim PRIVATE -Wall -Wextra)
endif()
