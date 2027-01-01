add_executable(usb_uart_bridge
    main.c
    usb_descriptors.c
    usb_endpoints.c
    usb_cdc.c
)

target_link_libraries(usb_uart_bridge PRIVATE ch552e::uart1 ch552e::usb)
