cmake_minimum_required(VERSION 3.12)

add_library(usb)
target_include_directories(usb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../../../include)

target_sources(usb PRIVATE
    usb.c
    isr.c
    device.c
    endpoint.c

    ep0/ep0.c
    ep0/control.c
    ep0/setup.c
    ep0/in.c
    ep0/out.c
    ep0/prepare.c
)
