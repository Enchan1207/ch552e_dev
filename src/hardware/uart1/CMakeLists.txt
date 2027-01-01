cmake_minimum_required(VERSION 3.12)

add_library(uart1)
target_include_directories(uart1 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../../include)

target_compile_definitions(uart1 PUBLIC
    F_SYS=${F_SYS}
)

target_sources(uart1 PRIVATE
    uart1.c
    isr.c
)
