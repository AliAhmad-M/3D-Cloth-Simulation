cmake_minimum_required(VERSION 3.16)
project(ClothSimulation3D VERSION 2.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(APP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/Cloth Simulation 3D")

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)

set(SOURCES
    "${APP_ROOT}/main.c"
    "${APP_ROOT}/src/camera.c"
    "${APP_ROOT}/src/cloth.c"
    "${APP_ROOT}/src/constraint.c"
    "${APP_ROOT}/src/engine.c"
    "${APP_ROOT}/src/particle.c"
    "${APP_ROOT}/src/renderer.c"
    "${APP_ROOT}/src/ui.c"
    "${APP_ROOT}/src/vector3.c"
    "${APP_ROOT}/external/microui.c"
)

add_executable(cloth_simulation_3d ${SOURCES})

target_include_directories(cloth_simulation_3d PRIVATE
    "${APP_ROOT}/include"
    "${APP_ROOT}/external"
)

target_link_libraries(cloth_simulation_3d PRIVATE
    OpenGL::GL
    glfw
    glad::glad
)

if(MSVC)
    target_compile_options(cloth_simulation_3d PRIVATE /W3)
    target_compile_definitions(cloth_simulation_3d PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(cloth_simulation_3d PRIVATE -Wall -Wextra -Wpedantic)
    if(UNIX AND NOT APPLE)
        target_link_libraries(cloth_simulation_3d PRIVATE m)
    endif()
endif()

