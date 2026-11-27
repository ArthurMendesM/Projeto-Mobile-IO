cmake_minimum_required(VERSION 3.20)
project(Mobile_IO_Manager C)

set(CMAKE_C_STANDARD 11)

find_package(Threads REQUIRED)

add_executable(Mobile_IO_Manager
        mainTesteEstudante1.c
        tipos.h
        buffer.h
        buffer.c
        logger.h
        logger.c
)

target_link_libraries(Mobile_IO_Manager PRIVATE Threads::Threads)