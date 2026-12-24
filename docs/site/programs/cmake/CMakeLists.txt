cmake_minimum_required(VERSION 3.20)
project(hello CXX)

find_package(margen CONFIG REQUIRED)

add_executable(hello quickstart.cpp)
target_link_libraries(hello PRIVATE margen::margen_cxx)
