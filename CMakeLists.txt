cmake_minimum_required(VERSION 3.20)
project(albw_native LANGUAGES C CXX)

# The native build of the game: a program (src/app) and a library built from upstream's matched sources
# (shared/native_sources.txt, made by tools/native_sources.py). docs/build-native.md says what compiles.
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL3 CONFIG REQUIRED)

add_executable(albw_native src/app/main.cpp)
target_link_libraries(albw_native PRIVATE SDL3::SDL3)

# Every source compiles on its own, so one failure hides no other (run ninja with -k 0).
file(STRINGS shared/native_sources.txt lines REGEX "^[^#]")
set(game_sources "")
foreach(line IN LISTS lines)
  string(REGEX REPLACE "\t.*$" "" path "${line}")
  list(APPEND game_sources "${path}")
endforeach()
add_library(albw_game OBJECT ${game_sources})
target_include_directories(albw_game PRIVATE src/crt shared/include)
target_compile_options(albw_game PRIVATE -fwrapv -ffp-contract=off -fno-fast-math -fno-exceptions -w
                                         -ferror-limit=20)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/native_sources.txt)
