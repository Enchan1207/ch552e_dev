#ifndef USB_ENDPOINTS_H
#define USB_ENDPOINTS_H

#include <sdcc/identifier.h>
#include <stdint.h>

#define CDC_NOTIFICATION_MAX_PACKET_SIZE 16
#define CDC_DATA_MAX_PACKET_SIZE 64

#define EP1_IN_ADDRESS 0x0040
#define EP2_OUT_ADDRESS 0x0080
#define EP2_IN_ADDRESS 0x00C0
#define DMA_BUFFER_SIZE 64

extern __xdata __at(EP1_IN_ADDRESS) uint8_t ep1_in_buffer[DMA_BUFFER_SIZE];
extern __xdata __at(EP2_OUT_ADDRESS) uint8_t ep2_out_buffer[DMA_BUFFER_SIZE];
extern __xdata __at(EP2_IN_ADDRESS) uint8_t ep2_in_buffer[DMA_BUFFER_SIZE];

#endif
