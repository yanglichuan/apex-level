cmake_minimum_required(VERSION 3.22.1)
project(apexlevel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(
    apexlevel
    SHARED
    math_types.hpp
    sensor_fusion.hpp
    sensor_fusion.cpp
    tilt_solver.hpp
    tilt_solver.cpp
    bubble_physics.hpp
    bubble_physics.cpp
    waveform_buffer.hpp
    native_sensor_loop.hpp
    native_sensor_loop.cpp
    gl_shader_sources.hpp
    gl_renderer.hpp
    gl_renderer.cpp
    jni_bridge.cpp
)

target_compile_options(
    apexlevel
    PRIVATE
    -O3
    -ffast-math
    -fno-exceptions
    -fno-rtti
)

target_link_libraries(
    apexlevel
    android
    GLESv3
    EGL
    log
)
