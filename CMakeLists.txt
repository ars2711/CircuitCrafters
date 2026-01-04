cmake_minimum_required(VERSION 3.16)
project(CircuitCrafters LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Svg)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/external)

add_executable(circuit_crafters
  src/main.cpp
  src/mainwindow.cpp
  src/core.cpp
  src/profile.cpp
  src/mainwindow.h
  src/core.h
  src/profile.h
  resources/resources.qrc
)

target_link_libraries(circuit_crafters Qt6::Widgets Qt6::Multimedia Qt6::Svg)
