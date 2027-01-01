add_executable(usb_uart_bridge
    main.c
    usb_descriptors.c
    usb_endpoints.c
    usb_cdc.c
)

target_link_libraries(usb_uart_bridge PRIVATE uart1 usb ch552e)
