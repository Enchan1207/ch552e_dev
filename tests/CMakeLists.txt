cmake_minimum_required(VERSION 3.21)
project(usb_host_tests LANGUAGES C)

enable_testing()

add_executable(ep0_test
    ep0_test.c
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
target_include_directories(ep0_test PRIVATE support ../include ../src)
set_target_properties(ep0_test PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES)
# SDCCのバイト境界の構造体配置に合わせる。テストはClang/GCCを使用する。
target_compile_options(ep0_test PRIVATE -Wall -Wextra -Werror -fpack-struct=1 -UNDEBUG)
add_test(NAME ep0 COMMAND ep0_test)
