cmake_minimum_required(VERSION 3.16)
project(proyecto_final
        VERSION 1.0
        DESCRIPTION "Proyecto_final"
        LANGUAGES CXX)

# Estándar C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Directorios de salida
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Headers
include_directories(include)

# Hilos
find_package(Threads REQUIRED)

# ── Servidor principal ────────────────────────────────────────────────────────
# Todos los .cpp de src/ EXCEPTO visualizer.cpp
file(GLOB SERVER_SOURCES "src/*.cpp")
list(REMOVE_ITEM SERVER_SOURCES "${CMAKE_SOURCE_DIR}/src/visualizer.cpp")

add_executable(${PROJECT_NAME} ${SERVER_SOURCES})
target_include_directories(${PROJECT_NAME} PUBLIC include)
target_link_libraries(${PROJECT_NAME} PUBLIC Threads::Threads)

# ── Visualizador ──────────────────────────────────────────────────────────────
add_executable(visualizer src/visualizer.cpp)
target_include_directories(visualizer PUBLIC include)
target_link_libraries(visualizer PUBLIC Threads::Threads)
