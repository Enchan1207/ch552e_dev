cmake_minimum_required(VERSION 3.21)
project(usb_host_tests LANGUAGES C)

enable_testing()

set(USB_CONTROL_SOURCES
    ../src/ch552e/memory.c
    ../src/usb_descriptors.c
    ../src/hardware/usb/device.c
    ../src/hardware/usb/isr.c
    ../src/hardware/usb/ep0/ep0.c
    ../src/hardware/usb/ep0/setup.c
    ../src/hardware/usb/ep0/control.c
    ../src/hardware/usb/ep0/in.c
    ../src/hardware/usb/ep0/out.c
    ../src/hardware/usb/ep0/prepare.c
)

add_executable(ep0_test ep0_test.c ${USB_CONTROL_SOURCES})
add_executable(cdc_test
    cdc_test.c
    ../src/usb_cdc.c
    ../src/usb_endpoints.c
    ../src/hardware/usb/endpoint.c
    ${USB_CONTROL_SOURCES}
)
foreach(test_target ep0_test cdc_test)
    target_include_directories(${test_target} PRIVATE support ../include ../src)
    set_target_properties(${test_target} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES)
    # USB上の構造体だけSDCCの配置に合わせる。テストはClang/GCCを使用する。
    target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror -UNDEBUG
        -include ${CMAKE_CURRENT_SOURCE_DIR}/support/usb_wire_layout.h)
endforeach()
add_test(NAME ep0 COMMAND ep0_test)
add_test(NAME cdc COMMAND cdc_test)
