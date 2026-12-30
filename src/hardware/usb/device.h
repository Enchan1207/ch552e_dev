#ifndef HARDWARE_USB_DEVICE_INTERNAL_H
#define HARDWARE_USB_DEVICE_INTERNAL_H

#include <stdint.h>

void usb_device_reset(void);
void usb_device_set_address(uint8_t address);
void usb_device_set_configuration(uint8_t configuration);
uint8_t usb_device_get_configuration(void);

#endif
