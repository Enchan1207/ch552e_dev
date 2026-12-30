#include <ch552e/io.h>
#include <hardware/usb/hooks.h>
#include <stddef.h>

#include "usb_endpoints.h"

#define EP1_IN_ADDRESS 0x0040
#define EP2_OUT_ADDRESS 0x0080
#define EP2_IN_ADDRESS 0x00C0
#define DMA_BUFFER_SIZE 64

static __xdata __at(EP1_IN_ADDRESS) uint8_t ep1_in_buffer[DMA_BUFFER_SIZE];
static __xdata __at(EP2_OUT_ADDRESS) uint8_t ep2_out_buffer[DMA_BUFFER_SIZE];
static __xdata __at(EP2_IN_ADDRESS) uint8_t ep2_in_buffer[DMA_BUFFER_SIZE];

static __idata usb_endpoint_rx_ctx_t ep2_rx;

static const __code usb_endpoint_config_t ep1_in = {
    .buffer = ep1_in_buffer,
    .max_packet_size = CDC_NOTIFICATION_MAX_PACKET_SIZE,
    .rx = NULL,
};

static const __code usb_endpoint_config_t ep2_out = {
    .buffer = ep2_out_buffer,
    .max_packet_size = CDC_DATA_MAX_PACKET_SIZE,
    .rx = &ep2_rx,
};

static const __code usb_endpoint_config_t ep2_in = {
    .buffer = ep2_in_buffer,
    .max_packet_size = CDC_DATA_MAX_PACKET_SIZE,
    .rx = NULL,
};

void usb_configure_endpoints(void) {
    UEP1_DMA = EP1_IN_ADDRESS;
    UEP2_DMA = EP2_OUT_ADDRESS;
    UEP4_1_MOD = bUEP1_TX_EN;
    UEP2_3_MOD = bUEP2_RX_EN | bUEP2_TX_EN;
}

usb_endpoint_config_ptr usb_get_endpoint_config(uint8_t address) {
    switch (address) {
        case USB_ENDPOINT_DIRECTION_IN | 1:
            return &ep1_in;
        case USB_ENDPOINT_DIRECTION_OUT | 2:
            return &ep2_out;
        case USB_ENDPOINT_DIRECTION_IN | 2:
            return &ep2_in;
        default:
            return NULL;
    }
}
