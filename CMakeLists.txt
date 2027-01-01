cmake_minimum_required(VERSION 3.16)
project(AetherHolo-3D VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3")

find_package(raylib REQUIRED)
find_package(OpenCV REQUIRED)

set(CORE_SOURCES
    src/main.cpp
    src/sensor_factory.cpp
)

if(APPLE)
    enable_language(OBJCXX)
    list(APPEND CORE_SOURCES
        src/voice_cmd.mm
        src/apple_vision.mm
    )
endif()

add_executable(AetherHolo ${CORE_SOURCES})
target_include_directories(AetherHolo PRIVATE include src ${OpenCV_INCLUDE_DIRS})
target_link_libraries(AetherHolo PRIVATE raylib ${OpenCV_LIBS})

if(APPLE)
    target_link_libraries(AetherHolo PRIVATE
        "-framework Vision"
        "-framework AppKit"
        "-framework AVFoundation"
        "-framework Speech"
        "-framework CoreVideo"
        "-framework Foundation"
    )
endif()
