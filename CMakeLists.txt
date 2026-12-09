cmake_minimum_required(VERSION 3.20)
project(Mobile_IO_Manager C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

find_package(Threads REQUIRED)

# Executavel principal integrado (Integrante 3 - Experimentos 2, 3 e 4)
add_executable(Mobile_IO_Manager
        main.c
        consumidor.h
        consumidor.c
        io_mobile.h
        io_mobile.c
        tipos.h
        buffer.h
        buffer.c
        logger.h
        logger.c
)
target_link_libraries(Mobile_IO_Manager PRIVATE Threads::Threads)
if (UNIX)
    target_link_libraries(Mobile_IO_Manager PRIVATE m)
endif()
if (WIN32)
    target_link_libraries(Mobile_IO_Manager PRIVATE ws2_32)
endif()

# Executavel do Experimento 1 (Integrante 2)
add_executable(exp1
        main_exp1.c
        io_mobile.h
        io_mobile.c
        tipos.h
        buffer.h
        buffer.c
        logger.h
        logger.c
)
target_link_libraries(exp1 PRIVATE Threads::Threads)
if (UNIX)
    target_link_libraries(exp1 PRIVATE m)
endif()
if (WIN32)
    target_link_libraries(exp1 PRIVATE ws2_32)
endif()

# Executavel de teste isolado do buffer/logger (Integrante 1)
add_executable(teste_estudante1
        mainTesteEstudante1.c
        tipos.h
        buffer.h
        buffer.c
        logger.h
        logger.c
)
target_link_libraries(teste_estudante1 PRIVATE Threads::Threads)
