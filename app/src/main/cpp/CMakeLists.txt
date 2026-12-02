cmake_minimum_required(VERSION 3.22.1)
project("trainer")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wno-unused-variable -Wno-unused-function")

add_library(trainer SHARED trainer.cpp)
target_link_libraries(trainer android log EGL GLESv2 dl)
