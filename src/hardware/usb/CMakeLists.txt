cmake_minimum_required(VERSION 3.12)

add_library(ch552e_usb STATIC)
add_library(ch552e::usb ALIAS ch552e_usb)
target_link_libraries(ch552e_usb PUBLIC ch552e::core)

target_sources(ch552e_usb PRIVATE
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
