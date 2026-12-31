cmake_minimum_required(VERSION 3.12)

project(ch552e_dev
    VERSION 1.0
    DESCRIPTION "CH552E development"
    LANGUAGES C ASM
)

if(CMAKE_C_COMPILER_ID STREQUAL "SDCC")
    # CMake's Generic-SDCC platform does not enable header dependencies.
    # Pass dependency options to sdcpp so Ninja rebuilds objects after header edits.
    set(CMAKE_DEPFILE_FLAGS_C "-Wp,-MMD,-MF,<DEP_FILE>,-MT,<DEP_TARGET>")
    set(CMAKE_C_DEPFILE_FORMAT gcc)
    set(CMAKE_C_DEPENDS_USE_COMPILER TRUE)
endif()

set(F_SYS 6000000UL CACHE STRING "CH552 system clock frequency")

include_directories(BEFORE
    ${PROJECT_SOURCE_DIR}/include
)

add_subdirectory(src)
