cmake_minimum_required(VERSION 3.10)
project(demo_gif CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(demo_gif main.cpp)

if(MSVC)
  target_compile_options(demo_gif PRIVATE /W3 /wd4244 /wd4305 /D_CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(demo_gif PRIVATE -Wall -Wextra)
endif()
