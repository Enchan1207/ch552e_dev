cmake_minimum_required(VERSION 3.12)

add_library(ch552e_core STATIC)
add_library(ch552e::core ALIAS ch552e_core)
target_include_directories(ch552e_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../include)

target_compile_definitions(ch552e_core PUBLIC
    F_SYS=${CH552E_F_SYS}
)

target_sources(ch552e_core PRIVATE
    memory.c
)
