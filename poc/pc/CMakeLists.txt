# Version de PC del port (SDL2 + OpenGL), con la misma logica que la de la Vita. Ver vitapc.h.
# cd poc/build_pc && cmake -G Ninja ../pc && ninja
cmake_minimum_required(VERSION 3.16)
project(trpc C CXX)
set(CMAKE_CXX_STANDARD 17)
file(GLOB LUA51 ${CMAKE_SOURCE_DIR}/../lua51/*.c)
list(FILTER LUA51 EXCLUDE REGEX "(lua|luac|print)\\.c$")
add_executable(trjuego_pc ${CMAKE_SOURCE_DIR}/../juego.cpp ${LUA51})
target_compile_options(trjuego_pc PRIVATE -O2 -g -w)
target_link_libraries(trjuego_pc PRIVATE SDL2 opengl32 vorbisfile vorbis ogg)
