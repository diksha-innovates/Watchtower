cmake_minimum_required(VERSION 3.10)
project(watchtower CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_executable(watchtower
  src/main.cpp
  src/config.cpp
  src/service.cpp
  src/monitor.cpp
)
target_include_directories(watchtower PRIVATE src)
target_link_libraries(watchtower PRIVATE Threads::Threads)
