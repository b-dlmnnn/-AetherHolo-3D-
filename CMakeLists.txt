cmake_minimum_required(VERSION 3.16)
project(AetherHolo-3D VERSION 0.2.0 LANGUAGES CXX OBJCXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3")

find_package(raylib REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(AetherHolo src/main.cpp src/voice_cmd.mm src/apple_vision.mm)
target_include_directories(AetherHolo PRIVATE include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(AetherHolo PRIVATE raylib ${OpenCV_LIBS} "-framework Vision -framework AppKit -framework AVFoundation -framework Speech" "-framework CoreVideo" "-framework Foundation")
