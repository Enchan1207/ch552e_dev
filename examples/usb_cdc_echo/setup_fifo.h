#ifndef USB_CDC_ECHO_SETUP_FIFO_H
#define USB_CDC_ECHO_SETUP_FIFO_H

#include <sdcc/identifier.h>
#include <stdbool.h>
#include <stdint.h>
#include <hardware/usb/control.h>

#ifndef USB_SETUP_FIFO_SIZE
#define USB_SETUP_FIFO_SIZE 8
#endif

// UART RX/TXの128バイトキュー (0x100–0x1FF) より後へ配置する。
#define USB_SETUP_FIFO_ADDRESS 0x0200

#if (USB_SETUP_FIFO_SIZE & (USB_SETUP_FIFO_SIZE - 1)) != 0
#error "USB_SETUP_FIFO_SIZE must be a power of 2"
#endif

typedef usb_setup_packet_t usb_setup_fifo_item_t;

void usb_setup_fifo_init(void);
bool usb_setup_fifo_push_isr(const usb_setup_fifo_item_t __idata* packet);
bool usb_setup_fifo_pop(usb_setup_fifo_item_t __idata* packet);

#endif /* USB_CDC_ECHO_SETUP_FIFO_H */
