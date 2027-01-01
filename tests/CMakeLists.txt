cmake_minimum_required(VERSION 3.21)
project(usb_host_tests LANGUAGES C CXX)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

include(FetchContent)
FetchContent_Declare(googletest
    URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

set(USB_CONTROL_SOURCES
    ../src/ch552e/memory.c
    ../src/hardware/usb/device.c
    ../src/hardware/usb/isr.c
    ../src/hardware/usb/ep0/ep0.c
    ../src/hardware/usb/ep0/setup.c
    ../src/hardware/usb/ep0/control.c
    ../src/hardware/usb/ep0/in.c
    ../src/hardware/usb/ep0/out.c
    ../src/hardware/usb/ep0/prepare.c
)

add_executable(ep0_test ep0_test.cpp ../examples/usb_cdc_echo/usb_descriptors.c ${USB_CONTROL_SOURCES})
add_executable(cdc_test
    cdc_test.cpp
    ../examples/usb_cdc_echo/usb_cdc.c
    ../examples/usb_cdc_echo/usb_endpoints.c
    ../examples/usb_cdc_echo/setup_fifo.c
    ../examples/usb_cdc_echo/usb_descriptors.c
    ../src/hardware/usb/endpoint.c
    ${USB_CONTROL_SOURCES}
)
add_executable(uart1_test uart1_test.cpp
    ../src/hardware/uart1/uart1.c ../src/hardware/uart1/isr.c)
add_executable(bridge_test bridge_test.cpp
    ../examples/usb_uart_bridge/usb_cdc.c
    ../examples/usb_uart_bridge/usb_endpoints.c
    ../examples/usb_uart_bridge/usb_descriptors.c
    ../src/hardware/uart1/uart1.c ../src/hardware/uart1/isr.c
    ../src/hardware/usb/endpoint.c
    ${USB_CONTROL_SOURCES}
)
target_include_directories(bridge_test PRIVATE ../examples/usb_uart_bridge)
foreach(test_target ep0_test cdc_test)
    target_include_directories(${test_target} PRIVATE ../examples/usb_cdc_echo)
endforeach()
foreach(test_target uart1_test bridge_test)
    target_compile_definitions(${test_target} PRIVATE F_SYS=6000000UL)
endforeach()
foreach(test_target ep0_test cdc_test uart1_test bridge_test)
    target_include_directories(${test_target} PRIVATE support ../include ../src)
    set_target_properties(${test_target} PROPERTIES
        C_STANDARD 11 C_STANDARD_REQUIRED YES
        CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES
    )
    target_link_libraries(${test_target} PRIVATE GTest::gtest_main)
    # USB上の構造体だけSDCCの配置に合わせる。テストはClang/GCCを使用する。
    target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror
        -include ${CMAKE_CURRENT_SOURCE_DIR}/support/usb_wire_layout.h)
    gtest_discover_tests(${test_target})
endforeach()
