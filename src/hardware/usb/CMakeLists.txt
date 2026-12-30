cmake_minimum_required(VERSION 3.12)

add_library(usb)

target_sources(usb PRIVATE
    usb.c
    isr.c
    device.c
    endpoint.c

    ep0/ep0.c
    ep0/setup.c
    ep0/in.c
    ep0/out.c
    ep0/prepare.c
)

# 転送APIの引数と一時変数はスタックへ置き、フレームポインタ用のDSEGも確保しない。
set_source_files_properties(endpoint.c PROPERTIES COMPILE_OPTIONS "--fomit-frame-pointer")
