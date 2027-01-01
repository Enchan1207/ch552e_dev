cmake_minimum_required(VERSION 3.12)

add_library(ch552e_uart1 STATIC)
add_library(ch552e::uart1 ALIAS ch552e_uart1)
target_link_libraries(ch552e_uart1 PUBLIC ch552e::core)

target_sources(ch552e_uart1 PRIVATE
    uart1.c
    isr.c
)
