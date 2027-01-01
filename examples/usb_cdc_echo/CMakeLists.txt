add_executable(usb_cdc_echo
    main.c
    setup_fifo.c
    usb_descriptors.c
    usb_endpoints.c
    usb_cdc.c
)

target_link_libraries(usb_cdc_echo PRIVATE uart1 usb ch552e)
