#include <ch552e/io.h>
#include <hardware/usb/hooks.h>

#include "device.h"
#include "endpoint.h"

static __idata uint8_t configuration;

void usb_device_reset(void) {
    usb_endpoints_reset();
    USB_DEV_AD = 0;
    configuration = 0;
    usb_configuration_changed(0);
}

void usb_device_set_address(uint8_t address) {
    USB_DEV_AD = (USB_DEV_AD & ~MASK_USB_ADDR) | address;
}

void usb_device_set_configuration(uint8_t value) {
    usb_endpoints_reset();
    configuration = value;
    if (value != 0) {
        usb_endpoints_configure();
    }
    usb_configuration_changed(value);
}

uint8_t usb_device_get_configuration(void) {
    return configuration;
}
