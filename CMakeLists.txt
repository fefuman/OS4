cmake_minimum_required(VERSION 3.16)

project(task4_templog)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include includes)

if(WIN32)
    set(SERIAL_SOURCE source/serial_port_win.cpp)
else()
    set(SERIAL_SOURCE source/serial_port_linux.cpp)
endif()

add_executable(emulator
    source/emulator.cpp
    ${SERIAL_SOURCE}
)

add_executable(logger
    source/logger.cpp
    ${SERIAL_SOURCE}
)
